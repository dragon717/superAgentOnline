#pragma once
#include "Course.h"
#include "Math.h"
namespace ain::lesson {
// The laboratory always uses a 2:1 gate. Drawing coordinates are expressed
// in units of gate height. The GM allocates a canvas only when it is visible.
// All buffers have fixed ceilings and are reused on every frame.
struct Canvas {
    static constexpr int maxWidth=768,capacity=maxWidth*maxWidth/2;
    Vec film[capacity],a[capacity],b[capacity];
    float depth[capacity],field[capacity];
    unsigned char stencil[capacity];
    unsigned rgba[capacity];
    int w=0,h=0,size=0,id=0,raw=0,tick=0;
    int work=0,secondary=0,invalid=0;
    float unitPx=0,time=0,u=0;
    int index(int x,int y)const{return limit(x,0,w-1)+w*limit(y,0,h-1);}
    V2 at(int x,int y)const{return {(x+.5f)*unitPx,(y+.5f)*unitPx};}
    Vec sample(const Vec* src,float x,float y,int stride,int rows)const{
        x=clamp(x,0,float(stride-1));y=clamp(y,0,float(rows-1));
        const int i=int(x),j=int(y),p=i+j*stride,dx=i+1<stride?1:0,dy=j+1<rows?stride:0;
        return blend(blend(src[p],src[p+dx],x-i),blend(src[p+dy],src[p+dx+dy],x-i),y-j);
    }
    Vec sample(const Vec* src,float x,float y)const{return sample(src,x,y,w,h);}
    Vec tap(const Vec* src,V2 p)const{return sample(src,p.x*h-.5f,p.y*h-.5f);}
    template<class F> void pixels(F fn){
        for(int y=0,i=0;y<h;++y)for(int x=0;x<w;++x,++i)fn(i,x,y,at(x,y));
    }
    template<class F> void region(V2 p,V2 q,F fn){
        int x0=limit(int(p.x*h)-1,0,w),x1=limit(int(q.x*h)+2,0,w);
        int y0=limit(int(p.y*h)-1,0,h),y1=limit(int(q.y*h)+2,0,h);
        for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x)fn(y*w+x,at(x,y));
    }
    void paint(int i,Vec c,float alpha=1){film[i]=blend(film[i],c,clamp(alpha));}
    void surface(bool grid=false){
        pixels([&](int i,int x,int y,V2 p){
            float glow=clamp(1-sq(p.x-.92f)*.65f-sq(p.y-.3f));
            film[i]=blend(night,slate,glow*.55f);
            if(grid&&((x*10)%h<10||(y*10)%h<10))film[i]+=Vec(.032f);
        });
    }
    void rect(V2 corner,V2 end,Vec c,float opacity=1.f){
        const V2 mid=(corner+end)*.5f,extent=(end-corner)*.5f;
        region(corner,end,[&](int i,V2 p){auto v=p-mid;paint(i,c,opacity*clamp(.5f-h*high(absf(v.x)-extent.x,absf(v.y)-extent.y)));});
    }
    void disk(V2 centre,float r,Vec c,float opacity=1.f){
        V2 d(r,r);
        region(centre-d,centre+d,[&](int i,V2 p){paint(i,c,opacity*clamp(.5f+h*(r-mag(p-centre))));});
    }
    void glow(V2 centre,float r,Vec c,float gain=1){
        V2 d(r,r);
        region(centre-d,centre+d,[&](int i,V2 p){
            V2 v=p-centre;
            film[i]+=c*(sq(clamp(1-dot(v,v)/(r*r)))*gain);
        });
    }
    void ring(V2 centre,float r,Vec c,float width=.007f,float opacity=1){
        V2 d(r+width,r+width);
        region(centre-d,centre+d,[&](int i,V2 p){
            paint(i,c,opacity*clamp(.5f+h*(width*.5f-absf(mag(p-centre)-r))));
        });
    }
    void line(V2 p,V2 q,Vec c,float width=.008f,float opacity=1){
        V2 v=q-p;float k=1/high(1.e-12f,dot(v,v));
        V2 l(low(p.x,q.x)-width,low(p.y,q.y)-width),r(high(p.x,q.x)+width,high(p.y,q.y)+width);
        region(l,r,[&](int i,V2 pt){
            V2 d=pt-p;
            float distance=mag(d-v*clamp(dot(d,v)*k));
            paint(i,c,opacity*clamp(.5f+h*(.5f*width-distance)));
        });
    }
    void outline(V2 p,V2 q,Vec c,float width=.006f,float opacity=1){
        line(p,{q.x,p.y},c,width,opacity);line({q.x,p.y},q,c,width,opacity);
        line(p,{p.x,q.y},c,width,opacity);line({p.x,q.y},q,c,width,opacity);
    }
    void arrow(V2 p,V2 q,Vec c,float width=.009f,float factor=1.f){
        auto v=unit(q-p)*(.036f*factor);
        line(p,q,c,width);line(q,q-v+perp(v)*.52f,c,width);line(q,q-v-perp(v)*.52f,c,width);
    }
    static Vec bary(V2 p,V2 v0,V2 v1,V2 v2){
        float denom=cross(v1-v0,v2-v0);if(absf(denom)<1.e-11f)return {-1,-1,-1};
        float x=cross(v1-p,v2-p)/denom,y=cross(v2-p,v0-p)/denom;
        return {x,y,1.f-x-y};
    }
    static bool inside(Vec l){return l.x>=-1.e-6f&&l.y>=-1.e-6f&&l.z>=-1.e-6f;}
    template<class F> void tri(V2 v0,V2 v1,V2 v2,F shade){
        V2 l(low(v0.x,low(v1.x,v2.x)),low(v0.y,low(v1.y,v2.y)));
        V2 r(high(v0.x,high(v1.x,v2.x)),high(v0.y,high(v1.y,v2.y)));
        region(l,r,[&](int i,V2 p){
            Vec weights=bary(p,v0,v1,v2);
            if(inside(weights))shade(i,weights);
        });
    }
    void face(V2 v0,V2 v1,V2 v2,Vec c,float opacity=1){
        tri(v0,v1,v2,[&](int i,Vec){paint(i,c,opacity);});
    }
    void wire(V2 v0,V2 v1,V2 v2,Vec c,float weight=.005f){
        line(v0,v1,c,weight);line(v1,v2,c,weight);line(v2,v0,c,weight);
    }
    void quad(V2 p,V2 q,V2 r,V2 s,Vec c){
        face(p,q,r,c);face(p,r,s,c);
    }
    void split(float x=1.f){line({x,.04f},{x,.96f},ivory,.004f,.58f);}
    // Diagnostic counters use a tiny seven-segment readout, so both ports can
    // show exact sample, submission and triangle counts without a font atlas.
    void number(int value,V2 end,Vec ink,float radius=.028f){
        constexpr int segments[]={63,6,91,79,102,109,125,7,127,111};
        constexpr V2 pts[]={{-1,-1},{0,-1},{0,0},{0,1},{-1,1},{-1,0}};
        do{
            int mask=segments[value%10];
            for(int k=0;k<7;k++)if((mask>>k)&1)
                line(end+pts[k==6?5:k]*radius,end+pts[k==6?2:(k+1)%6]*radius,ink,.17f*radius);
            value/=10;end.x-=1.65f*radius;
        }while(value>0);
    }
#include "Geometry.inl"
#include "Lighting.inl"
#include "Lens.inl"
#include "Effects.inl"
#include "Motion.inl"
    bool render(int topic,int value,int frame,int width){
        if(!valid(topic)||width<96||width>maxWidth||width%2||value<topics[topic-1].lo||
           value>topics[topic-1].hi||frame<0||frame>=360)return false;
        id=topic;raw=value;tick=frame;time=tick/60.f;
        const auto& spec=topics[id-1];
        u=float(raw-spec.lo)/(spec.hi-spec.lo);work=secondary=invalid=0;
        w=width;h=w/2;size=w*h;unitPx=1.f/h;
        if(id<=20)geometry();
        else if(id<=40)lighting();
        else if(id<=60)lens();
        else if(id<=80)effects();
        else motion();
        for(int i=0;i<size;++i){
            Vec s=film[i];
            if(!__builtin_isfinite(s.x+s.y+s.z)){++invalid;rgba[i]=0xffff00ffu;continue;}
            rgba[i]=0xff000000u|(unsigned(clamp(s.z)*255+.5f)<<16)|
                (unsigned(clamp(s.y)*255+.5f)<<8)|unsigned(clamp(s.x)*255+.5f);
        }
        return invalid==0;
    }
};
} // namespace ain::lesson
