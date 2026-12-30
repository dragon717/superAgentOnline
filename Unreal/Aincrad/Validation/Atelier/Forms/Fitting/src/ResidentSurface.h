#pragma once
#include "FieldPortrait.h"
namespace studioPhoto {
// Revisions predating cut-specific finishes have no finish or damp byte.
template<class T>auto stamp(const T& v,int)->decltype(float(v.finish)){
    return unsigned(v.finish)?-1.f-float(v.finish)-float(v.damp)/1020.f:0.f;
}
template<class T>float stamp(const T&,long){return 0.f;}
inline void actorSurface(const Mesh& mesh,Geometry& g){
    const auto first=unsigned(g.points.size());
    for(const auto& v:mesh.vertices){
        const auto& p=v.position;
        const auto& n=v.normal;
        const bool eye=v.surface==SurfaceGroup::Globe;
        const float kind=eye?-1.f:stamp(v,0);
        g.points.push_back({float(p.x),float(p.y),float(p.z),kind<-1.5f?-1.f-v.metal:.63f,
            float(n.x),float(n.y),float(n.z),eye?.48f:v.rough,float(v.u),float(v.v),kind,float(v.color&0xffffff)});
    }
    for(auto k:mesh.indices){assert(k<mesh.vertices.size());g.indices.push_back(first+k);}
}
}
