#pragma once
#include "Estuary.h"
namespace ain::tide {
// Local gain staging. It never drops a simulation event or alters another
// encounter, the UI, the music bus or the user's volume.
struct CreekMix {
    double lastFoot[2]{-10.,-10.},lastBed=-10.,lastBreak=-10.,lastStone=-10.;
    double quietUntil=-10.,lastTime=-10.;
    uint64_t tick=0;
    static double attenuation(double distance){
        const double d=std::max(0.,distance-3.);
        return (1.-smooth((distance-60.)/38.))/(1.+.031*d);
    }
    double level(const Event& e,double distance,bool heavyFoot){
        if(e.time<lastTime)*this=CreekMix{};
        lastTime=e.time;
        const double far=attenuation(distance);
        if(far<=0.)return 0.;
        double gain=0.;
        switch(e.kind){
            case Kind::Step:
            case Kind::Splash:{
                // One body can plant several legs in a few ticks. Use the
                // leading contact per body, with a second shared water limit.
                if(heavyFoot)return 0.;
                const int who=std::clamp(e.actor,0,1);
                const bool wet=e.kind==Kind::Splash;
                if(e.time-lastFoot[who]<(wet?.66:.43) || e.time-lastBed<(wet?.40:.27))return 0.;
                lastFoot[who]=lastBed=e.time;
                gain=(wet?.29:.34)*std::clamp(e.power,.40,1.);
                if(e.time<quietUntil)gain*=.36;
                break;
            }
            case Kind::Crack:
                if(e.time-lastBreak<.32)return 0.;
                lastBreak=e.time;gain=e.time<quietUntil?.21:.34;break;
            case Kind::Stone:
                if(e.time-lastStone<.28)return 0.;
                lastStone=e.time;gain=.30;break;
            case Kind::Settle:gain=.20;break;
            case Kind::Lock:gain=.54;break;
            case Kind::Horn:gain=.38;break;
            case Kind::Stamp:gain=.43;break;
            case Kind::Impact:gain=.49;break;
            case Kind::Toss:gain=.23;break;
            case Kind::Ring:gain=.50;break;
            case Kind::Chime:gain=.34;break;
            case Kind::Retreat:gain=.20;break;
            case Kind::Finish:gain=.33;break;
            case Kind::Hit:gain=.50;break;
            case Kind::Roll:gain=.23;break;
        }
        // Leave headroom for a nearby strike while keeping the lock audible.
        const double trim=(e.kind==Kind::Splash || e.kind==Kind::Step)?1.15:1.42;
        return std::min(.66,gain*trim)*far;
    }
    bool begin(const State& state,const std::vector<Event>& events){
        if(state.tick<=tick)*this=CreekMix{};
        tick=state.tick;
        bool stamp=false;
        for(const auto& e:events){
            if(e.kind==Kind::Stamp)stamp=true;
            if(e.kind==Kind::Lock || e.kind==Kind::Stamp || e.kind==Kind::Horn ||
               e.kind==Kind::Impact || e.kind==Kind::Hit || e.kind==Kind::Ring)
                quietUntil=std::max(quietUntil,e.time+.48);
        }
        return stamp;
    }
};
}
