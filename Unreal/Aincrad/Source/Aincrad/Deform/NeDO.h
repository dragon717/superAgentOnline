#pragma once
#include "Weights.h"

// No libc dependency. The portrait workshop builds this for freestanding wasm.
// A uniform rotation or unit conversion must rotate or scale every update.
namespace ain::nedo {
template<class V> inline double squared(V a){return a.x*a.x+a.y*a.y+a.z*a.z;}
template<class V> inline V limit(V v,double r){
    double s=squared(v);
    return s>r*r?v*(r/__builtin_sqrt(s)):v;
}
template<class V> struct History {
    V last{},applied{};
    V propose(V gradient,V neighbours,double rms,double radius)const{
        const double inv=1./rms;
        const V g=limit(gradient*inv,6.),old=limit(last*inv,6.),near=limit(neighbours*inv,6.);
        V y{};
        for(const auto& w:weights){
            V h=g*w[0]+old*w[1]+applied*w[2]+near*w[3];
            y=y+h*(w[4]/__builtin_sqrt(1.+squared(h)/3.));
        }
        return limit(y,radius*inv<2.5?radius*inv:2.5)*rms;
    }
    // A clipped or rejected proposal must never become phantom momentum.
    void commit(V gradient,V displacement,double rms){
        last=gradient;
        applied=limit(displacement*(1./rms),6.);
    }
};

// Rod coordinates and natural lengths are in millimetres for hair and fur.
// The first node is fixed. A bound plait can fix the last one as well.
template<class Point,int knots>inline void relaxRod(History<Point> (&history)[knots],
                                                   Point* x,const double* seg,bool tied=false){
    static_assert(knots>=3);
    auto inner=[](Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;};
    auto norm=[](Point p){return __builtin_sqrt(squared(p));};
    const int end=tied?knots-1:knots;
    Point gradient[knots]{},delta[knots]{};
    double base=0.,norm2=0.;
    for(int k=1;k<knots;k++){
        Point edge=x[k]-x[k-1];const double n=norm(edge),e=n-seg[k];
        base+=e*e;
        const Point g=n>1.e-8?edge*(e/n):Point{};
        gradient[k]=gradient[k]+g;gradient[k-1]=gradient[k-1]-g;
    }
    gradient[0]={};
    if(end<knots)gradient[end]={};
    for(int j=1;j<end;j++){
        gradient[j]=gradient[j]*(1./(j==knots-1?1.1:2.1));
        norm2+=inner(gradient[j],gradient[j]);
    }
    const double scale=__builtin_sqrt(norm2/(3.*(end-1)));
    if(scale<1.e-5){
        for(auto& h:history)h={};
        return;
    }
    double target=0.;
    for(int j=1;j<end;j++){
        Point near=j==knots-1?gradient[j-1]:(gradient[j-1]+gradient[j+1])*.5;
        auto step=history[j].propose(gradient[j],near,scale,.23*seg[j]);
        if(inner(step,gradient[j])<0.)delta[j]=step;
        target+=.1*inner(delta[j],delta[j]);
    }
    for(int j=1;j<knots;j++){
        const double e=norm((x[j]-x[j-1])+(delta[j]-delta[j-1]))-seg[j];
        target+=e*e;
    }
    for(int j=1;j<end;j++){
        const Point move=target<base?delta[j]:Point{};
        history[j].commit(gradient[j],move,scale);
        x[j]=x[j]+move;
    }
}
} // namespace ain::nedo
