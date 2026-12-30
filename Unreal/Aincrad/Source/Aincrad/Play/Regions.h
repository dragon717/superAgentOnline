#pragma once
#include "Play.h"
#include <functional>
#include <cstddef>
#if defined(__ARM_FEATURE_CRC32)
#include <arm_acle.h>
#endif
#include <cstring>
#include <type_traits>
#include <utility>

namespace ain::play {
struct RegionTri { Tri tri; int shade; uint32_t piece=0; };
namespace region_file {
// Little-endian macOS -> iOS/visionOS. No pointers, bools or ABI-sized lengths.
enum Kind : uint32_t { Solid, Slab, Ground, Skyline, Structure, Detail, Leaves, Grass };
struct Header {
    uint32_t magic=0x524e4941, version=3, count=0, checksum=0;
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
    uint32_t packedBytes=0;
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
// IEEE CRC-32 for indexed pages. This is a corruption check on the local
// file. The v2 hash stays in use for the legacy payload and save catalogue.
inline uint32_t tableChecksum(const void* bytes,size_t length,uint32_t previous=0){
    const auto* src=static_cast<const uint8_t*>(bytes);
    uint32_t sum=~previous;
#if defined(__ARM_FEATURE_CRC32) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    while(length>=8){
        uint64_t word;
        std::memcpy(&word,src,sizeof(word));
        sum=__crc32d(sum,word);src+=8;length-=8;
    }
    for(size_t i=0;i<length;i++)sum=__crc32b(sum,src[i]);
#else
    static constexpr auto lut=[]{
        std::array<uint32_t,256> table{};
        for(uint32_t i=0;i<256;i++){
            uint32_t n=i;
            for(int j=0;j<8;j++)n=n&1?(n>>1)^0xedb88320u:n>>1;
            table[i]=n;
        }
        return table;
    }();
    for(size_t i=0;i<length;i++)sum=(sum>>8)^lut[(sum^src[i])&255u];
#endif
    return ~sum;
}
// v3 preserves the exact bytes of all three points and the tail of each
// record (paint, shade, damage ID or collision ID/padding). Identical byte
// strings share a slot within one page. The zero-size tag retains v2 layout.
struct TableSize {
    uint16_t points,attributes,scalars=0;
    bool small()const{return points<=256 && attributes<=256;}
};
template<class Id>struct Slots {Id a,b,c,properties;};
using FaceSlots=Slots<uint16_t>;
static_assert(sizeof(TableSize)==6 && sizeof(FaceSlots)==8 && sizeof(Slots<uint8_t>)==4 && 9*capacity<=UINT16_MAX);

template<class T,class Id>bool expandFaces(const TableSize& n,const uint8_t* point,
        const uint8_t* prop,const uint8_t* slots,T* out,size_t count){
    constexpr size_t xyz=sizeof(T::a),tail=sizeof(T)-3*xyz;
    for(size_t i=0;i<count;i++){
        Slots<Id> ix;
        std::memcpy(&ix,slots+i*sizeof(ix),sizeof(ix));
        if(ix.a>=n.points || ix.b>=n.points || ix.c>=n.points || ix.properties>=n.attributes)return false;
        std::memcpy(&out[i].a,point+ix.a*xyz,xyz);
        std::memcpy(&out[i].b,point+ix.b*xyz,xyz);
        std::memcpy(&out[i].c,point+ix.c*xyz,xyz);
        std::memcpy(reinterpret_cast<uint8_t*>(out+i)+3*xyz,prop+ix.properties*tail,tail);
    }
    return true;
}
// The optional scalar dictionary uses only exact IEEE bit patterns. Its
// indices are always 16-bit. Face slots need only one byte on small pages.
template<class T>bool expand(const uint8_t* data,size_t bytes,T* out,size_t count,
                             uint8_t* work=nullptr,size_t workspace=0){
    constexpr size_t xyz=sizeof(T::a),tail=sizeof(T)-3*xyz,unitBytes=xyz/3;
    static_assert(std::is_trivially_copyable_v<T> && offsetof(T,b)==xyz && offsetof(T,c)==2*xyz);
    if(bytes<sizeof(TableSize) || !count || count>capacity)return false;
    TableSize n;
    std::memcpy(&n,data,sizeof(n));
    if(!n.points||!n.attributes||n.points>3*count||n.attributes>count||n.scalars>3*n.points)return false;
    const size_t pointBytes=n.scalars?n.scalars*unitBytes+6*n.points:n.points*xyz;
    const size_t indexBytes=n.small()?sizeof(Slots<uint8_t>):sizeof(FaceSlots);
    if(bytes!=sizeof(n)+pointBytes+n.attributes*tail+count*indexBytes)return false;
    const auto* point=data+sizeof(n);
    const auto* prop=point+pointBytes;
    const auto* slots=prop+n.attributes*tail;
    if(n.scalars){
        if(!work || workspace<xyz*n.points)return false;
        const auto* ids=point+n.scalars*unitBytes;
        for(size_t j=0;j<size_t(n.points)*3;j++){
            uint16_t index;
            std::memcpy(&index,ids+2*j,2);
            if(index>=n.scalars)return false;
            std::memcpy(work+j*unitBytes,point+index*unitBytes,unitBytes);
        }
        point=work;
    }
    return n.small()?expandFaces<T,uint8_t>(n,point,prop,slots,out,count):expandFaces<T,uint16_t>(n,point,prop,slots,out,count);
}
template<class Read,class T>
bool readPage(const Read& reader,const RegionPage& page,std::vector<T>& faces,std::vector<uint8_t>& scratch){
    if(!page.count || page.count>capacity)return false;
    const size_t size=page.count*sizeof(T);
    faces.resize(page.count);
    if(!page.packedBytes)
        return reader(page.offset,faces.data(),size) && digest(faces.data(),size)==page.checksum;
    if(page.packedBytes>=size)return false;
    const size_t storage=page.packedBytes+3*page.count*sizeof(T::a);
    if(scratch.size()<storage)scratch.resize(storage);
    return reader(page.offset,scratch.data(),page.packedBytes) &&
        tableChecksum(scratch.data(),page.packedBytes)==page.checksum &&
        expand(scratch.data(),page.packedBytes,faces.data(),faces.size(),
               scratch.data()+page.packedBytes,scratch.size()-page.packedBytes);
}
}
class Regions {
    using Reader=std::function<bool(uint64_t,void*,size_t)>;
    Reader readAt;
    std::vector<region_file::RegionPage> pages;
    std::vector<unsigned char> live;
    std::vector<region_file::Paint> paint;
    std::vector<uint8_t> staging;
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
        return region_file::readPage(readAt,page,buffer,staging);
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
           h.magic!=Header{}.magic || (h.version!=2&&h.version!=Header{}.version) || h.bytes!=bytes ||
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
            const size_t raw=p.count*(p.kind==Solid?sizeof(Facet):sizeof(Paint));
            if(p.packedBytes && (h.version==2 || p.packedBytes>=raw ||
               p.packedBytes<sizeof(TableSize)+p.count*sizeof(Slots<uint8_t>)))return false;
            cursor+=p.packedBytes?p.packedBytes:raw;
            if(cursor>bytes)return false;
        }
        // The original catalogue hash identifies v6 damage state. Keep
        // that identity in the index and also cover the complete header
        // (including plantBase and the ID) with the v3 integrity check.
        uint32_t catalogueCRC=0;
        if(h.version>=3){
            if(cursor+sizeof(catalogueCRC)>bytes ||
               !reader(cursor,&catalogueCRC,sizeof(catalogueCRC)))return false;
            cursor+=sizeof(catalogueCRC);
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
        if(!reader(cursor,catalogue->entries.data(),n))return false;
        if(h.version==2){
            if(digest(catalogue->entries.data(),n)!=table.checksum)return false;
        }else if(tableChecksum(catalogue->entries.data(),n,tableChecksum(&table,sizeof(table)))!=catalogueCRC)
            return false;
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
