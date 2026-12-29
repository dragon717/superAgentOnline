#pragma once
#include "af/TextureRecipe.h"
namespace af::texture {
struct Step {
    NodeOp op;
    uint8_t a,b;
    int period;
    float fraction,scale,bias;
    uint32_t salt;
};
struct Plan {
    std::array<Step,NodeGraph::capacity> steps;
    int count;
    bool patch;
};
struct alignas(64) Scratch {float u[8],v[8],patch[8],result[8];};
struct Target {
    const TextureRecipe& recipe;
    const Plan& plan;
    Texture& image;
    float *pr,*pg,*pb;
};
Plan compile(const TextureRecipe& r);
V3 patch(const PatchBook& book,float u,float v,int period,uint32_t salt);
void scalarRows(Target&,int,int,Scratch&);
void avxRows(Target&,int,int,Scratch&);
void neonRows(Target&,int,int,Scratch&);
bool hasAvx2();
bool hasNeon();
void resolve(Texture&,const TextureRecipe&,int,int,const float*,const float*,const float*,bool);
struct Scalar {
    using F=float;using U=uint32_t;
    static constexpr int width=1;
    static F lo(F a,F b){return std::min(a,b);}
    static F hi(F a,F b){return std::max(a,b);}
    static F sqrt(F a){return std::sqrt(a);}
    static F floor(F a){return std::floor(a);}
    static F step(F a,F b){return a>=b?1.f:0.f;}
    static U integer(F a){return U(a);}
    static F real(U a){return F(a);}
    static U wrap(U i,int shift,int n){
        int a=int(i)+shift;return U(a<0?a+n:(a>=n?a-n:a));
    }
    static F load(const float* p){return *p;}
    static void store(float* p,F v){*p=v;}
};
inline uint32_t mix32(uint32_t h){
    h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;return h;
}
inline uint32_t lattice(uint32_t x,uint32_t y,uint32_t salt){
    return mix32((x*0x8da6b343u)^(y*0xd8163841u)^salt);
}
}
