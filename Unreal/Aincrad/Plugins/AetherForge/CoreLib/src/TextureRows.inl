#pragma once
#include "TextureInternal.h"
namespace af::texture {
// All lattice addresses wrap before hashing. U is modulo-2^32 in every backend.
template<class Lane> struct Field {
    using F=typename Lane::F;using U=typename Lane::U;
    static F clamp01(F x){return Lane::lo(Lane::hi(x,F(0)),F(1));}
    static F absval(F x){return Lane::hi(x,F(0)-x);}
    static F frac(F x){return x-Lane::floor(x);}
    static F cubic01(F x){x=clamp01(x);return x*x*(F(3)-F(2)*x);}
    static U hash(U x,U y,uint32_t salt){
        U h=(x*U(0x8da6b343u))^(y*U(0xd8163841u))^U(salt);
        h=(h^(h>>16))*U(0x7feb352du);h=(h^(h>>15))*U(0x846ca68bu);return h^(h>>16);
    }
    static F rand01(U h){return Lane::real(h>>8)*F(1.f/16777216);}
    static F oscillate(F turns){
        F x=F(4)*absval(frac(turns)-F(.5f))-F(1);
        F t=x*F(1.57079632679f),z=t*t;
        return t*(F(1)+z*(F(-.16666667f)+z*(F(.008333331f)+z*(F(-.000198409f)+z*F(2.7526e-6f)))));
    }
    static F gaussian(F x){
        // Padé approximation of exp(-x/16), raised to the sixteenth power.
        F a=x*F(1.f/32),b=F(1)+a*a*F(1.f/3);
        F e=(b-a)/(b+a);e=e*e;e=e*e;e=e*e;return e*e;
    }
    struct Sample {F d,dx,dy;};
    static Sample simplex(F u,F v,int n,uint32_t salt){
        F x=u*F(float(n)),y=v*F(float(n)),a=frac(x),b=frac(y),side=Lane::step(a,b);
        U i=Lane::integer(x),j=Lane::integer(y);
        F value(0),dx(0),dy(0);
        for(int q=0;q<3;++q){
            F sx=q==0?F(0):q==2?F(1):side,sy=q==0?F(0):q==2?F(1):F(1)-side;
            U h=hash(Lane::wrap(i+Lane::integer(sx),0,n),Lane::wrap(j+Lane::integer(sy),0,n),salt);
            F du=a-sx,dv=b-sy,t=(du+dv)*F(.2113248654051871f);
            F px=du-t,py=dv-t;
            F gx=Lane::real(h&U(255))*F(1.f/127.5f)-F(1);
            F gy=Lane::real((h>>8)&U(255))*F(1.f/127.5f)-F(1);
            F w=Lane::hi(F(0),F(.5f)-px*px-py*py),w2=w*w,w3=w2*w,w4=w2*w2;
            F d=gx*px+gy*py;
            value=value+w4*d;dx=dx+w4*gx-F(8)*w3*d*px;dy=dy+w4*gy-F(8)*w3*d*py;
        }
        return {value*F(65),dx*F(65),dy*F(65)};
    }
    static F periodic(NodeOp op,F u,F v,int n,uint32_t salt,F input){
        if(op==NodeOp::Simplex||op==NodeOp::Curl){
            auto s=simplex(u,v,n,salt);
            // Curl of a scalar stream function in unskewed coordinates is (dy,-dx).
            return op==NodeOp::Simplex?s.d:(s.dy*F(.71f)-s.dx*F(.29f))*F(.23f);
        }
        if(op==NodeOp::Erode){
            F h=input;
            for(int level=0;level<3;++level){
                auto s=simplex(u,v,n<<level,salt+0x6d2b79f5u*uint32_t(level));
                F slope=clamp01((absval(s.dx)+absval(s.dy))*F(.16f));
                F channel=F(1)-cubic01(absval(s.d)*F(3.4f));
                h=h-channel*(F(.24f)+slope*F(.76f))*clamp01(h*F(2.7f))*F(.061f/float(1<<level));
            }
            return h;
        }
        if(op==NodeOp::Brush){
            auto s=simplex(u,v,std::max(1,n/48),salt);
            return oscillate(v*F(float(n))+s.d*F(.45f))*(F(.6f)+s.d*F(.35f));
        }
        F x=u*F(float(n)),y=v*F(float(n)),a=frac(x),b=frac(y);
        U ix=Lane::integer(x),iy=Lane::integer(y);
        F first(10),second(10),tone(0),sum(0);
        for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){
            if(op==NodeOp::Scratch&&j!=0)continue;
            U h=hash(Lane::wrap(ix,i,n),Lane::wrap(iy,j,n),salt);
            F rx=Lane::real(h&U(1023))*F(1.f/1024),ry=Lane::real((h>>10)&U(1023))*F(1.f/1024);
            F px=a-F(float(i)+.23f)-F(.54f)*rx,py=b-F(float(j)+.23f)-F(.54f)*ry;
            F d=px*px+py*py;
            if(op==NodeOp::Voronoi){
                F closer=Lane::step(first,d);
                tone=tone+(rand01(h)-tone)*closer;
                second=Lane::lo(second,Lane::hi(first,d));first=Lane::lo(first,d);
            }else if(op==NodeOp::Gabor){
                F window=clamp01(F(1)-d);
                sum=sum+window*window*gaussian(d*F(4.1f))*oscillate(F(2.28f)*px+F(1.17f)*py+rand01(h));
            }else if(op==NodeOp::Scratch){
                F slope=rand01(h)*F(.61f)-F(.305f);
                F tip=clamp01(F(1)-px*px*F(3.34f));
                sum=sum+tip*tip*(F(1)-cubic01(absval(py-slope*px)*F(49)));
            }
        }
        if(op!=NodeOp::Voronoi)return sum;
        F gap=Lane::sqrt(second)-Lane::sqrt(first);
        F stone=F(.23f)+F(.33f)*cubic01(gap*F(16))+F(.098f)*cubic01(gap*F(3.15f));
        return stone+(tone-F(.5f))*F(.24f)*cubic01(gap*F(16));
    }
    static F run(const Plan& p,F u,F v,F patch){
        F slot[NodeGraph::capacity];
        for(int i=0;i<p.count;++i){
            const auto& s=p.steps[i];F a=s.a==255?F(0):slot[s.a],b=s.b==255?F(0):slot[s.b];
            F value(0);
            switch(s.op){
            case NodeOp::Add:value=a+b;break;
            case NodeOp::Multiply:value=a*b;break;
            case NodeOp::Mix:value=a+(b-a)*F(s.scale);break;
            case NodeOp::Patch:value=patch;break;
            default:
                value=periodic(s.op,u,v,s.period,s.salt,a);
                if(s.fraction>0){
                    F coarser=periodic(s.op,u,v,s.period+1,s.salt,a);
                    value=value+(coarser-value)*F(s.fraction);
                }
                break;
            }
            F q=s.op==NodeOp::Mix?value:value*F(s.scale);
            slot[i]=Lane::lo(F(32),Lane::hi(F(-32),q+F(s.bias)));
        }
        return slot[p.count-1];
    }
    static void rows(Target& target,int first,int end,Scratch& scratch){
        auto& image=target.image;
        const auto& settings=target.recipe;
        constexpr int width=Lane::width;
        const float invU=1.f/image.width,invV=1.f/image.rows;
        const int patches=std::clamp(int(16*settings.zoom),1,1024);
        const auto salt=target.plan.steps[0].salt^0x729bd3adu;
        for(int y=first;y<end;++y){
            const float v=(y+.5f)*invV;
            for(int x=0;x<image.width;x+=width){
                int n=std::min(width,image.width-x);size_t base=size_t(y)*image.width+x;
                for(int i=0;i<width;++i){
                    const float u=(std::min(image.width-1,x+i)+.5f)*invU;
                    scratch.u[i]=u;scratch.patch[i]=.5f;
                    if(target.plan.patch&&i<n){
                        auto col=patch(settings.patches,u,v,patches,salt);
                        target.pr[base+i]=col.x;target.pg[base+i]=col.y;target.pb[base+i]=col.z;
                        scratch.patch[i]=dot(col,{.2126f,.7152f,.0722f});
                    }
                }
                F luminance=Lane::load(scratch.patch);
                F h=run(target.plan,Lane::load(scratch.u),F(v),luminance);
                h=F(.5f)+(h-F(.5f))*F(settings.contrast);
                if(target.plan.patch)h=h+(luminance-h)*F(settings.patchMix);
                Lane::store(scratch.result,clamp01(h));
                for(int i=0;i<n;++i)image.height[base+i]=scratch.result[i];
            }
        }
    }
};
}
