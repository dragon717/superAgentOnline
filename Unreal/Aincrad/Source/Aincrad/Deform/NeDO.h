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
} // namespace ain::nedo
