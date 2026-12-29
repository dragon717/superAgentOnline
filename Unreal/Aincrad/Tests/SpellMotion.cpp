#include "Play/LegacySpell.h"
#include "Play/PlaneCut.h"
#include "Play/Regions.h"
#include "Play/ResidentMarks.h"
#include "Play/LiveMap.h"
#include <cassert>
#include <iostream>
#include <fstream>

using namespace ain;
using namespace ain::play;
namespace {
Session field(){
    Session s;s.mode=Entry::Field;s.page=Page::Hidden;s.equipped=Tool::Spell;
    return s;
}
int cues(const Session& s,Sound sound,Element element){
    return int(std::count_if(s.events.begin(),s.events.end(),[&](const auto& e){
        return e.cue==sound && e.element==element;
    }));
}
void tick(Session& s,const World& w,int count,int hz){
    for(int n=0;n<count;n++)s.advance(w,{},1./hz);
}
void well(const World& w,int hz){
    auto s=field();
    Command c;c.choose=5;c.look=true;c.yaw=.17;c.pitch=-.012;c.press=true;
    const auto initial=s.sim.blocks;
    s.advance(w,c,1./hz);
    assert(s.attack.casting && s.attack.index==5);
    const V centre=s.attack.well().center;
    c.choose=-1;c.press=false;c.yaw=-.33;
    for(int i=1;i<2*hz;i++)s.advance(w,c,1./hz);
    assert(length(s.attack.well().center-centre)<1.e-7);
    assert(s.sim.heldWell.held>1.99 && length(s.sim.heldWell.center-centre)<1.e-7);
    int moving=0;
    for(size_t i=0;i<initial.size();i++){
        const auto& b=s.sim.blocks[i];
        if(b.free && length(b.position-centre)<length(initial[i].position-centre))++moving;
    }
    assert(moving>4);
    // During the hold, intact matter must fracture before the outward cue.
    assert(s.sim.blocks.size()>initial.size());
    assert(std::any_of(s.sim.blocks.begin(),s.sim.blocks.end(),[](const Block& b){
        return length(b.cut)>.99 && b.integrity<=0.;
    }));
    assert(!cues(s,Sound::Rumble,Element::Vortex));
    const auto& courier=s.sim.residents[7];
    assert(courier.airborne && courier.health<100. && courier.foot.z>.5);
    assert(length(people::town::mark(s,7)-courier.foot)<.00001);
    assert(length(courier.foot+Z*.87-centre)<length(people::town::home(s,7)+Z*.87-centre));
    for(int i=1;i<7;++i)assert(s.sim.residents[i].health==100. && !s.sim.residents[i].displaced);
    const double hp=courier.health;
    c.release=true;s.advance(w,c,1./hz);
    assert(!s.attack.casting && s.sim.wells.size()==1);
    const double base=s.sim.wells.front().fullRadius();
    assert(base/length(centre-s.head())>.17 && base/length(centre-s.head())<.26);
    while(s.sim.wells.front().age+.5/hz<.25)s.advance(w,{},1./hz);
    assert(s.sim.wells.front().radius()<base*.36 && s.sim.wells.front().radius()>base*.19);
    while(s.sim.wells.front().age<Singularity::collapse){
        assert(!cues(s,Sound::Rumble,Element::Vortex));
        s.advance(w,{},1./hz);
    }
    assert(s.sim.wells.front().age<Singularity::collapse+1./hz+1.e-7);
    assert(cues(s,Sound::Rumble,Element::Vortex)==1 && s.sim.wells.front().radius()==0.);
    assert(courier.health<hp && courier.health>=1.);
    assert(!s.sim.heldWell.held);
    int outward=0;
    for(const auto& b:s.sim.blocks)if(b.free && dot(b.position-centre,b.velocity)>0)++outward;
    assert(outward>4);
    tick(s,w,3*hz,hz);
    assert(s.sim.wells.empty() && cues(s,Sound::Rumble,Element::Vortex)==1);
    assert(!courier.airborne && courier.health<hp);
    assert(cues(s,Sound::Stone,Element::Physical)<32);
    std::cout<<hz<<" Hz: pulled "<<moving<<", ejected "<<outward<<", one burst\n";
}
void interrupt(const World& w){
    auto s=field();
    Command c;c.choose=5;c.press=true;
    s.advance(w,c,.03);
    c={};c.cancel=true;s.advance(w,c,.02);
    assert(!s.attack.casting && s.sim.wells.empty());
    c={};c.press=true;s.advance(w,c,.02);
    c={};c.release=true;s.advance(w,c,.02);
    assert(s.sim.wells.front().held<.1);
    tick(s,w,18,90);
    c={};c.press=true;s.advance(w,c,.02);
    c={};c.release=true;s.advance(w,c,.02);
    assert(s.sim.wells.size()==2);
    const auto age=s.sim.wells.front().age;
    s.stopped=true;tick(s,w,90,90);
    assert(s.sim.wells.front().age==age && !cues(s,Sound::Rumble,Element::Vortex));
    s.stopped=false;tick(s,w,52,90);
    assert(cues(s,Sound::Rumble,Element::Vortex)==2);
    c={};c.choose=7;c.press=true;s.advance(w,c,.02);
    tick(s,w,76,90);
    assert(s.sim.now<.55 && !s.sim.wells.empty());
    c={};c.release=true;s.advance(w,c,.02);tick(s,w,90,90);
    assert(cues(s,Sound::Rumble,Element::Vortex)==2);
    c={};c.choose=5;c.press=true;s.advance(w,c,.03);
    c={};c.release=true;s.advance(w,c,.03);
    c={};c.tracked=false;s.advance(w,c,.03);
    assert(!s.hasTracking && !s.attack.casting && s.sim.wells.empty());
    tick(s,w,100,90);
    assert(cues(s,Sound::Rumble,Element::Vortex)==2);
    s.sim.wells.push_back({});s.resetTrial();assert(s.sim.wells.empty());
}
void slash(const World& w,int hz,bool controller){
    auto s=field();
    tick(s,w,hz/2,hz);
    const size_t old=s.sim.blocks.size();
    const auto before=s.sim.now;
    Command c;c.choose=8;c.press=true;c.look=true;c.yaw=.17;c.pitch=.048;
    if(controller){c.gripped=c.physical=c.oneCut=true;c.cutAlong=X*.36-Z*.094;c.muzzle=s.head()+Y*.51;}
    s.advance(w,c,1./hz);
    assert(s.sim.blocks.size()>old && s.sim.cleave.hit && s.cutPause>0.);
    assert(s.sim.now==before && !s.stopped && !s.attack.cutReady && !s.attack.drawing);
    const auto& second=s.sim.blocks.back();
    auto first=std::find_if(s.sim.blocks.begin(),s.sim.blocks.begin()+old,[&](const auto& b){
        return length(b.base-second.base)<1.e-8 && dot(second.cut,b.cut)<-.999;
    });
    assert(first!=s.sim.blocks.begin()+old && std::abs(first->cutOffset+second.cutOffset)<1.e-8);
    V centre=second.position;
    const size_t mate=size_t(first-s.sim.blocks.begin());
    assert(dot(second.velocity-first->velocity,first->basis().world(first->cut))>2.);
    double held=0;
    while(s.cutPause>0.){
        Command move;move.headOffset=X*.1;move.look=true;move.yaw=.23;
        s.advance(w,move,1./hz);
        assert(s.headOffset.x==.1 && s.player.yaw==.23);
        if(s.cutPause>0.)assert(s.sim.now==before && length(s.sim.blocks.back().position-centre)==0);
        held+=1./hz;
    }
    assert(std::abs(held-CleaveStroke::pause)<1./hz+.015);
    tick(s,w,hz/4,hz);
    // A downward half can already be resting on the floor. Its partner
    // must still have separated and the simulation must be advancing.
    assert(length(s.sim.blocks.back().position-s.sim.blocks[mate].position)>.24 && s.sim.now>before);
    assert(cues(s,Sound::Arc,Element::Cleave)==1);
    c={};c.choose=7;c.press=true;s.advance(w,c,1./hz);tick(s,w,int(.91*hz),hz);
    assert(s.sim.blocks.size()==old && s.sim.cleave.born<0);
    auto miss=field();
    c={};c.choose=8;c.press=true;c.look=true;c.pitch=1.1;c.yaw=pi;
    miss.advance(w,c,1./hz);
    assert(!miss.sim.cleave.hit && miss.cutPause==0. && miss.sim.now>0.);
    assert(!cues(miss,Sound::Arc,Element::Cleave) && miss.sim.blocks.size()==old);
}
double volume(const slice::Mesh& mesh){
    double result=0;
    for(auto& t:mesh)result+=dot(t.a,cross(t.b,t.c))/6.;
    return std::abs(result);
}
void stream(const World& w){
    auto s=field();
    auto index=std::make_shared<breakage::Catalog>();index->signature=652;
    V p{0.,6.,1.65},half{.47,.42,.77};
    const auto id=index->append(breakage::box(p-half,p+half,breakage::Kind::Stone));
    index->plantBase=id+1;
    Model box;box.box({p,{}},half,0.);
    for(const auto& tri:box.w.parts[0].tris)index->surfaces[id].push_back({tri.a,tri.b,tri.c,2});
    s.catalogue=index;
    Command c;c.choose=8;c.press=true;c.yaw=0;c.pitch=0;c.look=true;
    s.advance(w,c,1./60);
    const auto& cuts=s.sim.breakage.sections;
    assert(s.sim.breakage.broken(id) && cuts.size()==2);
    assert(std::abs(volume(*cuts.front().faces)+volume(*cuts.back().faces)-8.*half.x*half.y*half.z)<1.e-6);
    // The exposed face is tilted toward the caster. The centre ray must
    // now hit the face. A ray along the actual kerf still passes through it.
    const auto n=unit(cross(Y,unit(X*.36-Z*.094)));
    const auto plane=unit((n.z<0.?-n:n)-Y*.43);
    const auto tangent=unit(Y-plane*dot(Y,plane));
    assert(s.trace(s.head(),Y,6.5).kind==Species::Solid);
    assert(s.trace(p-Y*half.y-tangent*1.4,tangent,2.8).kind==Species::None);
    assert(s.trace(s.head()+Z*.38,Y,6.5).kind==Species::Solid);
    auto old=cuts.front().faces;
    s.split(s.head(),unit(Y-Z*.56),unit(Y+Z*.56));
    assert(cuts.size()==4 && cuts.front().faces!=old);
    std::vector<uint8_t> base,extra;
    assert(s.save(base) && s.saveMatter(base,extra));
    auto other=field();other.catalogue=index;
    assert(other.load(base) && other.loadMatter(base,extra));
    assert(other.sim.breakage.sections.size()==4);
    extra.back()^=1;
    assert(!other.loadMatter(base,extra) && other.sim.breakage.sections.size()==4);
    index->surfaces.clear();
    tick(s,w,180,60);
    for(const auto& part:cuts)assert(part.resting && part.p.z>0.);
    s.attract({p,Z,1.5},.05);
    for(const auto& part:cuts)assert(!part.resting && dot(part.v,p-part.p)>0.);
}
void pottery(const World& w){
    const auto& shell=Block::pottery();
    const double original=volume(shell);
    assert(original>.01 && original<.08);
    for(double pitch:{0.,.05,.22,-.18}){
        const V d=unit(Y+Z*pitch);
        slice::Fan plane(-d,unit(d-X*.5),unit(d+X*.5));
        slice::Mesh halves[2];V hit;
        assert(slice::bisect(shell,plane,halves,hit));
        assert(std::abs(volume(halves[0])+volume(halves[1])-original)<1.e-6);
        // The eye can look through the mouth. Only the cut rim is capped.
        for(const auto& half:halves){
            int faces=0;
            for(const auto& t:half)if(t.tone==1.){
                ++faces;
                assert((breakage::Face{t.a,t.b,t.c}.ray(Z,-Z)>1.5));
            }
            assert(faces>=12);
        }
    }
    auto s=field();auto index=std::make_shared<breakage::Catalog>();index->signature=821;s.catalogue=index;
    const auto pot=s.sim.blocks.back();assert(pot.material==Material::Clay);
    assert(s.trace(pot.position+Z*.75,-Z,1.).kind==Species::None);
    s.player.foot=origin+V{5.96,1.7,0};
    const auto dir=unit(pot.position-s.head());
    Command stroke;stroke.hasRay=true;stroke.rayOrigin=s.head();stroke.ray=dir;stroke.choose=8;stroke.press=true;
    s.advance(w,stroke,1./60.);
    int pieces=0;double leftVolume=0.,mass=0.;
    for(const auto& part:s.sim.blocks)if(part.material==Material::Clay){
        assert(part.solid);
        leftVolume+=volume(*part.solid);mass+=part.mass;pieces++;
    }
    assert(pieces==2 && std::abs(leftVolume-original)<1.e-6 && std::abs(mass-pot.mass)<.00001);
    std::vector<uint8_t> save,record;
    assert(s.save(save) && s.saveMatter(save,record));
    auto reload=field();reload.catalogue=index;
    assert(reload.load(save) && reload.loadMatter(save,record));
    std::cout<<"Hollow vessel: "<<original<<" cubic metres conserved, mouth stays open\n";
}
void streamedPressure(const World& w){
    auto s=field();
    auto index=std::make_shared<breakage::Catalog>();index->signature=921;
    const V target{0.,6.,1.},centre=target+Z*.84,h{.39,.39,.48};
    auto insert=[&](V p,breakage::Kind kind){return index->append(breakage::box(p-h,p+h,kind));};
    auto part=insert(centre,breakage::Kind::Stone);
    auto side=insert(centre+X*5.,breakage::Kind::Wood);
    auto span=insert(centre+X*.87,breakage::Kind::Bridge);
    const V town{41.,-220.,2.};
    auto protectedId=insert(town,breakage::Kind::Stone);
    s.catalogue=index;
    Command c;c.choose=5;c.press=true;c.worldPin=true;c.pinnedTarget=target;
    s.advance(w,c,1./60.);
    tick(s,w,24,60);
    assert(!s.sim.breakage.broken(part) && s.sim.breakage.pieces.empty());
    for(int i=0;i<100 && !s.sim.breakage.broken(part);i++)tick(s,w,1,60);
    assert(s.attack.casting && s.sim.breakage.broken(part) && !s.sim.breakage.broken(side));
    assert(!s.sim.breakage.broken(span) && !s.sim.breakage.pieces.empty());
    for(const auto& piece:s.sim.breakage.pieces)if(piece.owner==part)
        assert(dot(centre-piece.p,piece.v)>0.);
    s.impactWorld(town,Z,2.,4.,false,true);
    assert(!s.sim.breakage.broken(protectedId));
    assert(!cues(s,Sound::Rumble,Element::Vortex));
    std::cout<<"Streamed core fractured during hold, bridge and distant pieces intact\n";
}
void recut(const World& w){
    auto s=field();
    auto index=std::make_shared<breakage::Catalog>();index->signature=153;
    s.catalogue=index;
    // Use the actual second crate in the stack, and isolate it from the
    // training animal. The two orthogonal cuts must conserve the solid.
    const auto originBox=s.sim.blocks[56];
    const V centre=originBox.position;
    const V eye=centre-Y*2.4;
    const auto mass=originBox.mass;
    const V half=originBox.half;
    s.split(eye,unit(Y-X*.24),unit(Y+X*.24));
    s.split(eye,unit(Y-Z*.24),unit(Y+Z*.24));
    int count=0;double total=0.,weight=0.;
    for(const auto& part:s.sim.blocks)if(length(part.base-centre)<1.e-5){
        assert(part.solid && part.free && !part.resting);
        total+=volume(*part.solid);weight+=part.mass;++count;
    }
    assert(count==4 && std::abs(weight-mass)<1.e-8 && std::abs(total-8.*half.x*half.y*half.z)<1.e-6);
    assert(s.trace(eye,Y,2.7).kind==Species::None);
    std::vector<uint8_t> base,blob;
    assert(s.save(base) && s.saveMatter(base,blob));
    auto loaded=field();loaded.catalogue=index;
    assert(loaded.load(base) && loaded.loadMatter(base,blob));
    assert(loaded.sim.blocks[56].solid && loaded.trace(eye,Y,2.7).kind==Species::None);
    tick(s,w,5*60,60);
    for(const auto& b:s.sim.blocks)if(b.solid){
        const auto pose=Pose{b.position,b.basis()};
        double low=1.e6;
        for(const auto& t:*b.solid)for(auto v:{t.a,t.b,t.c})low=std::min(low,pose.at(v).z);
        assert(std::abs(low-s.itemFloor(b.position))<.026);
    }
}
void streamedFloor(){
    std::ifstream input("LocalProof/Stream/Field.regions",std::ios::binary|std::ios::ate);
    const auto bytes=input.tellg();
    Regions grid;
    assert(grid.open(bytes,[&](uint64_t at,void* dst,size_t n){
        return bool(input.seekg(at).read(static_cast<char*>(dst),n));
    }));
    auto s=field();s.catalogue=grid.objects();
    for(int i=0;i<150;++i){
        assert(grid.tick(origin+Z*eyeHeight,Y,1./30.,[](int,bool,const auto&){},[](int){},24000,true));
        if(grid.viewReady())break;
    }
    assert(grid.viewReady());
    const V aim=forward(1.028,.081),edge=axes(1.028,.081).world({.36,0.,-.094});
    s.split(s.head(),unit(aim-edge*2.),unit(aim+edge*2.));
    assert(s.cutPause>0. && grid.sync(s.sim.breakage));
    int owners=0;
    for(const auto& half:s.sim.breakage.sections){
        const auto it=s.catalogue->surfaces.find(half.owner);
        if(it==s.catalogue->surfaces.end())continue;
        assert(s.sim.breakage.broken(half.owner));
        bool cap=false,exterior=false;
        for(const auto& tri:*half.faces){
            if(tri.tone==1.){cap=true;continue;}
            exterior=true;
            assert(std::any_of(it->second.begin(),it->second.end(),[&](const auto& f){return f.tone==tri.tone;}));
        }
        assert(cap && exterior);++owners;
    }
    assert(owners>=2);
    std::cout<<"Preserved original surfaces on "<<owners<<" halves in the loaded first-floor pages\n";
    // The west-facing shaft has a discrete capital and trim. The whole
    // detached top must move with the shaft, including after a round trip.
    auto tower=field();tower.catalogue=grid.objects();
    const V top{12.006,6.21,7.2};
    const V underneath{12.006,6.21,.67};
    const auto cap=tower.trace(top-Y*2.,Y,4.),foot=tower.trace(underneath-Y*2.,Y,4.);
    assert(cap.kind==Species::Solid && foot.kind==Species::Solid && foot.id!=cap.id);
    Command swipe;swipe.choose=8;swipe.press=true;swipe.look=true;swipe.yaw=1.028;swipe.pitch=.081;
    World w;build(w);tower.advance(w,swipe,1./30.);
    const auto& change=tower.sim.breakage;
    assert(change.broken(cap.id) && !change.broken(foot.id));
    auto high=[](const auto& segment){
        for(const auto& face:*segment.faces)if(face.a.z+segment.p.z>7.38 && !segment.resting)return true;
        return false;
    };
    assert(std::any_of(change.sections.begin(),change.sections.end(),high));
    std::vector<uint8_t> save,record;
    assert(tower.save(save) && tower.saveMatter(save,record));
    auto reload=field();reload.catalogue=tower.catalogue;
    assert(reload.load(save) && reload.loadMatter(save,record));
    const auto& sections=reload.sim.breakage.sections;
    assert(reload.sim.breakage.broken(cap.id) && std::any_of(sections.begin(),sections.end(),high));
    tick(tower,w,180,60);
    assert(tower.trace(top-Y*2.,Y,4.).kind==Species::None);
}
void cutCorner(){
    auto s=field();auto index=std::make_shared<breakage::Catalog>();index->signature=34;s.catalogue=index;
    // Isolate one crate. The diagonal cut takes out the NE corner. The
    // second, horizontal cut must not restore its old collision box.
    const V centre{9.,3.,.50};
    auto& crate=s.sim.blocks[57];
    crate.position=crate.base=centre;crate.cut=unit(X+Y);
    const auto low=centre-Y*2.;
    s.split(low,unit(Y+X*.4),unit(Y-X*.4));
    auto verify=[&](const Session& game){
        assert(game.sim.blocks[57].solid);
        const auto gap=flat(centre)+V{.435,.423,0},wall=flat(centre)-V{.22,.21,0};
        assert(game.trace(gap+Z*1.62,-Z,1.5).kind==Species::None && game.permitted(gap));
        assert(game.trace(wall+Z*1.62,-Z,1.5).kind==Species::Wood && !game.permitted(wall));
    };
    verify(s);
    std::vector<uint8_t> base,record;
    assert(s.save(base) && s.saveMatter(base,record));
    auto resumed=field();resumed.catalogue=index;
    assert(resumed.load(base) && resumed.loadMatter(base,record));verify(resumed);
}
void injuries(const World& w){
    auto s=field();
    auto index=std::make_shared<breakage::Catalog>();index->signature=991;s.catalogue=index;
    const auto start=people::town::mark(s,7);
    Command c;c.choose=5;c.press=true;c.look=true;c.yaw=.17;c.pitch=-.012;
    tick(s,w,20,60);
    s.advance(w,c,1./60.);
    tick(s,w,146,60);
    const auto injured=s.sim.residents[7];
    assert(injured.health<100. && injured.airborne && length(injured.foot-start)>2.);
    s.cancel();
    std::vector<uint8_t> base,record;
    assert(s.save(base) && s.saveMatter(base,record));
    auto next=field();next.catalogue=index;
    assert(next.load(base) && next.loadMatter(base,record));
    assert(next.sim.residents[7].health==injured.health && length(people::town::mark(next,7)-injured.foot)<1.e-6);
    s.stopped=true;tick(s,w,40,60);
    assert(length(people::town::mark(s,7)-injured.foot)<1.e-7);
    s.stopped=false;
    c={};c.choose=7;c.press=true;s.advance(w,c,1./60.);tick(s,w,150,60);
    assert(s.sim.residents[7].health==100. && length(people::town::mark(s,7)-start)<1.e-5);
    auto close=field();
    const auto ray=unit(start+Z*1.2-close.head());
    Command strike;strike.choose=8;strike.press=true;strike.hasRay=true;strike.rayOrigin=close.head();strike.ray=ray;
    close.advance(w,strike,1./60.);
    assert(close.sim.residents[7].health<100. && close.cutPause>0.);
    const double before=close.sim.residents[7].health;
    close.resetTrial();assert(close.sim.residents[7].health==before); // no healing via a new boar encounter
}
void respawn(const World& w,int hz){
    auto s=field();
    auto catalog=std::make_shared<breakage::Catalog>();catalog->signature=716;s.catalogue=catalog;
    tick(s,w,hz/2,hz);
    auto& npc=s.sim.residents[7];
    const auto home=people::town::mark(s,7);
    LiveMap map;map.sample(s,true);map.focus(LiveMap::Courier);
    assert(map.selected==LiveMap::Courier && map.shown(LiveMap::Courier));
    s.hurtResident(7,35.,s.head(),X+Z*3.,Element::Vortex);
    tick(s,w,hz/3,hz);
    assert(npc.health==65. && length(home-people::town::mark(s,7))>.2);
    s.hurtResident(7,80.,s.head(),-Z,Element::Vortex);
    const auto died=s.sim.now;
    assert(npc.dead() && !npc.airborne);
    map.sample(s);
    assert(!map.shown(LiveMap::Courier) && map.selected==-1);
    tick(s,w,hz,hz);
    s.hurtResident(7,50.,s.head(),X,Element::Cleave);
    assert(npc.lastHit==died && npc.dead()); // a missing target cannot be killed twice
    s.stopped=true;tick(s,w,hz,hz);s.stopped=false;
    assert(std::abs(s.sim.now-died-1.)<1.e-6);
    tick(s,w,hz,hz);
    std::vector<uint8_t> base,record;
    assert(s.save(base) && s.saveMatter(base,record));
    auto resumed=field();resumed.catalogue=catalog;
    assert(resumed.load(base) && resumed.loadMatter(base,record));
    resumed.mode=Entry::Field;resumed.page=Page::Hidden;
    for(auto* game:{&s,&resumed}){
        tick(*game,w,3*hz-1,hz);
        assert(game->sim.residents[7].dead());
        tick(*game,w,1,hz);
        const auto& living=game->sim.residents[7];
        assert(living.health==100. && !living.displaced && !living.airborne);
        assert(length(people::town::mark(*game,7)-home)<1.e-7 && length(living.velocity)<1.e-8);
        map.sample(*game,true);
        assert(map.shown(LiveMap::Courier) && length(map.points[LiveMap::Courier].world-origin-home)<1.e-7);
        assert(std::abs(game->sim.now-died-5.)<.00001);
    }
    Command c;c.choose=7;c.press=true;
    s.advance(w,c,1./hz);tick(s,w,int(.76*hz),hz);
    assert(s.reversingTime() && npc.dead());
    map.sample(s,true);assert(!map.shown(LiveMap::Courier));
    c={};c.release=true;s.advance(w,c,1./hz);tick(s,w,hz,hz);
    assert(npc.health==100. && !npc.displaced);
    auto channel=field();
    c={};c.choose=5;c.press=true;c.look=true;c.yaw=.17;c.pitch=-.012;
    channel.advance(w,c,1./hz);tick(channel,w,6*hz,hz);
    assert(channel.sim.residents[7].dead() && channel.attack.casting);
    const auto end=channel.sim.residents[7].lastHit;
    c={};c.release=true;channel.advance(w,c,1./hz);
    while(channel.sim.now<end+5.-1./hz-.00001)channel.advance(w,{},1./hz);
    assert(channel.sim.residents[7].dead());
    tick(channel,w,2,hz);
    assert(channel.sim.residents[7].health==100.);
    std::cout<<hz<<" Hz: resident death at "<<end<<" s, returned at +5 s, including reload and rewind\n";
}
void townReturn(const World& w){
    auto s=field();
    std::array<V,8> places{};
    for(int i=0;i<8;i++){
        places[i]=people::town::mark(s,i);
        s.hurtResident(i,120.,s.head(),X+Z,Element::Vortex);
        tick(s,w,3,60);
    }
    s.mode=Entry::Paused;tick(s,w,360,60);
    s.mode=Entry::Field;s.page=Page::Hidden;
    tick(s,w,275,60);
    for(int i=0;i<8;i++){
        assert(s.sim.residents[i].dead());
        tick(s,w,1,60);
        const auto& body=s.sim.residents[i];
        assert(body.health==100. && !body.airborne && !body.displaced);
        assert(length(people::town::mark(s,i)-places[i])<.00001);
        tick(s,w,2,60);
    }
    std::cout<<"Eight separate resident timers and stations, paused for six seconds\n";
}
void sectionReadability(const World& w){
    for(bool wood:{false,true}){
        auto s=field();
        auto catalog=std::make_shared<breakage::Catalog>();catalog->signature=512;s.catalogue=catalog;
        const auto target=wood?V{4.89,4.75,.584}:V{2.13,12.4,.813};
        Command c;c.press=true;c.choose=8;c.look=true;
        auto d=unit(target-s.head());c.yaw=std::atan2(d.x,d.y);c.pitch=std::asin(d.z);
        const auto contact=s.trace(s.head(),d,36.).at;
        s.advance(w,c,1./60.);
        assert(s.sim.cleave.hit && s.cutPause>0.);
        int base=-1,members=0,stationary=0;
        for(size_t i=0;i<s.sim.blocks.size();i++){
            const auto& b=s.sim.blocks[i];
            if(b.carrier>=0)++members;
            if(length(b.cut)>.9 && !b.free){
                const double plane=dot(contact-b.position,b.basis().world(b.cut))-b.cutOffset*b.scale;
                assert(std::abs(plane)<.00001);
                ++stationary;
                if(length(b.position-target)<1.)base=int(i);
            }
        }
        assert(base>=0 && members>0 && stationary>=2);
        const Block lower=s.sim.blocks[base];
        assert(dot(lower.basis().world(lower.cut),-d)>.26);
        std::vector<uint8_t> data,extra;assert(s.save(data) && s.saveMatter(data,extra));
        auto reload=field();reload.catalogue=catalog;
        assert(reload.load(data) && reload.loadMatter(data,extra));
        assert(std::count_if(reload.sim.blocks.begin(),reload.sim.blocks.end(),[](auto& b){return b.carrier>=0;})==members);
        tick(s,w,90,60);
        assert(!s.sim.blocks[base].free && length(s.sim.blocks[base].position-lower.position)<.001);
        Model g;objects(g,s);
        double area=0.;
        for(auto& part:g.w.parts)for(auto& t:part.tris)if(int(t.tone)==(wood?dye::FreshWood:dye::FreshStone)){
            if(length(t.a-lower.position)<1.)area+=.5*length(cross(t.b-t.a,t.c-t.a));
        }
        assert(area>.12);
        tick(s,w,3*60,60);
        assert(std::none_of(s.sim.blocks.begin(),s.sim.blocks.end(),[](const auto& b){return b.carrier>=0;}));
        std::cout<<(wood?"Oak":"Stone")<<" retained cross section "<<area<<" m2, connected components "<<members<<"\n";
    }
}
}
int main(){
    World w;build(w);
    assert(std::abs(Singularity::opening(.6)-.629929)<1.e-6);
    assert(std::abs(Singularity::opening(1.3)-.830308)<1.e-6);
    for(int hz:{24,30,60,90,120}){
        well(w,hz);
        respawn(w,hz);
        for(bool controller:{false,true})slash(w,hz,controller);
    }
    interrupt(w);stream(w);streamedPressure(w);recut(w);cutCorner();pottery(w);streamedFloor();injuries(w);townReturn(w);sectionReadability(w);
    std::cout<<"PASS held, collapse, time controls, direct cuts, closed halves, repeated cuts, save and restore\n";
}
