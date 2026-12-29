#include "Bust.h"
#include "af/Render.h"
#include <array>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <string_view>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
namespace {
using namespace af;
template<class T>bool parse(std::string_view text,T& value){
    auto result=std::from_chars(text.data(),text.data()+text.size(),value);
    return result.ec==std::errc{}&&result.ptr==text.data()+text.size();
}
bool respond(std::span<const uint8_t> data,std::span<const uint8_t> png){
    return std::fwrite(data.data(),1,data.size(),stdout)==data.size()&&
           (png.empty()||std::fwrite(png.data(),1,png.size(),stdout)==png.size());
}
}
int main(int argc,char** argv){
    using namespace af;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc!=8)return 64;
    std::string_view cmd=argv[1],tier=argv[4],view=argv[5],stage=argv[7];
    AssetKind kind=classify(argv[2]);
    uint64_t seed{};float lengthValue{};
    if(!allowed(kind)||!parse(argv[3],seed)||!parse(argv[6],lengthValue)||!std::isfinite(lengthValue)||
        lengthValue<.65f||lengthValue>1.28f||(tier!="full"&&tier!="250k")||(stage!="bare"&&stage!="hair"))return 64;
    std::array<uint8_t,32768> packet{};
    size_t n=std::fread(packet.data(),1,packet.size(),stdin);
    if(n>=packet.size()||std::ferror(stdin))return 65;
    Jobs jobs(6);
    if(cmd=="surface"){
        auto r=TextureRecipe::surface(kind,seed);
        if(n&&(!decode({packet.data(),n},r)||!canApply(kind,r.owner)))return 65;
        Texture maps;if(!maps.generate(r,512,512,jobs)||!maps.checkMaterial().ok())return 70;
        std::vector<uint8_t> pixels(512u*512*3);
        for(size_t i=0;i<maps.albedo.size();++i)for(int c=0;c<3;++c){
            float value=((maps.albedo[i]>>(8*c))&255)/255.f;
            pixels[3*i+c]=uint8_t(std::pow(value,1.f/2.2f)*255+.5f);
        }
        auto bytes=encode(r);
        std::printf("{\"kind\":\"%s\",\"seed\":\"%llu\",\"recipeBytes\":%zu,\"size\":512,\"pbrValid\":true}\n",
                    label(kind),(unsigned long long)r.seed,bytes.size());
        return respond(bytes,makePNG(pixels.data(),512,512,3))?0:74;
    }
    GeoRecipe recipe;
    if(cmd=="courier"&&kind==AssetKind::Character&&!n)recipe=example::bust(seed,lengthValue,stage=="hair",tier=="250k"?example::gameDetail:1.f);
    else if(cmd=="inspect"&&n){
        if(!decode({packet.data(),n},recipe)||!canApply(kind,recipe.owner))return 65;
    }else return 64;
    if(view!="none"&&view!="front"&&view!="angle"&&view!="side"&&view!="back"&&view!="wire"&&view!="clay")return 64;
    Geometry g;
    auto started=std::chrono::steady_clock::now();
    if(!g.build(recipe,jobs))return 70;
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
    auto t=audit(g.mesh);
    auto bytes=encode(recipe);
    if(bytes.empty())return 65;
    std::vector<uint8_t> image;
    if(view!="none"){
        float angle=(view=="angle"||view=="wire")?-45:view=="side"?-90:view=="back"?180:0;
        image=renderPNG(g.mesh,544,angle,view=="wire",view=="clay");
    }
    std::printf("{\"kind\":\"%s\",\"seed\":\"%llu\",\"recipeBytes\":%zu,\"vertices\":%zu,\"triangles\":%zu,"
                "\"meshBytes\":%zu,\"buildMs\":%.4f,\"closed\":%s,\"nonManifold\":%u,\"boundary\":%u,"
                "\"reversed\":%u,\"degenerate\":%u,\"bowties\":%u,\"invalid\":%u,\"digest\":\"%016llx\"}\n",
                label(kind),(unsigned long long)recipe.seed,bytes.size(),g.mesh.size(),g.mesh.faces(),
                g.mesh.bytes(),ms,t.closed()?"true":"false",t.nonManifold,t.boundary,t.reversed,t.degenerate,t.bowties,t.invalid,
                (unsigned long long)g.mesh.digest());
    return respond(bytes,image)?0:74;
}
