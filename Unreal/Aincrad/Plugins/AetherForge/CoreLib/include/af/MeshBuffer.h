#pragma once
#include "Core.h"
#include "Palette.h"
namespace af {
struct Bone { V3 a,b; float radius; };
struct Weights {
    std::array<uint16_t,4> index{};
    std::array<float,4> value{};
    float sum()const{return value[0]+value[1]+value[2]+value[3];}
};
Weights weights(V3 p,std::span<const Bone> bones,float softness);
struct UV { float u,v; };
using SeamRule=bool(*)(V3 a,V3 b,void* context);
// Compact sRGB plus perceptual roughness. Kept per vertex so both the
// editor preview and a studio export see exactly the same surface state.
struct Finish {
    uint8_t r,g,b,rough;
    static Finish pack(V3 srgb,float roughness){
        auto byte=[](float v){return uint8_t(std::clamp(v+.5f,0.f,255.f));};
        return {byte(srgb.x),byte(srgb.y),byte(srgb.z),byte(255.f*roughness)};
    }
    V3 color()const{return {float(r),float(g),float(b)};}
};
static_assert(sizeof(Finish)==4);
struct MeshBuffer {
    AssetKind owner{AssetKind::Unknown};
    std::vector<float> x,y,z,nx,ny,nz,u,v,curvature;
    std::vector<uint8_t> material;
    std::vector<Finish> finish;
    std::vector<uint32_t> indices;
    size_t size()const{return x.size();}
    size_t faces()const{return indices.size()/3;}
    void reserve(size_t verts,size_t triangles);
    uint32_t vertex(V3 p,V3 normal,uint8_t mat,float texU,float texV,float curvatureWeight=0);
    void tri(uint32_t a,uint32_t b,uint32_t c);
    V3 pos(size_t i)const{return {x[i],y[i],z[i]};}
    V3 normal(size_t i)const{return {nx[i],ny[i],nz[i]};}
    std::array<UV,3> faceUV(size_t face,SeamRule rule=nullptr,void* context=nullptr)const;
    void append(const MeshBuffer& from);
    void replace(size_t first,size_t indexOffset,const MeshBuffer& from);
    uint64_t digest()const;
    size_t bytes()const;
};
struct Topology {
    uint32_t boundary{},nonManifold{},reversed{},bowties{},degenerate{},invalid{},components{};
    int euler{};
    bool closed()const{return components && !(boundary||nonManifold||reversed||bowties||degenerate||invalid);}
};
Topology audit(const MeshBuffer& m);
}
