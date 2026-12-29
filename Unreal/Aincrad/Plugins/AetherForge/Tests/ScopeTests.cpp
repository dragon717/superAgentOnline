#include "af/GeoSynth.h"
#include "af/TextureRecipe.h"
#include "af/Api.h"
#include <cstdio>
using namespace af;
int main(){
    Jobs jobs(2);
    for(auto name:{"","unknown","giant","wildlife","building","stone","terrain","foliage","item","Character ","npc2"})
        if(allowed(classify(name)))return 1;
    if(af_create(0,1)||af_create(256+1,1))return 2;
    for(unsigned n=0;n<256;++n)if(allowed(AssetKind(n))!=(n==1||n==2))return 3;
    for(auto kind:{AssetKind::Unknown,AssetKind(200),AssetKind::Character,AssetKind::Monster}){
        GeoRecipe r(kind,20261228);r.oval(1,{0,0,0},{1,1.2f,1});
        TextureRecipe t=TextureRecipe::surface(kind,24);
        Texture tex;Geometry geo;const bool ok=allowed(kind);
        if(geo.build(r,jobs)!=ok||tex.generate(t,11,9,jobs)!=ok)return 4;
        if(r.valid()!=ok||t.valid()!=ok||encode(r).empty()==ok||encode(t).empty()==ok)return 5;
        if(!ok)continue;
        auto m=encode(r),mats=encode(t);
        for(auto target:{AssetKind::Character,AssetKind::Monster}){
            auto* c=af_create(unsigned(target),1);af_mesh_view mv{};af_texture_view tv{};
            auto x=af_mesh_from_recipe(c,m.data(),m.size(),&mv);
            auto y=af_texture_from_recipe(c,mats.data(),mats.size(),8,8,&tv);
            af_destroy(c);
            if(bool(x)!=canApply(target,kind)||bool(y)!=canApply(target,kind))return 6;
        }
        auto corrupt=[](auto& packet,uint8_t value){
            packet[4]=value;uint64_t sum=digestBytes(packet.data(),packet.size()-8);
            for(int i=0;i<8;++i)packet[packet.size()-8+i]=uint8_t(sum>>(8*i));
        };
        for(auto id:{0,3,255}){
            corrupt(m,uint8_t(id));corrupt(mats,uint8_t(id));GeoRecipe parsed;TextureRecipe read;
            if(decode(m,parsed)||decode(mats,read))return 7;
        }
    }
    puts("PASS only character + monster, 254 rejected tags, blocked cross-owner and unknown recipes");return 0;
}
