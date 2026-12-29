#include "Play/AF/WayfinderAsset.h"
#include "Play/Waypoints.h"
#include "Play/Regions.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace ain;
using namespace ain::afedit;
using namespace ain::play;
std::vector<uint8_t> bytes(const std::string& file){
    std::ifstream f(file,std::ios::binary);assert(f);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f),{});
}
int main(int argc,char** argv){
    auto source=bytes("Art/People/Wayfinder.bin");
    Wayfinder asset;
    assert(asset.load(source.data(),source.size()));
    assert(!asset.load(source.data(),source.size()-1));
    assert(!asset.load(nullptr,0));
    double top[2]{},width[2]{};
    for(int tier=0;tier<2;tier++){
        const auto& lod=asset.levels[tier];
        for(auto& v:lod.points){
            top[tier]=std::max<double>(top[tier],v.p[2]);
            width[tier]=std::max<double>(width[tier],std::abs(v.p[0]));
        }
        assert(lod.primaryCount==5 && std::abs(top[tier]-5.4)<.005);
        for(int i=0;i<int(lod.primaryCount);i++){
            double last=0;
            for(int k=0;k<=120;k++){
                double theta=WingMotion::angle(i,lod.primaryCount,k/120.);
                assert(theta>=last && theta<=1.5);
                last=theta;
            }
            assert(last>1.2 && WingMotion::angle(i,lod.primaryCount,0)==0);
        }
    }
    assert(std::abs(width[0]-width[1])<.005);
    std::printf("PASS AF height %.4f width %.4f LOD change %.3f mm, rest to spread and back\n",
        top[0],width[0]*2,1000.*std::abs(width[0]-width[1]));
    if(argc==2){
        auto base=bytes(std::string(argv[1])+"/FirstFloor.v6");
        Regions pages;
        std::ifstream file("LocalProof/Stream/Field.regions",std::ios::binary|std::ios::ate);
        assert(pages.open(file.tellg(),[&](uint64_t offset,void* dst,size_t n){
            return bool(file.seekg(offset).read(static_cast<char*>(dst),n));
        }));
        Session s;s.catalogue=pages.objects();assert(s.load(base));
        bool found=false;
        for(auto suffix:{"FirstFloor.v6.matter","FirstFloor.v6.matter.b"}){
            auto companion=bytes(std::string(argv[1])+"/"+suffix);
            if(s.loadMatter(base,companion)){found=true;break;}
        }
        assert(found);
        World ground;
        pages.sync(s.sim.breakage);assert(pages.collision(ground,s.player.foot));
        std::printf("PASS v6 + paired destruction state, %zu loaded faces, can stand %d\n",
            ground.faces.size(),int(canStand(ground,s.player,s.player.foot)));
    }
}
