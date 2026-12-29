#pragma once
#include "Play.h"
#include <functional>
#include <utility>

namespace ain::play {
struct RegionTri { Tri tri; int shade; uint32_t piece=0; };
namespace region_file {
// Little-endian macOS -> iOS/visionOS. No pointers, bools or ABI-sized lengths.
enum Kind : uint32_t { Solid, Slab, Ground, Skyline, Structure, Detail, Leaves, Grass };
struct Header {
    uint32_t magic=0x524e4941, version=2, count=0, checksum=0;
    uint64_t bytes=0;
    V anchor=origin;
};
struct Bounds {
    V lo{1e20,1e20,1e20},hi{-1e20,-1e20,-1e20};
    void extend(V p){
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
    V delta(V p)const{
        return {std::clamp(p.x,lo.x,hi.x)-p.x,std::clamp(p.y,lo.y,hi.y)-p.y,
                std::clamp(p.z,lo.z,hi.z)-p.z};
    }
    bool valid()const{
        return length(lo)<1e6 && length(hi)<1e6 && lo.x<=hi.x && lo.y<=hi.y && lo.z<=hi.z;
    }
};
struct RegionPage {
    Bounds box;
    uint64_t offset=0;
    uint32_t count=0, checksum=0;
    Kind kind=Solid;
    uint32_t reserved=0;
};
struct Facet { V a,b,c; uint32_t piece=0,pad=0; }; // retain double precision at tread and slab edges
struct Point { float x,y,z; V vec()const{return {x,y,z};} };
struct Paint { Point a,b,c; float tone; int32_t shade; uint32_t piece=0; };
static_assert(sizeof(Header)==48 && sizeof(RegionPage)==72 && sizeof(Facet)==80 && sizeof(Paint)==48);
inline uint32_t digest(const void* src,size_t bytes){
    auto p=static_cast<const unsigned char*>(src);
    uint32_t h=2166136261u;
    for(size_t i=0;i<bytes;i++)h=(h^p[i])*16777619u;
    return h;
}
constexpr uint32_t capacity=1500;
}
class Regions {
    using Reader=std::function<bool(uint64_t,void*,size_t)>;
    Reader readAt;
    std::vector<region_file::RegionPage> pages;
    std::vector<unsigned char> live;
    std::vector<region_file::Paint> paint;
    std::vector<RegionTri> output;
    std::vector<region_file::Facet> solids;
    std::vector<std::pair<double,int>> wanted;
    V centre{},last{},velocity{};
    bool indexed=false,started=false,locked=false;
    size_t visual=0;
    bool complete=false;
    std::shared_ptr<breakage::Catalog> catalogue=std::make_shared<breakage::Catalog>();
    std::shared_ptr<const breakage::Damage> destroyed;
    std::vector<std::vector<uint32_t>> members;
    std::vector<int> dirty;
    void unmount(int id){
        for(auto key:members[id])catalogue->unmount(key,id);
        members[id].clear();
    }
    bool gone(uint32_t id)const{
        if(!id || !destroyed)return false;
        const auto it=destroyed->find(id);
        return it!=destroyed->end() && it->second.broken();
    }
    template<class T> bool load(const region_file::RegionPage& page,std::vector<T>& buffer){
        buffer.resize(page.count);
        size_t bytes=page.count*sizeof(T);
        return readAt(page.offset,buffer.data(),bytes) && region_file::digest(buffer.data(),bytes)==page.checksum;
    }
    template<class Add>
    bool loadVisualPage(int id,Add&& add){
        using namespace region_file;
        const RegionPage& p=pages[id];
        if(!load(p,paint))return false;
        output.clear();
        unmount(id);auto& keys=members[id];
        for(auto& f:paint){
            if(f.piece>catalogue->entries.size())return false;
            if(f.piece && (keys.empty() || keys.back()!=f.piece))keys.push_back(f.piece);
            if(f.piece){
                const float tone=float(f.shade)+std::clamp(f.tone-std::floor(f.tone),.063f,.91f);
                catalogue->surfaces[f.piece].push_back({f.a.vec(),f.b.vec(),f.c.vec(),id,tone});
            }
            if(gone(f.piece))continue;
            output.push_back({{f.a.vec(),f.b.vec(),f.c.vec(),f.tone},f.shade,f.piece});
        }
        std::sort(keys.begin(),keys.end());
        keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
        add(id,p.kind!=Ground && p.kind!=Slab && p.kind!=Grass,output);
        live[id]=1;
        return true;
    }
public:
    std::shared_ptr<breakage::Catalog> objects()const{return catalogue;}
    bool sync(const breakage::State& state){
        if(state.loss==destroyed)return false;
        // A rewind can exchange two different damage sets of the same size.
        std::vector<uint32_t> changed;
        if(state.loss)for(const auto& h:*state.loss)
            if(h.second.broken() && !gone(h.first) && h.first<catalogue->plantBase)changed.push_back(h.first);
        if(destroyed)for(const auto& h:*destroyed)
            if(h.second.broken() && !state.broken(h.first) && h.first<catalogue->plantBase)changed.push_back(h.first);
        destroyed=state.loss;
        if(changed.empty())return false;
        indexed=false;
        for(auto id:changed){
            const auto it=catalogue->surfaces.find(id);
            if(it==catalogue->surfaces.end())continue;
            int prev=-1;
            for(const auto& face:it->second){
                if(face.page!=prev)dirty.push_back(face.page);
                prev=face.page;
            }
        }
        std::sort(dirty.begin(),dirty.end());
        dirty.erase(std::unique(dirty.begin(),dirty.end()),dirty.end());
        return true;
    }
    bool viewReady()const{return complete && dirty.empty();}
    // Film takes preload and lock the final set of pages. Coordinates are
    // world metres, matching RegionPage::box and the eye passed to tick().
    template<class Add>
    bool preloadSphere(V anchor,double detailRadiusM,double groundRadiusM,Add&& add,int& added){
        using namespace region_file;
        if(!readAt || !(length(anchor)<1e6))return false;
        added=0;
        for(size_t i=visual;i<pages.size();i++){
            if(live[i])continue;
            const RegionPage& p=pages[i];
            const double dist=length(p.box.delta(anchor));
            bool want=(p.kind==Slab || p.kind==Skyline);
            if(p.kind==Ground) want=want || dist<=groundRadiusM;
            else if(p.kind==Structure || p.kind==Detail || p.kind==Leaves || p.kind==Grass)
                want=want || dist<=detailRadiusM;
            if(!want)continue;
            if(!loadVisualPage(int(i),add))return false;
            ++added;
        }
        locked=true;
        return true;
    }
    // Use a fresh instance per scene. Reader must remain valid for its entire lifetime.
    bool open(uint64_t bytes,Reader reader){
        using namespace region_file;
        Header h;
        if(readAt || !reader || bytes<sizeof(h) || !reader(0,&h,sizeof(h)) ||
           h.magic!=Header{}.magic || h.version!=Header{}.version || h.bytes!=bytes ||
           !(length(h.anchor-origin)<1e-9) || !h.count || h.count>250000)return false;
        uint64_t cursor=sizeof(h)+sizeof(RegionPage)*h.count;
        if(cursor>bytes)return false;
        pages.resize(h.count);
        if(!reader(sizeof(h),pages.data(),h.count*sizeof(RegionPage)) ||
           digest(pages.data(),h.count*sizeof(RegionPage))!=h.checksum)return false;
        visual=0;
        for(const auto& p:pages){
            if(p.offset!=cursor || !p.count || p.count>capacity || p.kind>Grass || !p.box.valid())return false;
            if(p.kind==Solid && &p!=pages.data()+visual++)return false;
            cursor+=p.count*(p.kind==Solid?sizeof(Facet):sizeof(Paint));
            if(cursor>bytes)return false;
        }
        if(!visual || visual==pages.size() || cursor+sizeof(breakage::IndexHeader)>bytes)return false;
        breakage::IndexHeader table;
        if(!reader(cursor,&table,sizeof(table)) || table.magic!=breakage::IndexHeader{}.magic ||
           table.count>4000000 || table.plantBase<1 || table.plantBase>table.count+1)return false;
        cursor+=sizeof(table);
        const size_t n=size_t(table.count)*sizeof(breakage::Piece);
        if(cursor+n!=bytes)return false;
        catalogue->entries.resize(table.count);catalogue->plantBase=table.plantBase;
        catalogue->signature=table.checksum;
        if(!reader(cursor,catalogue->entries.data(),n) ||
            digest(catalogue->entries.data(),n)!=table.checksum)return false;
        for(uint32_t i=0;i<table.count;i++){
            if(!catalogue->entries[i].valid())return false;
            catalogue->index(i+1);
        }
        members.resize(h.count);live.resize(h.count);
        readAt=std::move(reader);
        return true;
    }
    // Absolute metres. The 10 m sphere includes a standing cylinder and hand reach
    // throughout the inner 2.5 m. Keep the previous valid world on a read error.
    bool collision(World& world,V foot){
        using namespace region_file;
        if(!readAt || !(length(foot)<1e6))return false;
        if(indexed && length(foot-centre)<2.5)return true;
        if(!sampleCollision(world,foot))return false;
        centre=foot;indexed=true;
        return true;
    }
    // A prospective landing must not invalidate the player's live collision tree.
    bool sampleCollision(World& world,V foot){
        using namespace region_file;
        if(!readAt || !(length(foot)<1e6))return false;
        World next;
        next.buoyantFoot=[](V p){
            // Exclude dry land, the trial pond and upper-floor spaces.
            if(p.z>38. || p.y<-2975. || p.y>-1830.)return -1.e30;
            const auto level=ain::water::level(p-origin);
            return level.wet() && level.depth>ain::water::wadeLimit?
                level.z+origin.z-ain::water::wadeLimit:-1.e30;
        };
        for(int i=0;i<100;i++)next.floors[i]={i+1,floorRadius(i),levelRise*i,100.};
        next.begin("Streaming.Collision",1);
        auto& tris=next.parts.front().tris;
        for(size_t i=0;i<visual;i++){
            const RegionPage& p=pages[i];
            if(length(p.box.delta(foot))>10.)continue;
            if(!load(p,solids))return false;
            for(const auto& f:solids){
                if(f.piece>catalogue->entries.size())return false;
                if(gone(f.piece))continue;
                Bounds b;b.extend(f.a);b.extend(f.b);b.extend(f.c);
                if(length(b.delta(foot))<=10.)tris.push_back({f.a,f.b,f.c,0.});
            }
        }
        indexSpace(next);
        world=std::move(next);
        return true;
    }
    template<class Add,class Drop>
    bool tick(V eye,V forward,double dt,Add&& add,Drop&& drop,int budget=6000,bool cinematic=false){
        using namespace region_file;
        complete=false;
        if(!readAt || !(length(eye)<1e6) || !(length(forward)<1e6))return false;
        // R4 稳态锁：一旦锁定为 SETTLED，严禁在镜头内执行任何新增、卸载或随机增删页操作，
        // 保证已渲染完成的世界画面 100% 稳定零闪烁、零 Pop-in。
        if(locked)return true;
        // Repair only affected live pages. The collision cache was invalidated
        // at the same revision, without requiring movement by the player.
        while(!dirty.empty()){
            const int id=dirty.back();
            if(live[id]){
                if(int(pages[id].count)>budget)return true;
                drop(id);live[id]=0;
                if(!loadVisualPage(id,add))return false;
                budget-=int(pages[id].count);
            }
            dirty.pop_back();
        }
        V motion=eye-last;
        if(started && dt>0 && dt<.5 && length(motion)<4.){
            velocity=velocity+(clampLength(motion/dt,8.)-velocity)*(1.-std::exp(-dt*6.));
        }else velocity={};
        last=eye;started=true;
        V look=unit(forward+velocity*.55);
        wanted.clear();
        // Radii in metres. Large architecture is the skyline itself. It is never
        // drawn twice or swapped for a coplanar proxy at a distance threshold.
        constexpr double radius[]={0.,0.,480.,1400.,96.,38.,9.,5.};
        constexpr double longRange[]={0.,0.,1900.,1900.,370.,166.,56.,26.};
        int drops=0;
        for(size_t i=visual;i<pages.size();i++){
            const RegionPage& p=pages[i];
            V d=p.box.delta(eye);
            double distance=length(d),r=cinematic?longRange[p.kind]:radius[p.kind];
            double ahead=std::max(0.,dot(unit(d),look));
            if(live[i]){
                if(p.kind!=Slab && distance>r*1.55+1. && (cinematic||drops<8)){
                    drop(int(i));live[i]=0;unmount(int(i));++drops;
                }
                continue;
            }
            if(p.kind!=Slab && distance>r*(1.+.45*ahead))continue;
            double score=distance/(1.+.85*ahead);
            if(p.kind==Slab)score=-100.;
            else if(p.kind==Ground && distance<4.)score=-80.+distance;
            else if(p.kind==Grass || p.kind==Leaves)score+=5.;
            else if(p.kind==Skyline)score=std::min(score,23.+score*.015);
            wanted.emplace_back(score,int(i));
        }
        std::sort(wanted.begin(),wanted.end());
        int adds=0;
        for(auto item:wanted){
            int id=item.second;
            const RegionPage& p=pages[id];
            if(int(p.count)>budget || (!cinematic && adds>=16))break;
            if(!loadVisualPage(id,add))return false;
            budget-=int(p.count);++adds;
        }
        complete=size_t(adds)==wanted.size();
        return true;
    }
};
}
