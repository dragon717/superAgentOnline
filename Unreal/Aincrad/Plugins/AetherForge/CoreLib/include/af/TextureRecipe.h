#pragma once
#include "NodeGraph.h"
namespace af {
enum class Backend:uint8_t { Scalar,Native,Avx2 };
bool available(Backend b);
const char* backendName(Backend b);
struct PatchBook {
    static constexpr unsigned count=16, edge=20;
    std::array<uint8_t,count*edge*edge*3> rgb{};
    std::array<float,count> mean{},deviation{},angle{};
    bool ready{};
};
struct TextureRecipe {
    AssetKind owner{AssetKind::Unknown};
    uint64_t seed=1;
    NodeGraph graph;
    V3 tint{.33f,.41f,.47f};
    float contrast=1,relief=.014f,roughness=.52f,metallic=0,patchMix=0,zoom=1;
    PatchBook patches;
    static TextureRecipe surface(AssetKind kind,uint64_t seed);
    bool learn(std::span<const uint8_t> rgb,unsigned w,unsigned h);
    bool valid()const;
};
struct Slab {V3 diffuse,f0;float roughness;};
Slab substrate(V3 base,float metallic,float specular,float roughness);
float evaluate(const TextureRecipe& r,float u,float v);
V3 scharr(const float* pixels,int width,int height,int x,int y,float strength);
struct MaterialCheck {
    size_t normals{},pbr{},wrap{};
    bool ok()const{return !(normals||pbr||wrap);}
};
struct Texture {
    int width{},rows{};
    std::vector<float> height;
    std::vector<uint32_t> albedo,normal;
    std::vector<uint8_t> roughness,ao;
    bool changed{},resampled{};
    bool generate(const TextureRecipe&,int w,int h,Jobs&,Backend b=Backend::Native);
    MaterialCheck checkMaterial() const;
    AssetKind kind() const{return last.owner;}
    size_t bytes() const;
    uint64_t digest() const;
private:
    Backend lastBackend{Backend::Native};
    uint64_t fieldKey{},shadeKey{};
    TextureRecipe last;
    std::vector<float> patchR,patchG,patchB;
};
std::vector<uint8_t> encode(const TextureRecipe&);
bool decode(std::span<const uint8_t>,TextureRecipe&);
}
