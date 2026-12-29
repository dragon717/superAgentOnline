#pragma once
#include "Core.h"
namespace af::courier {
// A two-over/two-under twill. Each yarn is crimped by the crossing yarn,
// with a small helical relief and a constant dye load along each thread.
// All distances are in millimetres. 48 is a multiple of the four-end repeat.
struct Twill {
    static constexpr int ends=48;
    static constexpr float mm=24.f;
    struct Texel {V3 dye;float height,rough;};
    std::array<float,ends*2> slub{};
    explicit Twill(uint64_t seed){
        for(size_t i=0;i<slub.size();++i)slub[i]=float(hash64(seed+i)>>40)/16777216.f-.5f;
    }
    Texel sample(float u,float v) const {
        float x=(u-std::floor(u))*ends,y=(v-std::floor(v))*ends;
        int i=int(x)%ends,j=int(y)%ends;
        auto yarn=[](float along,float crossDistance,float lift,float fibre){
            const float radius=std::sqrt(sat(1-3.89f*crossDistance*crossDistance));
            const float twist=std::cos(2*pi*(along*1.25f+crossDistance*3.1f+fibre));
            return .101f*radius+.042f*lift+radius*(.007f*twist+.013f*fibre);
        };
        float a=yarn(y,x-std::floor(x)-.5f,std::cos(.5f*pi*(i-y)),slub[i]);
        float b=yarn(x,y-std::floor(y)-.5f,-std::cos(.5f*pi*(x-j-1)),slub[j+ends]);
        const float top=smooth(.5f+(a-b)/.023f);
        const float height=lerp(b,a,top),crown=sat(height/.149f);
        const float load=lerp(slub[j+ends],slub[i],top);
        // A02 cloth midtone + darker weft, measured from the design swatches.
        V3 dye=lerp({97,44,36},{119,59,46},top)*(.872f+.245f*crown+.145f*load);
        return {dye,height,.847f-.127f*crown+.031f*load};
    }
    V3 normal(float u,float v,float step) const {
        const float dx=sample(u+step,v).height-sample(u-step,v).height;
        const float dy=sample(u,v+step).height-sample(u,v-step).height;
        return unit({-dx,-dy,2*mm*step});
    }
};
}
