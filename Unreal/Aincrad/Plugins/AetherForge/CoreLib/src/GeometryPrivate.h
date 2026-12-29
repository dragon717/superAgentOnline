#pragma once
#include "af/GeoSynth.h"
namespace af {
// Measured from the generated lower layers, in world millimetres.
struct Dressing {
    static constexpr int segments=116;
    std::array<float,segments+1> strap{};
    // The shoulder cap is measured after shaping and fairing the sleeve.
    // Preserve separate left and right samples for asymmetric creases.
    std::array<float,61> crown{};
    float top(float x)const{
        float a=std::clamp(x*.1f+30.f,0.f,60.f);
        int i=std::min(int(a),59);
        return lerp(crown[i],crown[i+1],a-i);
    }
    float depth(float t)const{
        float q=sat(t)*segments;
        int i=std::min(int(q),segments-1);
        return lerp(strap[i],strap[i+1],q-i);
    }
};
MeshBuffer figureMesh(const Part&,uint32_t* rim=nullptr,uint32_t* count=nullptr,Dressing* fit=nullptr);
MeshBuffer tailored(const Part&,const Dressing* fit=nullptr);
MeshBuffer contour(const Part&,Jobs&,BuildStats&);
MeshBuffer surface(const Part&,const Part* anchor=nullptr,uint64_t seed=1,bool omitBase=false);
}
