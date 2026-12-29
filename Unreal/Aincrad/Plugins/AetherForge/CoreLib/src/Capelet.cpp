#include "GeometryPrivate.h"
#include "af/Figure.h"
#include "CourierRest.h"
#include "A02/CourierBrooch.h"
#include <cmath>
#include <cstdio>
#include <array>

#include <string>
namespace af {
using ain::a02::Mark;
using ain::a02::Point;
namespace {
using P=V3;
Point loc(P a){return {a.x*.001,a.y*.001,a.z*.001};}
P mm(Point q){return {float(q.x*1000.),float(q.y*1000.),float(q.z*1000.)};}
struct Dress {
    std::array<P,676> q;
    uint8_t baseCloth=8;
    float scale=.86495330447f;
    float density=1,frame=0,trunk=1;
    Figure wearer;
    const Dressing* support;
    Dress(const Part& source,const Dressing* fit):support(fit){
        baseCloth=source.material;scale=source.radius;pin.rise=source.tip;
        density=source.steps/48.f;frame=source.a.x;
        if(frame>0){
            wearer.frame=frame;
            if(source.a.y>0)wearer.chest=source.a.y;
            if(source.a.z>0)wearer.subcutis=source.a.z;
            if(source.b.x>0)trunk=source.b.x;
        }
        for(size_t i=0;i<q.size();++i){
            const auto& a=courier_pattern::Rest[i];
            q[i]=P{float(a[0]),float(a[1]),float(a[2])}*.01f;
        }
    }
    ain::a02::Trim trim;
    ain::a02::Brooch pin;
    MeshBuffer m;
    P to(P a)const{
        float x=-a.x*scale,d=a.y*scale,z=89.39f+a.z*scale;
        if(frame>0){
            // The paper rest was settled with lowered arms. Spread the yoke
            // over the raised deltoid and lift the lateral hems in T-pose.
            // Trims and lining use the very same carrier deformation.
            float u=std::abs(x);
            float shoulder=smooth((u-64)/69);
            float lateral=smooth((u-159)/74);
            float gain=1+(frame-1)*shoulder;
            x*=gain;d=(d*(1+.178f*shoulder)-8.4f*shoulder)*gain;
            // Reserve ease at the scapulae. The back panel passes under this
            // seam instead of emerging through the centre of the yoke.
            float rear=smooth((-d-31)/38)*(1-smooth((u-104)/65));
            float ease=(.86f+.14f*std::cos(x*.072f))*smooth((z+103)/53)*(1-smooth((z-118)/47));
            d-=rear*ease*(37.f+39.f*(frame-1));
            float front=smooth((d-64.f)/61.f)*(1-smooth((z-36.f)/59.f));
            d+=(9.61f+3.96f*std::sin(x*.065f))*front;
            z+=shoulder*(19.f+21.f*lateral+29*(frame-1));
            // Reserve the thickness of the coat and cross-body strap before
            // settling the mantle. Front depth is measured in pattern space.
            if(d>32&&z<108){
                float h=1235+(z-9.1045f)/(z<9.1045f?trunk:1.f);
                float across=x/frame,ax=std::abs(across);
                // Invert the oblique strap, including its 8.3 mm vertical
                // drop over a 13.4 mm half-width. Projecting by Z alone
                // misses the leading edge on short, broad bodies.
                constexpr float incline=8.3f/13.4f;
                float t=sat((1302-h-incline*(across-85))/(367.f+238*incline));
                float belt=(support?support->depth(t)/frame:wearer.strapDepth(t,85-238*t,1302-367*t))+8.15f;
                float centre=std::abs(across-(85-238*t));
                float padding=1-smooth((centre-20)/34);
                float upper=std::max(0.f,h-1201.f);
                float vest=126.f-.00236f*ax*ax-.00539f*upper*upper+wearer.ribEase(across,h,1);
                float limit=(vest+std::max(0.f,belt-vest)*padding+4.8f)*frame;
                float push=limit-d;
                d+=.5f*(push+std::sqrt(push*push+12.25f))*smooth((d-32)/45)*
                   (1-smooth((ax-107)/53))*(1-smooth((h-1274)/49));
            }
            // The long cape is sewn under the short mantle. The outside
            // of their overlap must clear the long panel even at its pleats.
            if(support){
                float h=1235+(z-9.1045f)/(z<9.1045f?trunk:1.f);
                float lower=smooth((1318-h)/225);
                float halfWidth=122.f+37.f*lower;
                float across=std::abs(x/frame);
                float s=across/halfWidth;
                float shell=(121.f+19.f*lower-15.f*s*s)*frame;
                float alpha=smooth((-d-25)/43)*(1-smooth((s-.89f)/.35f))*smooth((1342-h)/34.f);
                float change=shell+d;
                d-=.5f*(change+std::sqrt(change*change+16))*alpha;
                // Let the ecru shoulder seam turn under the yoke.
                float rise=support->top(x)+4.5f-z;
                z+=.5f*(rise+std::sqrt(rise*rise+9))*smooth((h-1302)/30.f)*
                    (1-smooth((std::abs(d)-60)/38.f))*(1-smooth((across-180)/54));
            }
            float radius=58*gain;
            float side=(d+17)/radius;
            if(u>68&&std::abs(side)<1.20f){
                float arc=78.3f+radius*std::sqrt(sat(1-side*side));
                float pad=arc-z;
                float lift=.5f*(pad+std::sqrt(pad*pad+36.f));
                z+=shoulder*lift*smooth((1.20f-std::abs(side))/.31f);
            }
        }
        return {x*.1f,.29f-d*.1f,z*.1f};
    }
    P at(int p,float u,float v)const{
        int col=std::min(int(12*sat(u)),11),row=std::min(int(12*sat(v)),11);
        auto line=[&](int j){
            auto point=[&](int k){
                return q[(p*13+std::clamp(j,0,12))*13+std::clamp(k,0,12)];
            };
            return cubic(point(col-1),point(col),point(col+1),point(col+2),u*12-col,true);
        };
        return cubic(line(row-1),line(row),line(row+1),line(row+2),v*12-row,true);
    }
    // Hold on to the actual tessellated outer skin. Embroidery is
    // laid on these exact triangles, including at the preview density.
    struct Face {int start,nx,ny;};
    P stitch(Face surface,float u,float v,float rise)const{
        float x=sat(u)*surface.nx,y=sat(v)*surface.ny;
        int i=std::min(int(x),surface.nx-1),j=std::min(int(y),surface.ny-1);
        x-=i;y-=j;
        int a=surface.start+(surface.nx+1)*j+i;
        int b=a+(x>y?1:surface.nx+1),c=a+surface.nx+2;
        auto interpolate=[&](P h,P k,P l){
            return h*(1-std::max(x,y))+k*std::abs(x-y)+l*std::min(x,y);
        };
        auto p=interpolate(m.pos(a),m.pos(b),m.pos(c));
        auto n=unit(interpolate(m.normal(a),m.normal(b),m.normal(c)));
        return p+n*(rise*scale*.1f);
    }
    template<class F>Face sheet(int p,uint8_t mat,int nx,int ny,F f,float th){
        nx=std::max(4,int(nx*density+.5f));ny=std::max(3,int(ny*density+.5f));
        const int stride=nx+1,base=int(m.size()),plane=stride*(ny+1);
        bool flip=((p%2?-1:1)*trim.cut.hand(p))<0;
        auto quad=[&](int a,int b,int c,int d,bool invert){
            if(invert!=flip)std::swap(b,d);
            m.tri(a,b,c);m.tri(a,c,d);
        };
        // A nonlinear fit can squash any thickness applied beforehand.
        // Fit the centre surface once, then offset both walls normally.
        for(int j=0;j<=ny;j++)for(int i=0;i<=nx;i++){
            float u=float(i)/nx,v=float(j)/ny;
            auto pos=to(f(u,v));
            auto x=to(f(sat(u+.002f),v))-to(f(sat(u-.002f),v));
            auto y=to(f(u,sat(v+.002f)))-to(f(u,sat(v-.002f)));
            auto n=unit(cross(x,y))*float(flip?-1:1);
            m.vertex(pos+n*(th*.05f*scale),n,mat,u,v);
        }
        for(int i=base;i<base+plane;++i){
            auto n=m.normal(i);
            m.vertex(m.pos(i)-n*(th*.1f*scale),-n,mat,m.u[i],m.v[i]);
        }
        for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
            int a=base+j*stride+i,b=a+1,d=a+stride,c=d+1;
            quad(a,b,c,d,false);quad(a+plane,b+plane,c+plane,d+plane,true);
            if(j==0)quad(a,a+plane,b+plane,b,false);
            if(i==nx-1)quad(b,b+plane,c+plane,c,false);
            if(j==ny-1)quad(c,c+plane,d+plane,d,false);
            if(!i)quad(d,d+plane,a+plane,a,false);
        }
        return {base,nx,ny};
    }
    template<class F>void cord(uint8_t mat,int n,F f,float radius,float depth=1,bool sewn=false){
        n=std::max(8,int(n*density+.5f));const int k=density<.81f?(sewn?4:5):8;
        auto path=[&](float t){return sewn?f(t):to(f(t));};
        const int base=int(m.size());
        P axis{},first{},last{},t0{},t1{};
        for(int j=0;j<=n;++j){
            float t=float(j)/n;auto c=path(t);P tangent=unit(path(sat(t+.002f))-path(sat(t-.002f)));
            if(j==0){first=c;t0=tangent;axis=std::abs(tangent.y)<.91f?P{0,1,0}:P{0,0,1};}
            if(j==n){last=c;t1=tangent;}
            axis=unit(axis-tangent*dot(tangent,axis));auto up=cross(tangent,axis);
            for(int i=0;i<k;i++){
                float a=2*pi*i/k;P n0=axis*std::cos(a)+up*std::sin(a);
                m.vertex(c+(axis*(std::cos(a)*depth)+up*std::sin(a))*(radius*.1f*scale),n0,mat,float(i)/k,t);
            }
            if(j)for(int i=0;i<k;i++){int a=base+(j-1)*k+i,b=base+(j-1)*k+(i+1)%k;m.tri(a,b,b+k);m.tri(a,b+k,a+k);}
        }
        auto a=m.vertex(first,-t0,mat,.5f,0),b=m.vertex(last,t1,mat,.5f,1);
        for(int i=0;i<k;i++){auto j=(i+1)%k;m.tri(a,base+j,base+i);m.tri(b,base+n*k+i,base+n*k+j);}
    }
    void make(bool high){
        m.owner=AssetKind::Character;m.reserve(size_t((density*density)*86000+13000),size_t((density*density)*174000+26000));
        auto joint=loc(at(0,0,.25f));if(!high)pin.rise=.00625;
        for(int p=0;p<4;p++){
            const auto panel=sheet(p,baseCloth,57,48,[&](float u,float v){return at(p,u,v);},2.4f);
            auto top=[&](float u,float v){
                auto a=mm(high?pin.roll(p,u,v,joint):ain::a02::Collar().fold(p,u,v));
                // Roll the upper return down to leave an ivory reveal, while
                // retaining the brooch mount and the lower seam.
                if(high){
                    float fall=smooth(u/.58f)*(1-smooth((v-.12f)/.88f));
                    a.z-=9.2f*fall;a.x+=trim.cut.hand(p)*2.9f*fall;
                }
                // Bias folds travel diagonally from the pinned front to the
                // free roll. Endpoints remain on the original sewn edges.
                float border=std::sin(v*pi)*std::sin(u*pi);
                float crease=border*(4.1f*std::sin(10*v+2.8f*u)+1.82f*std::sin(15*v-5*u));
                a.x+=trim.cut.hand(p)*crease*u;
                a.y+=(p%2?-1:1)*crease*(1-u);
                a.z+=.84f*crease;
                return a;
            };
            sheet(p,11,39,16,[&](float u,float v){return mm(high?pin.lining(p,u,v):ain::a02::Collar().inner(p,u,v));},2.f);
            const auto roll=sheet(p,18,56,25,top,4.f);
            if(high)sheet(p,8,56,10,[&](float u,float v){
                return mm(pin.seat(p,u,v,joint,loc(at(p,u,pin.seatV(p,u)))));
            },2.3f);
            auto onPanel=[&](Mark mark){
                return stitch(panel,float(mark.u),float(mark.v),float(mark.lift*1000.-1.2));
            };
            for(int band=0;band<3;++band){
                cord(band==1?25:24,84,[&](float u){return onPanel(trim.edge(p,u,band));},band==0?1.87f:.81f,.76f,true);
            }
            for(int j=0;j<trim.count(p);++j)
                cord(25,55,[&](float t){
                    // Spend two thirds of the samples on the curved tip.
                    float path=t<1.f/3?1.68f*t:.56f+.66f*(t-1.f/3);
                    return onPanel(trim.scroll(p,j,path));
                },1.18f,.65f,true);
            for(float f:{.072f,.874f})
                cord(24,66,[&](float u){return stitch(roll,u,f,.55f);},1.12f,1,true);
            for(int j=0;j<pin.ornaments(p);++j){
                cord(25,47,[&](float t){
                    auto mark=pin.ornament(p,j,t);
                    return stitch(roll,float(mark.u),float(mark.v),.55f);
                },.79f,1,true);
            }
            if(p%2)continue;
            if(high)cord(18,24,[&](float t){return mm(pin.strap(joint,p,t));},3.8f,.41f);
            cord(24,35,[&](float t){return high?to(mm(pin.frog(joint,p,t))):onPanel(trim.loop(p,t));},1.50f,1,true);
            cord(8,42,[&](float t){
                auto a=trim.tail(p,t);
                return stitch(panel,float(a.u),float(a.v),1.45f+.43f*std::sin(pi*t));
            },4.1f,.34f,true);
        }
        P center=mm(pin.center(joint));
        V3 o=to(center+V3{0,1,0}),axis{0,-1,0};float k=scale;
        GeoRecipe button(AssetKind::Character);
        button.lathe(9,o,axis,{{1.23f*k,-.24f},{1.39f*k,-.093f},{1.39f*k,.129f},{1.24f*k,.20f},{1.18f*k,.225f}},72);
        button.ring(24,o+axis*.24f,axis,1.19f*k,.093f);
        button.oval(24,o+axis*.21f,{1.068f*k,.078f,1.068f*k},52,26);
        button.ring(9,o+axis*.32f,axis,.977f*k,.041f);
        for(int j=0;j<8;++j){
            float a=2*pi*j/8;
            button.oval(9,o+axis*.316f+P{.58f*std::cos(a),0,.58f*std::sin(a)}*k,{.354f*k,.067f,.141f*k},22,12,a);
        }
        button.oval(9,o+axis*.325f,{.215f,.101f,.215f},22,16);
        button.tessellate(density);
        for(const auto& fitting:button.parts)m.append(surface(fitting));
    }
};
}
MeshBuffer tailored(const Part& spec,const Dressing* fit){
    Dress piece(spec,fit);piece.make(true);
    return std::move(piece.m);
}
} // namespace af
