#include "af/Api.h"
#include "af/TextureRecipe.h"
#include "af/GeoSynth.h"
#include <new>
struct af_context {
    af::AssetKind owner;
    af::Jobs jobs;
    af::Texture surface;
    af::Geometry geo;
    af_context(af::AssetKind kind,unsigned n):owner(kind),jobs(n){}
};
namespace {
template<class F>int protect(F f){
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try{return f();}catch(...){return 0;}
#else
    return f();
#endif
}
int textureBuild(af_context* c,const af::TextureRecipe& recipe,unsigned width,unsigned height,af_texture_view* v){
    if(!v||!c||!af::canApply(c->owner,recipe.owner)||width>8192||height>8192)return 0;
    *v={};auto& t=c->surface;if(!t.generate(recipe,int(width),int(height),c->jobs))return 0;
    *v={width,height,t.albedo.data(),t.normal.data(),t.roughness.data(),t.ao.data(),t.height.data()};return 1;
}
}
extern "C" af_context* af_create(unsigned kind,unsigned workers){
    if(kind>255||!af::allowed(af::AssetKind(kind)))return nullptr;
    af_context* c=nullptr;
    protect([&](){c=new(std::nothrow) af_context(af::AssetKind(kind),workers);return c?1:0;});
    return c;
}
extern "C" void af_destroy(af_context* c){delete c;}
extern "C" int af_texture(af_context* c,uint64_t seed,unsigned w,unsigned h,af_texture_view* v){
    if(v)*v={};if(!c||!v)return 0;
    return protect([&](){return textureBuild(c,af::TextureRecipe::surface(c->owner,seed),w,h,v);});
}
extern "C" int af_texture_from_recipe(af_context* c,const uint8_t* data,size_t n,unsigned w,unsigned h,af_texture_view* v){
    if(v)*v={};
    if(!data||!v||!c||n>=32768)return 0;
    return protect([&](){af::TextureRecipe r;if(!af::decode({data,n},r))return 0;return textureBuild(c,r,w,h,v);});
}
extern "C" int af_mesh_from_recipe(af_context* c,const uint8_t* data,size_t n,af_mesh_view* v){
    if(v)*v={};
    if(!data||!v||!c||n>=32768)return 0;
    return protect([&](){
        af::GeoRecipe r;if(!af::decode({data,n},r)||!af::canApply(c->owner,r.owner)||!c->geo.build(r,c->jobs))return 0;
        const auto& m=c->geo.mesh;
        *v={m.size(),m.faces(),m.x.data(),m.y.data(),m.z.data(),m.nx.data(),m.ny.data(),m.nz.data(),
            m.u.data(),m.v.data(),m.curvature.data(),m.material.data(),m.indices.data()};return 1;
    });
}
