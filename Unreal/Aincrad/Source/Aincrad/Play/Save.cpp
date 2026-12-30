#include "Play.h"
#include "PlaneCut.h"
#include "Draw.h"
#include <cstring>
#include <type_traits>
namespace ain::play {
namespace {
uint32_t check(const std::vector<uint8_t>& data,size_t n){
    uint32_t value=2166136261U;
    for(size_t i=0;i<n;i++){value^=data[i];value*=16777619U;}
    return value;
}
// The v6 fruit counter was lowered without adding, reordering or changing
// any piece kind. Only 183 bounds in IDs 73919..74102 changed. Treat that
// exact re-bake as the same save layout in both directions. Regions still
// verifies the checksum of the real collision catalogue before indexing it.
uint32_t matterLayout(const breakage::Catalog& book){
    constexpr uint32_t original=1832751367u,lowDisplay=638820228u;
    if(book.signature==lowDisplay && book.entries.size()==798784 && book.plantBase==247664)return original;
    return book.signature;
}
struct File {
    std::vector<uint8_t>& data;
    bool loading=false,ok=true;
    size_t cursor=0;
    template<typename T>void value(T& v){
        if(!ok)return;
        if constexpr (std::is_same_v<T,V>){value(v.x);value(v.y);value(v.z);}
        else if constexpr (std::is_same_v<T,Basis>){value(v.x);value(v.y);value(v.z);if(!valid(v))ok=false;}
        else if constexpr (std::is_same_v<T,bool>){uint8_t t=v?1:0;value(t);if(t>1)ok=false;v=t==1;}
        else{
            static_assert(std::is_arithmetic_v<T>||std::is_enum_v<T>);
            uint8_t raw[sizeof(T)]{};
            if(loading){
                if(cursor+sizeof(T)>data.size()){ok=false;return;}
                std::memcpy(raw,data.data()+cursor,sizeof(T));cursor+=sizeof(T);
                std::memcpy(&v,raw,sizeof(T));
            }else{
                std::memcpy(raw,&v,sizeof(T));
                data.insert(data.end(),raw,raw+sizeof(T));
            }
            if constexpr (std::is_floating_point_v<T>)if(!std::isfinite(v) || std::abs(v)>1.e10)ok=false;
        }
    }
    template<typename... T>void tuple(T&... v){(value(v),...);}
    template<class T>void size(std::vector<T>& items,size_t max){
        uint32_t n=uint32_t(items.size());
        value(n);if(n>max){ok=false;return;}
        if(loading)items.resize(n);
    }
    void geometry(std::shared_ptr<const slice::Mesh>& mesh){
        uint32_t count=mesh?uint32_t(mesh->size()):0;
        value(count);
        if(!ok || count<4 || count>breakage::Section::faceLimit){ok=false;return;}
        // Attached trim can use the gameplay palette (e.g. DarkGold 43),
        // beyond the 31 structural finishes. Accept exactly what we render
        // and reject malformed geometry before committing either file.
        auto face=[&](Tri& t){
            tuple(t.a,t.b,t.c,t.tone);
            if(!ok || t.tone<0. || t.tone>=dye::Last+1 || length(cross(t.b-t.a,t.c-t.a))<=1.e-10)ok=false;
        };
        if(!loading){
            for(auto t:*mesh){face(t);if(!ok)return;}
            return;
        }
        slice::Mesh faces(count);
        for(auto& t:faces){face(t);if(!ok)return;}
        mesh=std::make_shared<const slice::Mesh>(std::move(faces));
    }
    void encode(Session& game){
        uint32_t id=0x41315332,version=6;
        tuple(id,version);
        if(id!=0x41315332 || (version<4 || version>6)){ok=false;return;}
        auto& k=game.kept;
        auto& c=k.chest;
        auto& a=k.fruit;
        auto& s=game.sim;
        auto& p=game.player;
        tuple(game.elapsed,p.foot,p.eyeZ,p.yaw,p.pitch,game.equipped,game.magic,game.technique,game.dominant);
        tuple(k.glass.mode,k.glass.hue,k.glass.strength);
        if(k.glass.mode>GlassMode::Tint || k.glass.hue<0. || k.glass.hue>1. || k.glass.strength<.08 || k.glass.strength>.83)ok=false;
        tuple(k.coins,k.ore,k.defeats,k.earned,k.seen,k.ate,k.task,k.noticed,k.settled,k.worldTime,
              k.witness,k.salvage,k.revision,c.available,c.claimed,c.p,c.angle,c.opened);
        if(version>=6)tuple(c.taken,c.closing);
        else c.taken=c.claimed?3:0;
        if(c.taken<0 || c.taken>3 || c.claimed!=(c.taken==3) ||
           (c.taken && !c.available) || (c.closing>=0 && (c.opened<0 || c.closing>k.worldTime)) || (c.opened>=0 && (!c.available || c.opened>k.worldTime)))ok=false;
        tuple(a.pose.p,a.pose.r,a.bites,a.v,a.settled);for(auto& center:a.cuts)value(center);
        if(version>=5)value(a.stowed);
        tuple(s.now,s.health,s.combatAge,s.spreads);
        auto& animal=s.boar;
        tuple(animal.phase,animal.p,animal.facing,animal.push,animal.hp,animal.timer,animal.frozen,
              animal.stun,animal.burn,animal.wet,animal.stride,animal.flash,animal.struck);
        tuple(animal.wounds,animal.reaction,animal.sideImpulse,animal.force);
        if(animal.wounds<0||animal.wounds>100000){ok=false;return;}
        for(auto& mark:animal.marks)tuple(mark.start,mark.along,mark.around,mark.diagonal,mark.extent);
        tuple(s.weather.active,s.weather.t,s.weather.eye,s.weather.bolt);
        if(version>=6){
            value(s.weather.cloudDirection);
            if(std::abs(length(s.weather.cloudDirection)-1.)>.01 || std::abs(s.weather.cloudDirection.z)>.001)ok=false;
        }else if(s.weather.active){
            // v4/v5 have no storm azimuth. Recover it once from the saved origin.
            V from=flat(s.weather.eye-game.feet());
            s.weather.cloudDirection=length(from)>.2?unit(from):heading(p.yaw);
        }
        size(s.blocks,160);
        int idIndex=0;
        for(auto& b:s.blocks){
            tuple(b.base,b.half,b.position,b.velocity,b.spin,b.angle,b.material,b.column,b.tier,b.from,b.to,
                  b.free,b.resting,b.scorched,b.integrity,b.wet,b.ice,b.burn,b.mass,b.cut,b.cutOffset);
            if(b.from>=idIndex || b.to>=idIndex || b.from< -1 || b.to< -1 || b.mass<=0 ||
                b.material>Material::Bronze||b.half.x<=0||b.half.y<=0||b.half.z<=0)ok=false;
            ++idIndex;
        }
        size(s.logs,26);
        for(auto& l:s.logs){
            tuple(l.n,l.p,l.v,l.spin,l.angle,l.omega,l.tilt,l.falling,l.settled);
            if(l.n<3||l.n>32){ok=false;return;}
            for(int j=0;j<l.n;j++)value(l.contour[j]);
        }
        size(s.bolts,128);
        for(auto& b:s.bolts){
            tuple(b.element,b.start,b.end,b.power,b.age,b.duration,b.delay,b.index);
            if(b.element>Element::Physical || b.duration<=0)ok=false;
        }
        for(auto& cell:s.ground){
            tuple(cell.type,cell.until);
            if(cell.type>Surface::Flame)ok=false;
        }
        if(s.blocks.size()<61 || a.bites<0 || a.bites>5 || game.dominant<0 || game.dominant>1 ||
           game.equipped>Tool::Palm || game.magic<0 || game.magic>9 || game.technique<0 || game.technique>8 ||
           animal.phase>Phase::Lost || k.task>Errand::Done || k.ore<0 || k.coins<0 || (c.claimed&&!k.earned) ||
           c.available!=k.earned || s.weather.bolt<0 || s.weather.bolt>7 || length(p.foot)>5300.)ok=false;
    }
};
}
bool Session::save(std::vector<uint8_t>& bytes,const Player* checkpoint)const{
    bytes.clear();bytes.reserve(50000);
    // Serialize only explicit state fields. Gameplay history and transient input
    // are deliberately excluded. Apple position and local cuts survive re-entry.
    Session snapshot;
    // The GM viewing trip is temporary. Save the real inventory and
    // simulation with its original departure transform, without mutating play.
    snapshot.kept=kept;snapshot.sim=sim;snapshot.player=checkpoint?*checkpoint:player;
    snapshot.elapsed=elapsed;snapshot.magic=magic;snapshot.technique=technique;
    snapshot.equipped=equipped;snapshot.dominant=dominant;
    if(snapshot.kept.fruit.hand>=0){
        snapshot.kept.fruit.settled=false;snapshot.kept.fruit.v={};
    }
    File f{bytes};f.encode(snapshot);
    if(!f.ok){bytes.clear();return false;}
    auto hash=check(bytes,bytes.size());
    f.value(hash);return true;
}
bool Session::load(const std::vector<uint8_t>& bytes){
    if(bytes.size()<12 || bytes.size()>262144)return false;
    uint32_t expected=0;
    std::memcpy(&expected,bytes.data()+bytes.size()-4,4);
    if(expected!=check(bytes,bytes.size()-4))return false;
    auto copy=bytes;
    File f{copy,true};
    Session next;f.encode(next);
    if(!f.ok || f.cursor!=bytes.size()-4)return false;
    next.mode=Entry::Paused;next.page=Page::Hold;
    next.grants=next.kept.chest.claimed?1:0;
    next.rest();next.catalogue=catalogue;
    *this=std::move(next);
    return true;
}
} // namespace ain::play

// Optional, per-slot world state. Main journey v4/v5/v6 files keep their exact
// byte layout. Never attach a stale sidecar to a new save or rebaked layout.
namespace ain::play {
bool Session::saveMatter(const std::vector<uint8_t>& base,std::vector<uint8_t>& out)const{
    out.clear();
    if(!catalogue || base.size()<12 || !catalogue->signature)return false;
    File f{out};
    uint32_t formatTag=0x32444c57,schema=1,signature=matterLayout(*catalogue),slot=check(base,base.size());
    const auto& state=sim.breakage;
    std::vector<uint32_t> recut;
    for(uint32_t i=0;i<sim.blocks.size();i++)if(sim.blocks[i].solid)recut.push_back(i);
    if(!state.sections.empty() || !recut.empty())schema=2;
    std::vector<uint32_t> followers;
    for(uint32_t i=0;i<sim.blocks.size();++i)if(sim.blocks[i].carrier>=0)followers.push_back(i);
    if(!followers.empty() || std::any_of(sim.residents.begin(),sim.residents.end(),[](const auto& r){
        return r.health<100. || r.displaced;
    }))schema=3;
    std::vector<uint32_t> ids;
    if(state.loss)for(const auto& h:*state.loss)ids.push_back(h.first);
    std::sort(ids.begin(),ids.end());
    uint32_t count=uint32_t(ids.size());
    f.tuple(formatTag,schema,signature,slot,count);
    for(auto id:ids){
        auto h=state.loss->at(id);
        f.tuple(id,h.lost,h.creek,h.azimuth);
    }
    auto trees=state.logs;
    f.size(trees,100000);
    for(auto& log:trees)f.tuple(log.id,log.root,log.tip,log.radius,log.creek,log.cut);
    if(schema>=2){
        auto sections=state.sections;
        f.size(sections,breakage::Section::limit);
        for(auto& part:sections){
            f.tuple(part.owner,part.kind,part.p,part.v,part.spin,part.angle,part.creek,part.resting);
            f.geometry(part.faces);
        }
        f.size(recut,160);
        for(auto i:recut){
            auto mesh=sim.blocks[i].solid;
            f.value(i);f.geometry(mesh);
        }
    }
    if(schema>=3){
        for(auto body:sim.residents)
            f.tuple(body.foot,body.velocity,body.source,body.health,body.lastHit,body.landed,body.displaced,body.airborne);
        f.size(followers,160);
        for(auto i:followers){
            int carrier=sim.blocks[i].carrier;
            auto arm=sim.blocks[i].offset;
            auto rotation=sim.blocks[i].bindAngle;
            f.tuple(i,carrier,arm,rotation);
        }
    }
    if(!f.ok || out.size()>32u*1024*1024-4){out.clear();return false;}
    uint32_t checksum=check(out,out.size());f.value(checksum);
    return true;
}
bool Session::loadMatter(const std::vector<uint8_t>& base,const std::vector<uint8_t>& data){
    if(!catalogue || base.size()<12 || data.size()<28 || data.size()>32u*1024*1024)return false;
    uint32_t tail=0;
    std::memcpy(&tail,data.data()+data.size()-4,4);
    if(check(data,data.size()-4)!=tail)return false;
    auto copy=data;File f{copy,true};
    uint32_t formatTag=0,schema=0,signature=0,slot=0,count=0;
    f.tuple(formatTag,schema,signature,slot,count);
    if(!f.ok || formatTag!=0x32444c57 || schema<1 || schema>3 || signature!=matterLayout(*catalogue) ||
       slot!=check(base,base.size()) || count>catalogue->entries.size()+32)return false;
    breakage::State restored;restored.loss=std::make_shared<breakage::Damage>();
    for(uint32_t i=0;i<count;++i){
        uint32_t key=0;breakage::Stress h;
        f.tuple(key,h.lost,h.creek,h.azimuth);
        const auto* item=catalogue->find(key);
        const bool trial=key>=breakage::trayId && key<=breakage::fruitId;
        const bool marker=key>=breakage::markerBase && key<breakage::markerBase+8;
        if(!f.ok || (!item && !trial && !marker) || h.lost<=0 || h.lost>1. || std::abs(h.azimuth)>pi+.01)return false;
        h.at=sim.now-10.;
        if(!restored.loss->emplace(key,h).second)return false;
        if(item && h.broken() && item->band<32)restored.spans|=uint32_t(1)<<item->band;
    }
    f.size(restored.logs,100000);
    for(auto& log:restored.logs){
        f.tuple(log.id,log.root,log.tip,log.radius,log.creek,log.cut);
        auto* item=catalogue->find(log.id);
        if(!f.ok || !item || item->kind!=breakage::Kind::Tree || !restored.broken(log.id) ||
           !(log.radius>.02 && log.radius<2.) || length(log.root)>1.e5 || length(log.tip-log.root)>500.)return false;
        log.born=sim.now-10.;log.landed=true;
    }
    std::vector<std::shared_ptr<const slice::Mesh>> solids(sim.blocks.size());
    if(schema>=2){
        f.size(restored.sections,breakage::Section::limit);
        size_t total=0;
        for(auto& part:restored.sections){
            f.tuple(part.owner,part.kind,part.p,part.v,part.spin,part.angle,part.creek,part.resting);
            if(!f.ok || !restored.broken(part.owner) || part.kind>breakage::Kind::Bridge ||
               length(part.p)>1.e5 ||
               length(part.v)>100. || length(part.spin)>100.)return false;
            f.geometry(part.faces);
            if(!f.ok || (total+=part.faces->size())>breakage::Section::faceBudget)return false;
            part.radius=slice::radius(*part.faces);
            if(!(part.radius>.001 && part.radius<1.e5))return false;
            part.born=sim.now-10.;
        }
        std::vector<uint32_t> recut;
        f.size(recut,160);
        for(auto& i:recut){
            f.value(i);
            if(!f.ok || i>=solids.size() || solids[i] || length(sim.blocks[i].cut)<.9)return false;
            f.geometry(solids[i]);
            if(!f.ok || slice::radius(*solids[i])>length(sim.blocks[i].half)+.001)return false;
        }
    }
    decltype(sim.residents) bodies{};
    std::vector<int> carriers(sim.blocks.size(),-1);
    std::vector<V> offsets(sim.blocks.size()),rotations(sim.blocks.size());
    if(schema>=3){
        for(auto& body:bodies){
            f.tuple(body.foot,body.velocity,body.source,body.health,body.lastHit,body.landed,body.displaced,body.airborne);
            if(!f.ok || !(body.health>=0. && body.health<=100.) || length(body.foot)>1.e5 ||
               length(body.source)>1.e5 || length(body.velocity)>100. || (body.airborne && !body.displaced) ||
               (body.dead() && (body.airborne || !body.displaced || body.lastHit>sim.now+.001)))return false;
        }
        std::vector<uint32_t> followers;f.size(followers,160);
        for(auto& i:followers){
            f.value(i);if(!f.ok || i>=carriers.size() || carriers[i]>=0)return false;
            f.tuple(carriers[i],offsets[i],rotations[i]);
            if(!f.ok || carriers[i]<=int(i) || carriers[i]>=int(carriers.size()) || length(offsets[i])>12.)return false;
        }
    }
    if(!f.ok || f.cursor!=data.size()-4)return false;
    sim.residents=bodies;
    for(size_t i=0;i<solids.size();++i){
        sim.blocks[i].solid=std::move(solids[i]);
        sim.blocks[i].carrier=carriers[i];sim.blocks[i].offset=offsets[i];sim.blocks[i].bindAngle=rotations[i];
    }
    sim.breakage=std::move(restored);
    return true;
}
}
