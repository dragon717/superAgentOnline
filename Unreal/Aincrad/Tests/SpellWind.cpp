#include "People/TownLife.h"
#include "Play/SpellWind.h"
#include "Play/Draw.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace ain;
using namespace ain::people;
namespace {
template<class T>bool read(const char* key,T& model){
    std::ifstream f(std::string("Art/People/")+key+".bin",std::ios::binary);
    std::vector<char> b((std::istreambuf_iterator<char>(f)),{});
    return f&&model.load(b.data(),b.size());
}
Session live(){
    Session s;s.mode=Entry::Field;s.page=Page::Hidden;s.equipped=Tool::Spell;return s;
}
struct Casting {
    const World& world;
    Session s=live();
    double dt;
    Command c;
    explicit Casting(const World& level,int rate):world(level),dt(1./rate){}
    void start(int index,V target){
        c={};c.worldPin=true;c.pinnedTarget=target;c.press=true;c.choose=index;
    }
    void step(){
        s.advance(world,c,dt);
        if(c.release||c.cancel)c={};
        c.choose=-1;c.press=false;
    }
    void wait(double seconds){for(int i=0;i<int(std::round(seconds/dt));++i)step();}
};
struct Cloud {
    double floor=1.e6,top=-1.e6;
    size_t faces=0;
    explicit Cloud(const Session& s){
        Model effect;drawArts(effect,s,GroundPass::Animated);
        for(const auto& part:effect.w.parts)for(const auto& tri:part.tris){
            if(int(tri.tone)!=dye::Condensation)continue;
            ++faces;
            for(auto p:{tri.a,tri.b,tri.c}){
                floor=std::min(floor,p.z);
                top=std::max(top,p.z);
            }
        }
    }
};
void market(const World& level){
    Casting cast(level,60);auto& s=cast.s;
    const V home=town::home(s,2);
    const V aim=home+Y*1.45+Z*1.12;
    assert(home.z< -8.&&std::abs(airflow::grounded(s,aim).z-home.z)<.002);
    const V pool{-5.54,3.9,1.};
    assert(std::abs(airflow::grounded(s,pool).z-s.surfaceAt(pool).z)<.001);
    cast.start(6,aim);cast.wait(1.76);
    assert(length(s.sim.residents[2].wind.air)>18.);
    assert(std::abs(s.sim.wind.funnel.z-home.z)<.002);
    const Cloud held(s);
    assert(held.faces>1000&&std::abs(held.floor-home.z)<.005&&held.top>home.z+15.);
    cast.c.release=true;cast.step();
    assert(s.sim.wind.pulses.size()==1);
    assert(std::abs(s.sim.wind.pulses[0].origin.z-home.z)<.002);
    const Cloud released(s);
    assert(released.faces>1000&&released.faces<=held.faces+16&&released.floor<home.z+.24);
    s.events.clear();
    s.stopped=true;cast.wait(1.76);
    const Cloud frozen(s);
    assert(frozen.faces==released.faces&&std::abs(frozen.floor-released.floor)<1.e-7);
    s.stopped=false;cast.wait(.37);
    const Cloud rising(s);
    assert(rising.faces>900&&rising.floor>released.floor+.9);
    cast.wait(1.37);
    assert(Cloud(s).faces==0&&s.sim.wind.pulses.empty());
    cast.start(6,aim);cast.wait(1.76);cast.c.release=true;cast.step();cast.wait(.22);
    cast.start(7,home);cast.wait(.73);
    assert(s.reversingTime()&&s.sim.wind.charge>1.45&&s.sim.wind.pulses.empty());
    const Cloud rewind(s);
    assert(rewind.faces>1000&&std::abs(rewind.floor-home.z)<.005);
    cast.c.tracked=false;cast.step();
    assert(Cloud(s).faces==0);
    std::cout<<"PASS market cyclone at "<<held.floor<<" m: stop, retreat, rewind and tracking loss"<<std::endl;
}
void spells(const World& level,int hz){
    Casting cast(level,hz);auto& s=cast.s;
    const auto home=town::mark(s,7);
    auto& resident=s.sim.residents[7];
    cast.start(6,home+V{1.5,.48,0.});
    cast.wait(1.5);
    const V start=home+Z*1.22;
    const V held=resident.wind.air;
    assert(length(held)>18.&&held.z>7.);
    assert(length(resident.wind.lean)>.82);
    assert(held.x>0.&&held.y<0.);
    assert(length(s.sim.residents[2].wind.air)==0.);
    assert(length(airflow::local(s.sim,start+X*15.))==0.);
    assert(!resident.displaced&&resident.health==100.);
    cast.c.pinnedTarget=home-X*2.;cast.wait(.73);
    assert(resident.wind.air.x<0.&&resident.wind.air.y>0.);
    cast.c.release=true;cast.step();
    assert(!s.attack.casting&&s.sim.wind.charge==0.&&s.sim.wind.pulses.size()==1);
    assert(length(resident.wind.air)>16.);
    const auto current=s.sim.now;
    const auto before=resident.wind;
    s.stopped=true;cast.wait(.28);
    assert(s.sim.now==current&&length(before.lean-resident.wind.lean)==0.);
    s.stopped=false;cast.wait(.71);
    assert(length(resident.wind.air)>5.&&length(resident.wind.air)<18.);
    cast.wait(2.6);
    assert(s.sim.wind.pulses.empty()&&!resident.wind.active()&&length(resident.wind.air)==0.);
    assert(!resident.displaced&&length(town::mark(s,7)-home)==0.);
    cast.start(6,home+X);cast.wait(.8);cast.c.cancel=true;cast.step();
    assert(!s.attack.casting&&s.sim.wind.charge==0.&&s.sim.wind.pulses.empty());
    cast.wait(1.4);assert(!resident.wind.active());
    cast.start(6,home+X);cast.wait(1.);cast.c.release=true;cast.step();cast.wait(.22);
    const auto peak=s.sim.now;
    cast.start(7,home);cast.wait(.56);
    assert(s.sim.now<peak&&s.reversingTime());
    assert(length(resident.wind.air)>1.);
    cast.c.tracked=false;cast.step();
    assert(!s.hasTracking&&s.sim.wind.pulses.empty()&&!resident.wind.active());
    for(const auto& snap:s.history)assert(snap.world.wind.pulses.empty()&&
        !snap.world.wind.inward&&!snap.world.wind.charge);
    Casting collapse(level,hz);
    auto& sim=collapse.s.sim;
    collapse.start(5,home+V{1.5,.48,.0});collapse.wait(1.5);
    assert(sim.wind.inward&&sim.residents[7].airborne);
    const auto center=sim.heldWell.center;
    assert(dot(airflow::local(sim,start),center-start)>0.);
    collapse.c.release=true;collapse.step();
    assert(!sim.wind.inward&&sim.wells.size()==1);
    const V station=center+X*4.;
    assert(dot(airflow::local(sim,station),X)<0.);
    double push=0.;
    for(int i=0;i<hz;++i){
        collapse.step();
        push=std::max(push,dot(airflow::local(sim,station),X));
    }
    assert(push>18.&&sim.residents[7].health<100.);
    collapse.wait(3.);assert(!sim.residents[7].wind.active()&&sim.wells.empty());
    for(int index:{0,2,4}){
        Casting one(level,hz);
        one.start(index,home+V{.44,.58,.45});
        one.wait(.83);one.c.release=true;
        double speed=0.;
        for(int k=0;k<2*hz;k++){
            one.step();
            speed=std::max(speed,length(one.s.sim.residents[7].wind.air));
        }
        assert(speed>4.);
        one.wait(.9);assert(!one.s.sim.residents[7].wind.active());
    }
    Casting tentative(level,hz);
    tentative.start(6,home+X);tentative.c.source=InputType::Voice;tentative.wait(.85);
    assert(!tentative.s.sim.residents[7].wind.active());
    std::cout<<"PASS "<<hz<<" Hz tornado "<<length(held)<<" m/s, wave "<<push<<" m/s, stop, rewind, cancel, tracking loss and impact bursts"<<std::endl;
}
// Keep the same work cycle in each comparison. A third copy gets the
// exact braced skeleton but no airflow, isolating visible cloth and locks.
void wardrobe(const World& level){
    Cast actors;assert(actors.load([](const char* key,auto& asset){return read(key,asset);}));
    town::ResidentHeads heads;assert(read("ResidentHeads",heads));
    auto gm=portrait::Controls::field();
    for(int slot=0;slot<8;++slot){
        Casting cast(level,60);
        const auto id=town::castOrder[slot];
        auto& scene=cast.s;
        V foot=town::mark(scene,slot);
        const auto& body=scene.sim.residents[slot];
        auto& controls=gm.actors[int(id)];
        const auto& head=heads.models[int(id)];
        Person wind,calm,posture;
        double airPeak=0.,helmet=0.,footSlip=0.,fabric=0.,locks=0.,drop=0.;
        double lastPose=0.,lastCloth=0.,lastHair=0.;
        for(int frame=0;frame<157;++frame){
            if(frame==6)cast.start(6,foot+X*1.85+Y*1.23);
            if(frame==41)cast.c.release=true;
            for(int step=0;step<3;step++)cast.step();
            const auto& load=body.wind;
            airPeak=std::max(airPeak,length(load.air));
            const double time=scene.sim.now;
            auto render=[&](Person& actor,const WindLoad* pressure){
                town::perform(actors,actor,head,id,foot,.0,time*.87,time,Motion::Idle,
                    foot+Y*1.87+Z*1.45,false,&controls,false,nullptr,time,pressure);
            };
            WindLoad dry=load;dry.air={};
            render(wind,&load);render(posture,&dry);render(calm,nullptr);
            const auto& pose=wind.pose;
            assert(valid(pose.skull)&&valid(pose.chest));
            assert(length(pose.eyes-posture.pose.eyes)<1.e-9);
            assert(length(wind.hairFrame.wind-load.air)<1.e-8);
            lastPose=length(pose.eyes-calm.pose.eyes);
            helmet=std::max(helmet,lastPose);
            drop=std::max(drop,calm.pose.hip.z-pose.hip.z);
            for(int j:{0,1}){
                auto bone=[](V a,V b,V x,V y){return std::abs(length(a-b)-length(x-y));};
                const auto& q=calm.pose;
                assert(bone(pose.knee[j],pose.thigh[j],q.knee[j],q.thigh[j])<1.e-6);
                assert(bone(pose.knee[j],pose.ankle[j],q.knee[j],q.ankle[j])<1.e-6);
                assert(bone(pose.shoulder[j],pose.elbow[j],q.shoulder[j],q.elbow[j])<1.e-6);
                assert(bone(pose.elbow[j],pose.wrist[j],q.elbow[j],q.wrist[j])<1.e-6);
                footSlip=std::max({footSlip,length(pose.ankle[j]-q.ankle[j]),length(pose.toe[j]-q.toe[j])});
            }
            const auto& m=wind.parts[Fabric];
            const auto& fixed=posture.parts[Fabric];
            assert(m.indices==fixed.indices&&m.vertices.size()==fixed.vertices.size());
            lastCloth=lastHair=0.;
            for(auto k:m.indices){
                auto& v=m.vertices[k];double move=length(v.position-fixed.vertices[k].position);
                assert(std::isfinite(move+length(v.normal)));
                if(v.surface==SurfaceGroup::Hair)lastHair=std::max(lastHair,move);
                if(v.surface==SurfaceGroup::Cloth&&v.finish!=ClothFinish::None)lastCloth=std::max(lastCloth,move);
            }
            locks=std::max(locks,lastHair);
            fabric=std::max(fabric,lastCloth);
            if(frame==31){
                const auto mesh=m;
                const auto steps=wind.wardrobe.panels.cuts[0].steps;
                render(wind,&load);
                assert(steps==wind.wardrobe.panels.cuts[0].steps);
                for(auto k:m.indices)assert(length(mesh.vertices[k].position-m.vertices[k].position)<1.e-8);
            }
        }
        std::cout<<"ACTOR "<<int(id)<<" peak "<<airPeak<<" m/s eye "<<helmet*1000.<<" drop "<<drop*1000.
                 <<" cloth "<<fabric*1000.<<" hair "<<locks*1000.<<" slip "<<footSlip*1000.
                 <<" end "<<lastPose*1000.<<" "<<lastCloth*1000.<<" "<<lastHair*1000.<<std::endl;
        assert(!body.displaced&&body.health==100.&&!body.wind.active());
        assert(airPeak>18.&&helmet>.070&&drop>.032&&footSlip<.00001);
        assert(fabric>.0001&&locks>.0001&&locks<.42&&lastPose<.00001);
        // Evaluate against a moving, equally braced twin. A loose hem
        // can settle into a different fold, but no hair may stay snagged.
        assert(lastHair<.005&&lastCloth<.016);
    }
}

}
int main(){
    World w;build(w);
    market(w);
    for(int hz:{30,60,90,120})spells(w,hz);
    wardrobe(w);
}
