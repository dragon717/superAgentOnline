#pragma once
#include "Play/Plants.h"
#include "Spatial/Finish.h"
#include <map>
namespace ain::bake {
using Bounds=play::region_file::Bounds;
using K=breakage::Kind;
struct Inventory {
    std::vector<breakage::Piece> items;
    static K kind(int shade){
        switch(Finish(shade)){
            case Finish::Timber:case Finish::Bark:return K::Wood;
            case Finish::Bronze:case Finish::DarkIron:case Finish::MetalTrim:return K::Metal;
            case Finish::Glass:case Finish::FogGlass:case Finish::Lumen:return K::Glass;
            case Finish::Flag:case Finish::Leaves:case Finish::LeavesGold:case Finish::Vine:return K::Fabric;
            default:return K::Stone;
        }
    }
    // Use emitted primitives before triangle partitioning. Procedural surfaces
    // without a primitive boundary use small, material-specific spatial sections.
    std::vector<uint32_t> collect(const Part& part,bool local,const std::vector<unsigned char>& skip){
        std::vector<uint32_t> ids(part.tris.size());
        const auto& n=part.name;
        if(n=="F01.Plate" || n=="F02.Plate" || n=="F01.Terrain" || n=="F01.Lake" ||
           n=="F01.River" || n.find("Shell.")==0 || n.find("Basal.")==0 ||
           n.find("F01.Biome")==0 || n=="F01.RoadVerge")return ids;
        const bool bridge=n=="F01.StoneBridge";
        const auto offset=local?V{}:play::origin;
        std::map<std::array<int,4>,uint32_t> patches;
        size_t shape=0;
        uint32_t group=0;
        double railY=0.;
        auto create=[&](V p,K type,int band){
            items.push_back(breakage::box(p,p,type,band));return uint32_t(items.size());
        };
        for(size_t j=0;j<part.tris.size();j++){
            if(!skip.empty() && skip[j])continue;
            const auto& t=part.tris[j];
            const int shade=local?int(t.tone):int(finishOf(part,t));
            if(shade==int(Finish::Water))continue;
            if((n=="F01.Wainway" || n=="NorthFields.Meadow") &&
               (shade==int(Finish::Road) || shade==int(Finish::Meadow)))continue;
            while(shape<part.shapes.size() && part.shapes[shape].end<=j){++shape;group=0;}
            const V pos=(t.a+t.b+t.c)/3.-offset;
            const K type=bridge?K::Bridge:kind(shade);
            uint32_t id=0;
            const bool primitive=shape<part.shapes.size() && part.shapes[shape].first<=j;
            if(!bridge && primitive){
                if(!group)group=create(pos,type,255);
                id=group;
            }else{
                // Rail beams and pillar caps straddle deck joints. A beam must
                // break as a whole, never leave a single side floating in air.
                if(bridge && primitive && part.shapes[shape].first==j){
                    double lo=t.a.y,hi=lo;
                    for(size_t k=j;k<part.shapes[shape].end;++k){
                        const auto& q=part.tris[k];
                        lo=std::min({lo,q.a.y,q.b.y,q.c.y});hi=std::max({hi,q.a.y,q.b.y,q.c.y});
                    }
                    railY=(lo+hi)*.5;
                }
                const double y=bridge && primitive?railY:pos.y+offset.y;
                const int section=bridge?land::bridgeBand(y):255;
                auto key=bridge?std::array<int,4>{section,0,0,0}:std::array<int,4>{
                    int(std::floor(pos.x/2.)),int(std::floor(pos.y/2.)),int(std::floor(pos.z/2.)),int(type)};
                auto& mapped=patches[key];
                if(!mapped)mapped=create(pos,type,section);
                id=mapped;
            }
            ids[j]=id;auto& v=items[id-1];
            for(auto q:{t.a-offset,t.b-offset,t.c-offset}){
                v.lo[0]=std::min(v.lo[0],float(q.x));v.lo[1]=std::min(v.lo[1],float(q.y));v.lo[2]=std::min(v.lo[2],float(q.z));
                v.hi[0]=std::max(v.hi[0],float(q.x));v.hi[1]=std::max(v.hi[1],float(q.y));v.hi[2]=std::max(v.hi[2],float(q.z));
            }
        }
        return ids;
    }
    void plant(const plants::Placement& item){
        using namespace plants;
        const int species=item.species;
        const bool grass=species==MeadowGrass || species==Wildflower || species==WaterLily ||
                         species==GlowFlora || species==WetlandReed;
        const K k=grass?K::Grass:species==UnderstoryShrub?K::Shrub:species==ForestRock?K::LooseRock:K::Tree;
        const auto p=item.position;
        const double h=item.height,r=std::clamp(h*(k==K::Tree?.061:k==K::LooseRock?.66:grass?.33:.38),.052,3.8);
        items.push_back(breakage::box(p-V{r,r,.065},p+V{r,r,h},k));
    }
};
}
