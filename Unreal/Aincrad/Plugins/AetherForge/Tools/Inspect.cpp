#include "Bust.h"
#include "GuideFibres.h"
#include "CourierMaps.h"
#include "af/Render.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string_view>
int main(int argc,char**argv){
    using namespace af;
    if(argc<2||argc>4||(argc==4&&std::string_view(argv[3])!="bare"&&std::string_view(argv[3])!="hair"))return 64;
    std::string out=std::string(argv[1])+"/";std::filesystem::create_directories(out);
    Jobs jobs;bool hair=argc>3&&std::string(argv[3])=="hair";
    auto r=example::bust(0x8a575f0ab3f16c31ULL,1,hair);
    Geometry g;auto begin=std::chrono::steady_clock::now();
    bool built=g.build(r,jobs);double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    auto t=audit(g.mesh);
    std::printf("built=%d nodes=%zu ms=%.2f vertices=%zu faces=%zu boundary=%u overfull=%u reversed=%u bowties=%u degenerate=%u invalid=%u components=%u rejected=%zu\n",built,r.parts.size(),ms,g.mesh.size(),g.mesh.faces(),t.boundary,t.nonManifold,t.reversed,t.bowties,t.degenerate,t.invalid,t.components,g.stats.rejected);
    if(!built||!t.closed()){
        for(size_t i=0;i<r.parts.size();++i){
            GeoRecipe one(AssetKind::Character);one.parts.push_back(r.parts[i]);Geometry probe;bool made=probe.build(one,jobs);
            auto a=audit(probe.mesh);if(!made||!a.closed())
                std::printf("part=%zu made=%d rejected=%zu open=%u nonmanifold=%u bowtie=%u deg=%u\n",i,made,probe.stats.rejected,a.boundary,a.nonManifold,a.bowties,a.degenerate);
        }
    }
    if(built&&(!writeOBJ(out+(hair?"hair.obj":"bare.obj"),g.mesh)||!writeBytes(out+(hair?"hair.afg":"bare.afg"),encode(r))))return 1;
    if(built&&!review::finishFile(out+(hair?"hair.afc":"bare.afc"),g.mesh))return 1;
    if(built&&hair&&!review::fabricMaps(out,r))return 1;
    if(built&&!af::review::fibres(out+(hair?"hair.afh":"bare.afh"),r,g.mesh))return 1;
    if(built&&!renderPlate(out,g.mesh,hair))return 1;
    if(built&&!renderViews(out,g.mesh,argc>2?std::atoi(argv[2]):768))return 1;
    return built&&t.closed()?0:1;
}
