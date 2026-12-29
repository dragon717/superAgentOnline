#pragma once
#include "af/Render.h"
#include "af/CourierWeave.h"
#include <fstream>

namespace af::review {
// Positions accompany the interleaved sRGB/roughness so an importer can reject
// any vertex reordering. This is a studio interchange file, not recipe state.
inline bool finishFile(const std::string& file,const MeshBuffer& mesh){
    if(mesh.owner!=AssetKind::Character || mesh.finish.size()!=mesh.size())return false;
    std::ofstream f(file,std::ios::binary);
    const uint32_t header[]={0x31434641,uint32_t(mesh.size())};
    f.write(reinterpret_cast<const char*>(header),sizeof(header));
    for(size_t i=0;i<mesh.size();++i){
        float point[]={mesh.x[i],mesh.y[i],mesh.z[i]};
        f.write(reinterpret_cast<const char*>(point),sizeof(point));
        f.write(reinterpret_cast<const char*>(&mesh.finish[i]),sizeof(Finish));
    }
    f.close();return bool(f);
}
// A compact 24 mm repeat for a live character. Normal slopes, dye
// luminance and roughness come from exactly the same crossing as the PNGs.
inline bool streamTwill(std::ostream& out,const GeoRecipe& r){
    if(r.owner!=AssetKind::Character)return false;
    constexpr int n=256;
    courier::Twill twill(r.seed);
    std::vector<uint8_t> tile(n*n*4);
    auto byte=[](float a){return uint8_t(std::clamp(a*255+.5f,0.f,255.f));};
    for(int y=0;y<n;++y)for(int x=0;x<n;++x){
        const float u=(x+.5f)/n,v=(y+.5f)/n;
        const auto q=twill.sample(u,v);
        const auto direction=twill.normal(u,v,1.f/n);
        int i=4*(y*n+x);
        tile[i]=byte(.5f+.5f*direction.x);
        tile[i+1]=byte(.5f+.5f*direction.y);
        tile[i+2]=byte((.2126f*q.dye.x+.7152f*q.dye.y+.0722f*q.dye.z)/128);
        tile[i+3]=byte(q.rough);
    }
    out.write(reinterpret_cast<const char*>(tile.data()),std::streamsize(tile.size()));
    return bool(out);
}
inline bool fabricMaps(const std::string& dir,const GeoRecipe& recipe,int n=512){
    if(recipe.owner!=AssetKind::Character||n<64||n>4096)return false;
    courier::Twill cloth(recipe.seed);
    const float d=1.f/n;
    std::vector<uint8_t> rgb(n*n*3),normal(n*n*3),rough(n*n),height(n*n);
    std::vector<float> h(n*n);
    auto byte=[](float v){return uint8_t(std::clamp(v+.5f,0.f,255.f));};
    for(int y=0;y<n;++y)for(int x=0;x<n;++x){
        int k=y*n+x;
        auto t=cloth.sample((x+.5f)*d,1-(y+.5f)*d);
        h[k]=t.height;
        height[k]=byte(255*(t.height+.05f)/.21f);
        rough[k]=byte(t.rough*255);
        for(int i=0;i<3;i++)rgb[k*3+i]=byte(t.dye[i]);
    }
    // Wrapped differences in UV space. PNG rows run downwards, +V runs up.
    auto at=[&](int x,int y){return h[(y+n)%n*n+(x+n)%n];};
    for(int y=0;y<n;++y)for(int x=0;x<n;++x){
        V3 N=unit({at(x-1,y)-at(x+1,y),at(x,y+1)-at(x,y-1),2*d*courier::Twill::mm});
        for(int i=0;i<3;i++)normal[(y*n+x)*3+i]=byte(127.5f*(N[i]+1));
    }
    auto save=[&](const char* name,const auto& a,int channels){
        return writeBytes(dir+name,makePNG(a.data(),n,n,channels));
    };
    return save("twill-color.png",rgb,3)&&save("twill-normal-gl.png",normal,3)&&
           save("twill-rough.png",rough,1)&&save("twill-height.png",height,1);
}
}
