#pragma once
#include "Estuary.h"
#include <initializer_list>
namespace ain::tide {
using Ink=uint32_t;
inline Ink shade(Ink c,double value){
    auto q=[&](int shift){return uint32_t(std::clamp(((c>>shift)&255)*value,0.,255.))<<shift;};
    return q(16)+q(8)+q(0);
}
inline Ink mix(Ink c,Ink d,double t){
    auto q=[&](int shift){return uint32_t(((c>>shift)&255)*(1.-sat(t))+((d>>shift)&255)*sat(t))<<shift;};
    return q(16)+q(8)+q(0);
}
struct Frame {
    V o{},x=east,y=north,z=up;
    V at(double a,double b,double c)const{return o+x*a+y*b+z*c;}
    Frame moved(double a,double b,double c)const{return {at(a,b,c),x,y,z};}
    Frame tilted(double a)const{
        const double c=std::cos(a),s=std::sin(a);
        return {o,x*c+z*s,y,z*c-x*s};
    }
    Frame yawed(double a)const{
        const double c=std::cos(a),s=std::sin(a);
        return {o,x*c+y*s,y*c-x*s,z};
    }
    Frame rolled(double a)const{
        const double c=std::cos(a),s=std::sin(a);
        return {o,x,y*c+z*s,z*c-y*s};
    }
};
struct Face { V a,b,c;Ink ink;double glow; };
struct Rib {V p;double wide,high;};
struct Clay {
    std::vector<Face> faces;
    void tri(V a,V b,V c,Ink col,double light=0){
        faces.push_back({a,b,c,col,light});
    }
    void quad(V a,V b,V c,V d,Ink col,double light=0){
        tri(a,b,c,col,light);tri(c,d,a,col,light);
    }
    void skin(V a,V b,V c,V d,V core,Ink ink,double light=0){
        if(dot(cross(b-a,c-a),a-core)<0)quad(a,d,c,b,ink,light);
        else quad(a,b,c,d,ink,light);
    }
    void box(Frame f,V size,Ink color,double light=0);
    void beam(V a,V b,double width,double depth,Ink c,double light=0);
    void tube(V a,V b,double width,double end,Ink c,int n=9,double light=0);
    void loft(std::initializer_list<Rib> ribs,V lateral,Ink color,int sides=10,double light=0);
    void oval(Frame f,V radius,Ink c,int n=10,int rows=6,double light=0);
    void ridge(V a,V b,V c,V normal,double thick,Ink col,double light=0);
    void arc(V center,V a,V b,double size,double start,double end,double width,Ink c,int n,double light=0);
};
constexpr Ink ivory=0xeee5cf, chalk=0xc9c5b9, shale=0x737b7a, slate=0x465360,
              gold=0xcb884b, brass=0x945f39, coral=0xfa773d, teal=0x75d8d7,
              pale=0xf9efd5, obsidian=0x243440;
void effects(Clay& m,const State& s);
void traceGround(Clay& m,const State& s,V p,double r,double width,Ink color,double glow,double begin=0.,double end=2*pi,int n=58);
}
