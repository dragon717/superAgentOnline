#pragma once
#include "../Spatial/Space.h"
#include "Water.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <unordered_map>

namespace ain::breakage {
// IDs 1..N refer to the baked first-floor catalogue. The same ID travels with
// every render and collision triangle, even across page and material splits.
using Id=uint32_t;
enum class Kind:uint8_t { Stone,Wood,Metal,Glass,Fabric,Tree,Shrub,Grass,LooseRock,Bridge };
struct Piece {
    float lo[3]{},hi[3]{};
    Kind kind=Kind::Stone;
    uint8_t band=255;
    uint16_t pad=0;
    V low()const{return {lo[0],lo[1],lo[2]};}
    V high()const{return {hi[0],hi[1],hi[2]};}
    V centre()const{return (low()+high())*.5;}
    V half()const{return (high()-low())*.5;}
    V closest(V p)const{return {std::clamp(p.x,double(lo[0]),double(hi[0])),
                               std::clamp(p.y,double(lo[1]),double(hi[1])),
                               std::clamp(p.z,double(lo[2]),double(hi[2]))};}
    bool valid()const{return lo[0]<=hi[0] && lo[1]<=hi[1] && lo[2]<=hi[2] &&
        length(low())<1.e5 && length(high())<1.e5 && kind<=Kind::Bridge && (band==255 || band<32);}
};
struct IndexHeader {
    uint32_t magic=0x324b5242,count=0,plantBase=0,checksum=0;
};
static_assert(sizeof(Piece)==28 && sizeof(IndexHeader)==16);
constexpr Id trayId=0x70000001, stumpId=0x70000002, chestId=0x70000003, fruitId=0x70000004;
constexpr Id markerBase=0x71000000;
struct Hit {Id id=0;double distance=1.e6;V at{};};
struct Stress {
    float lost=0;
    bool creek=false;
    double at=0.;
    float azimuth=0.f;
    bool broken()const{return lost>=1.f;}
};
struct Fragment {
    V p{},v{},half{},spin{},rotation{};
    double age=0.;
    Kind kind=Kind::Stone;
    Id owner=0;
    bool wet=false,still=false,creek=false;
};
struct Trunk {
    V root{},tip{};
    double radius=.14,born=0.;
    Id id=0;
    bool creek=false,landed=false,cut=false;
};
// Each half keeps the actual local triangles after its streaming page leaves.
// Only pose and momentum change per frame, so history shares the immutable mesh.
struct Section {
    static constexpr size_t limit=256,faceLimit=4096,faceBudget=120000;
    std::shared_ptr<const std::vector<Tri>> faces;
    V p{},v{},spin{},angle{};
    double radius=0,born=0;
    Id owner=0;
    Kind kind=Kind::Stone;
    bool creek=false,resting=false;
};
struct WaveHit {V at{},dir{};double radius=0.,power=0.;};
using Damage=std::unordered_map<Id,Stress>;
struct State {
    std::shared_ptr<Damage> loss;
    std::vector<Fragment> pieces;
    std::vector<Section> sections;
    std::vector<WaveHit> blows;
    std::vector<Trunk> logs;
    double lastFracture=-20.,lastSplash=-20.;
    uint32_t spans=0;
    bool broken(Id id)const{
        if(!id || !loss)return false;
        const auto it=loss->find(id);
        return it!=loss->end() && it->second.broken();
    }
    bool damage(Id id,double amount,bool creek){
        if(!id || !std::isfinite(amount) || amount<=0. || broken(id))return false;
        if(!loss)loss=std::make_shared<Damage>();
        else if(loss.use_count()>1)loss=std::make_shared<Damage>(*loss);
        auto& h=(*loss)[id];h.lost=std::min(1.f,h.lost+float(amount));h.creek|=creek;
        return h.broken();
    }
    void restoreCreek(){
        if(loss){
            auto copy=std::make_shared<Damage>();
            for(auto& h:*loss)if(!h.second.creek)copy->insert(h);
            loss=std::move(copy);
        }
        spans=0;blows.clear();lastFracture=lastSplash=-20.;
        logs.erase(std::remove_if(logs.begin(),logs.end(),[](const Trunk& tree){return tree.creek;}),logs.end());
        pieces.erase(std::remove_if(pieces.begin(),pieces.end(),[](const Fragment& f){return f.creek;}),pieces.end());
        sections.erase(std::remove_if(sections.begin(),sections.end(),[](const Section& f){return f.creek;}),sections.end());
    }
};
struct Face {
    V a,b,c;
    int page=-1;
    float tone=0;
    double ray(V o,V d)const;
    V nearest(V p)const;
};
struct Catalog {
    Id plantBase=0;
    std::vector<Piece> entries;
    std::unordered_map<uint64_t,std::vector<Id>> cells;
    std::vector<Id> large;
    std::array<Id,32> bridge{};
    uint32_t signature=0;
    // Only live, destructible surfaces have an exact contact mesh.
    std::unordered_map<Id,std::vector<Face>> surfaces;
    // Bind the primary authored falling sheets once. Veils and spray are
    // visual layers only, and must never cause a duplicate impact.
    std::unordered_map<uint64_t,std::vector<Face>> sheets;
    V sheetLo{1.e6,1.e6,1.e6},sheetHi{-1.e6,-1.e6,-1.e6};
    void bindSheet(V a,V b,V c);
    water::Surface sheetAt(V p)const;
    double hitSheet(V start,V ray,double limit)const;
    void unmount(Id id,int page){
        auto i=surfaces.find(id);
        if(i==surfaces.end())return;
        auto& faces=i->second;
        faces.erase(std::remove_if(faces.begin(),faces.end(),[&](const auto& q){return q.page==page;}),faces.end());
        if(faces.empty())surfaces.erase(i);
    }
    static int cell(double v){return int(std::floor(v/12.));}
    static uint64_t key(int x,int y){return (uint64_t(uint32_t(x))<<32)|uint32_t(y);}
    const Piece* find(Id id)const{return id && id<=entries.size()?&entries[id-1]:nullptr;}
    void index(Id id){
        const auto& p=entries[id-1];
        if(p.kind==Kind::Bridge && p.band<32)bridge[p.band]=id;
        int lx=cell(p.lo[0]),ly=cell(p.lo[1]),hx=cell(p.hi[0]),hy=cell(p.hi[1]);
        if((hx-lx+1)*(hy-ly+1)>96){large.push_back(id);return;}
        for(int x=lx;x<=hx;++x)for(int y=ly;y<=hy;++y)cells[key(x,y)].push_back(id);
    }
    Id append(const Piece& p){
        entries.push_back(p);const Id id=Id(entries.size());index(id);return id;
    }
    template<class F>void visit(V low,V high,F f)const{
        const int lx=cell(low.x),ly=cell(low.y),hx=cell(high.x),hy=cell(high.y);
        for(int x=lx;x<=hx;x++)for(int y=ly;y<=hy;y++){
            const auto it=cells.find(key(x,y));if(it==cells.end())continue;
            for(auto id:it->second){
                const auto& p=entries[id-1];
                // A component spanning several cells participates once per hit.
                if(x==std::max(lx,cell(p.lo[0])) && y==std::max(ly,cell(p.lo[1])))f(id,p);
            }
        }
        for(auto id:large)f(id,entries[id-1]);
    }
    Hit trace(const State& state,V o,V dir,double range)const;
};
inline Piece box(V lo,V hi,Kind kind,int band=255){
    return {{float(lo.x),float(lo.y),float(lo.z)},{float(hi.x),float(hi.y),float(hi.z)},kind,uint8_t(band),0};
}
inline double resistance(Kind k){
    constexpr double table[]={1.05,.47,1.65,.22,.15,.76,.21,.055,.91,1.55};
    return table[int(k)];
}
} // namespace ain::breakage
