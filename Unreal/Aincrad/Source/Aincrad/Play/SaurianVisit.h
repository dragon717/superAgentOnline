#pragma once
#include "Play.h"
#include "../../../Plugins/AetherForge/CoreLib/include/af/Reconstruction.h"

// A non-hostile visitor uses the clear outer arches of the training field.
// It owns no trial, quest or reward. All times live in Sim and rewind with it.
namespace ain::play::visitor {
constexpr af::reconstruction::Timeline clock{};
constexpr V gate{4.26,16.25,0.};
constexpr double journey=6.12,returnDelay=ResidentBody::respawnDelay-clock.duration;
inline af::reconstruction::Frame frame(const Sim& sim){
    return af::reconstruction::Frame::sample(sim.visitor.age,clock);
}
inline V spawn(int side){return {gate.x*side,gate.y,gate.z};}
inline V foot(const SaurianState& v){return spawn(v.side)-Y*v.distance;}
inline bool live(const SaurianState& v){return v.side && v.health>0. && v.age>=clock.duration;}
inline bool clear(const Session& s,const World& world,V p){
    if(length(flat(p-s.feet()))<.95 || length(flat(p-s.sim.boar.p))<1.32)return false;
    V q=p+origin;
    return s.permitted(p) && groundFoot(world,q) && std::abs(q.z-origin.z-p.z)<.057;
}
inline void advance(Session& s,const World& world,double dt){
    if(!(s.visitorSpeed>0.)||!s.canPlay())return;
    auto& v=s.sim.visitor;
    const auto playerAt=s.feet();
    if(v.side && length(playerAt-spawn(v.side))>34.){v={};return;}
    if(!v.side){
        // Wait until the nearby collision pages are resident. The second
        // gate is only used when the first approach has fallen masonry.
        for(int side:{1,-1}){
            const auto start=spawn(side);
            if(length(playerAt-start)>8.95)continue;
            bool safe=true;
            for(int k=0;k<=12;k++)if(!clear(s,world,start-Y*(journey*k/12.))){safe=false;break;}
            if(safe){v.side=side;break;}
        }
        if(!v.side)return;
    }
    if(v.age<0.&&!clear(s,world,spawn(v.side)))return;
    v.age+=dt;
    if(v.age+1.e-8>=clock.duration && v.health<=0.){
        v.health=100.;
        s.emit(Sound::Restore,foot(v)+Z*1.1,.32,-211);
    }
    if(v.age<=clock.enter*clock.duration || v.distance>=journey)return;
    const double speed=s.visitorSpeed;
    const auto from=foot(v);
    const double left=journey-v.distance;
    // Brake before reaching a loose obstacle. Resume the same gait phase
    // once the lane opens. Maintaining distance avoids skating in place.
    const double range=std::min(.42,left);
    const bool blocked=!clear(s,world,from-Y*range);
    const double target=blocked?0.:std::min(speed,std::sqrt(2.*5.4*left));
    v.speed+=std::clamp(target-v.speed,-6.*dt,6.*dt);
    const double travel=std::min(left,v.speed*dt);
    if(travel>0.&&!clear(s,world,from-Y*travel)){v.speed=0.;return;}
    v.distance+=travel;
    if(v.distance>=journey-1.e-7){v.distance=journey;v.speed=0.;}
}
inline bool hit(Session& s,V at,double radius,double amount,Element e){
    auto& v=s.sim.visitor;
    if(!live(v)||amount<=0.)return false;
    const auto q=foot(v);
    if(length(at-closest(at,q+Z*.22,q+Z*1.74))>radius+.30)return false;
    v.health=std::max(0.,v.health-amount);
    if(v.health>0.)s.emit(Sound::Hurt,q+Z*1.,.43,-211,e);
    else{
        s.emit(Sound::Split,q+Z*1.,.57,-211,e);
        v.age=-returnDelay;v.distance=0.;v.speed=0.;
    }
    return true;
}
} // namespace ain::play::visitor
