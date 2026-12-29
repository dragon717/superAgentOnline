#include "Play/LegacySpell.h"
#include "Play/PlaneCut.h"
#include "Play/Regions.h"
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
    assert(!s.sim.heldWell.held);
    int outward=0;
    for(const auto& b:s.sim.blocks)if(b.free && dot(b.position-centre,b.velocity)>0)++outward;
    assert(outward>4);
    tick(s,w,3*hz,hz);
    assert(s.sim.wells.empty() && cues(s,Sound::Rumble,Element::Vortex)==1);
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
    assert(s.trace(s.head(),Y,6.5).kind==Species::None);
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
}
}
int main(){
    World w;build(w);
    assert(std::abs(Singularity::opening(.6)-.629929)<1.e-6);
    assert(std::abs(Singularity::opening(1.3)-.830308)<1.e-6);
    for(int hz:{24,30,60,90,120}){
        well(w,hz);
        for(bool controller:{false,true})slash(w,hz,controller);
    }
    interrupt(w);stream(w);recut(w);streamedFloor();
    std::cout<<"PASS held, collapse, time controls, direct cuts, closed halves, repeated cuts, save and restore\n";
}
