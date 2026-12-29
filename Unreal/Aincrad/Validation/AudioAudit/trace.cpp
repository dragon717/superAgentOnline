// Standalone event probe. No UE device or mixer. Use real game producers, never an alternative combat simulation.
#include "Endpoint.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <iomanip>
#include <cassert>
#include <vector>
using namespace ain;
using namespace ain::play;
namespace field = ain::play;
namespace {
constexpr double dt=1./60;
void ready(Session& s) {
    s.mode=Entry::Field; s.page=Page::Hidden; s.kept.fruit.stowed=true;
}
int count(const Session& s,Sound cue) {
    return int(std::count_if(s.events.begin(),s.events.end(),[&](const Event& e){return e.cue==cue;}));
}
void dump(const char* scene,const Session& s,double t0=0,uint64_t first=0) {
    Endpoint desktop,vision;desktop.Heard=vision.Heard=first;
    desktop.regular(s);vision.vision(s);
    for(const auto& e:s.events) {
        if(e.serial<=first) continue;
        std::cout<<scene<<','<<e.serial<<','<<e.time-t0<<','<<cueName(e.cue)<<','<<e.id<<','
                 <<int(e.element)<<','<<e.pos.x<<','<<e.pos.y<<','<<e.pos.z<<','<<e.dir.x<<','
                 <<e.dir.y<<','<<e.dir.z<<','<<e.level<<','<<noise(unsigned(e.serial)*677u);
        for(auto* playback:{&desktop,&vision}){
            const auto& row=playback->calls[e.serial];
            std::cout<<','<<row.name<<','<<row.gain<<','<<row.pitch;
        }
        std::cout<<'\n';
    }
}
void step(const World& w,Session& s,Command c,double time) {
    while(time>1e-7){s.advance(w,c,std::min(dt,time));time-=dt;}
}
void sword(const World& w,Session& s,V target,double hold) {
    Command c;c.rayOrigin=s.head();c.ray=unit(target-c.rayOrigin);c.hasRay=c.look=true;
    c.yaw=std::atan2(c.ray.x,c.ray.y);c.pitch=std::asin(c.ray.z);
    c.choose=0;c.book=Tool::Sword;c.press=true;s.advance(w,c,dt);
    c.choose=-1;c.press=false;step(w,s,c,hold);c.release=true;s.advance(w,c,dt);
    step(w,s,{},.52);
}
}
int main(){
    std::cout<<std::fixed<<std::setprecision(9)
        <<"scenario,serial,seconds,cue,id,element,x_m,y_m,z_m,dir_x,dir_y,dir_z,gain,noise,regular_file,regular_gain,regular_pitch,Legacy_file,Legacy_gain,Legacy_pitch\n";
    World w;build(w);
    // Tests/Play.cpp: single controlled approach. Preserve event serials on both swings.
    {
        Session s; Command c;c.order=Order::Enter;s.advance(w,c,dt);s.advance(w,c,dt);step(w,s,{},2.52);
        c.order=Order::Challenge;s.advance(w,c,dt);
        auto t=s.elapsed;auto mark=s.serial;
        sword(w,s,{0,4.,.8},.075);
        assert(count(s,Sound::Miss)==1 && count(s,Sound::Hit)==0 && s.sim.boar.hp==100);
        dump("release_far",s,t,mark);
        for(int i=0;i<240 && s.sim.boar.p.y>2.72 && s.sim.combatAge<3.7;i++)s.advance(w,{},dt);
        t=s.elapsed;mark=s.serial;
        sword(w,s,s.sim.boar.p+Z*.675,.033);
        assert(count(s,Sound::Hit)==1 && s.sim.boar.hp==73);
        dump("release_near",s,t,mark);
    }
    // A second pair changes only range. Prevent an intervening rush by using Recover in both fixtures.
    for(int near=0;near<2;++near){
        Session s;ready(s);s.sim.boar.phase=Phase::Recover;s.sim.boar.timer=1.8;
        s.sim.boar.p={0,near?1.8:8.,0};s.elapsed=1.;
        sword(w,s,{0,4.,.8},.075);
        assert(count(s,Sound::Miss)==1-near && count(s,Sound::Hit)==near && !count(s,Sound::Hurt));
        assert(count(s,Sound::Swipe)==1 && !count(s,Sound::Edge) && !count(s,Sound::Charge) && !count(s,Sound::Touch));
        dump(near?"fixed_near":"fixed_far",s,1.);
    }
    for(int near=0;near<2;++near){
        Session s;ready(s);s.sim.boar.phase=Phase::Approach;s.sim.boar.p={0,near?1.2:8.,0};
        Command c;c.gripped=c.physical=c.sweep=c.swingStart=true;
        c.sweepSpeed=4.;c.root={0,.22,.67};c.previousRoot={-.05,.22,.66};
        c.point={.09,1.22,.68};c.previousPoint={-.16,1.19,.63};
        s.advance(w,c,dt);
        assert(count(s,Sound::Swipe)==1 && count(s,Sound::Hit)==near);
        dump(near?"sweep_near":"sweep_far",s);
    }
    for(int guard=0;guard<3;guard++){
        Session s;ready(s);Command c;c.order=Order::Challenge;s.advance(w,c,dt);
        for(int i=0;i<300 && s.sim.boar.phase!=Phase::Tell;i++)s.advance(w,{},dt);
        assert(s.sim.boar.phase==Phase::Tell);double t=s.elapsed;
        if(guard==2)s.sim.health=3;
        c={};c.guard=guard!=0;step(w,s,c,1.27);
        assert(count(s,Sound::Rush)==1 && count(s,guard?Sound::Block:Sound::Hurt)==1);
        assert(s.sim.health==(guard==2?0:guard==1?97:77));
        if(guard==2)assert(count(s,Sound::Defeat)==1 && count(s,Sound::Hurt)==0);
        std::cerr<<"Guard="<<guard<<" received="<<s.lastArmourHit.received<<" blocked="<<s.lastArmourHit.blocked
                 <<" remaining="<<s.sim.health<<" defeated="<<count(s,Sound::Defeat)<<'\n';
        dump(guard==2?"guard_fatal":guard?"guard":"injury",s,t);
    }
    {
        Session s;ready(s);
        s.area(Element::Meteor,shrine,5.36,.82,Z,104);
        dump("meteor",s);
        std::cerr<<"Meteor generated="<<s.serial<<" stone="<<count(s,Sound::Stone)<<'\n';
    }
    {
        Session s;ready(s);
        s.emit(Sound::Alert,{0,1,0});for(int i=0;i<256;i++)s.emit(Sound::Stone,{1,4,0},.2,i);
        std::cerr<<"Injected burst generated="<<s.serial<<" retained="<<s.events.size()
                 <<" alert_retained="<<count(s,Sound::Alert)<<'\n';
    }
    // Isolated cue auditions on a 12-second time line. They never change game state.
    {
        Session s;ready(s);
        auto add=[&](double t,Sound cue,double gain,int id=-1,double side=0.){
            s.elapsed=t;s.emit(cue,{side,1.20,1.16},gain,id);
        };
        add(.24,Sound::Swipe,.68,-7,.44);
        add(1.40,Sound::Swipe,.76,-7,-.22);add(1.55,Sound::Hit,.91,27,-.28);
        add(2.52,Sound::Block,.76);add(3.04,Sound::Block,.68,0,.33);add(3.61,Sound::Block,.84,0,-.25);
        add(4.73,Sound::Hit,.77,13);add(5.03,Sound::Hit,.84,19);add(5.37,Sound::Hit,.98,27);
        add(6.24,Sound::Alert,.74,0,-.74);add(6.92,Sound::Rush,.86,0,-.22);add(7.24,Sound::Block,.80);
        add(8.42,Sound::Swipe,.65,-7);add(8.56,Sound::Edge,.72,0);
        add(9.24,Sound::Swipe,.71,-7);add(9.39,Sound::Edge,.76,0);
        add(10.24,Sound::Hurt,.75);add(10.58,Sound::Hurt,.83);add(10.94,Sound::Hurt,.94);
        dump("audition",s);
    }
    // Synthetic resource pressure on the shared event log, not a mixer benchmark.
    for(int n:{16,64,256,512}){
        Session s;ready(s);std::vector<double> samples;uint64_t heard=0,seen=0;
        for(int trial=0;trial<2100;trial++){
            const auto begin=std::chrono::steady_clock::now();
            for(int i=0;i<n;i++)s.emit(Sound::Stone,{1,4,0},.2,i);
            for(auto& e:s.events)if(e.serial>heard){heard=e.serial;++seen;}
            double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin).count();
            if(trial>=100)samples.push_back(us);
        }
        std::sort(samples.begin(),samples.end());
        std::cerr<<"Event log n="<<n<<" generated="<<s.serial<<" observed="<<seen
            <<" lost="<<s.serial-seen<<" p50_us="<<samples[999]<<" p95_us="<<samples[1899]
            <<" p99_us="<<samples[1979]<<'\n';
    }
}
