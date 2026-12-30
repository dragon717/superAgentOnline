#pragma once
#include "ResidentMarks.h"
#include "Storm.h"

namespace ain::play::airflow {
// Metres and seconds on the game clock. This is the flow past a stationary
// observer. Each physical solver accounts for the motion of its own anchors.
constexpr double tail=1.5;
inline V grounded(const Session& session,V target){
    const auto water=session.surfaceAt(target);
    target.z=session.itemFloor(target);
    if(water.wet())target.z=std::max(target.z,water.z);
    return target;
}
inline double reach(double charge){return 4.9+5.7*smooth(charge/.85);}
inline double ring(double age){return (3.+62.*age)*Singularity::scale;}
inline V funnelAxis(V root,double t,double height){
    return root+Z*(16.7*height)+V{1.35*std::sin(.95*t+3.*height),
        .83*std::cos(t+4.*height),0}*height;
}
inline V funnel(V point,V center,double charge,double age){
    if(charge<=0.||age>=tail)return {};
    const double h=sat((point.z-center.z)/16.7);
    const V toward=flat(funnelAxis(center,charge+age,h)-point);
    const double d=length(toward);
    const double radius=reach(charge);
    if(d>=radius)return {};
    const V radial=toward/std::max(.39,d);
    // Match the pull, circulation and vertical flow of the moving debris.
    // Air near the axis rises even when the horizontal directions cancel.
    const double growth=.15+.85*smooth(charge/.85);
    const double fall=1.-smooth(age/tail);
    const double strength=growth*fall*(1.-smooth(d/radius));
    const V swirl=cross(radial,Z);
    return (radial*10.8+swirl*20.52+Z*(11.8+6.1*(1.-smooth(d/2.1))))*strength;
}
inline V singularity(V point,const Singularity& source){
    if(source.held<.001)return {};
    const V toward=source.center-point;
    const double distance=length(toward);
    const double age=source.age-Singularity::collapse;
    if(age<0.){
        if(distance>=10.6)return {};
        const double closing=smooth(source.age/Singularity::collapse);
        const double force=(.25+.75*source.power())*smooth(source.held/.18)*
                           (1.-smooth((distance-.5)/10.1));
        const V axis=toward/std::max(.14,distance);
        return (axis*(20.+10.*closing)+cross(axis,Z)*(8.8*(1.-closing)))*force;
    }
    if(age>=Singularity::wave||distance>ring(Singularity::wave))return {};
    const double arrives=std::max(0.,(distance-ring(0.))/(62.*Singularity::scale));
    const double t=age-arrives;
    if(t<-.041||t>.46)return {};
    const double pressure=smooth((t+.041)/.076)*(1.-smooth((t-.03)/.43));
    const double fade=(1.-smooth(age/Singularity::wave))/(1.+distance*.062);
    return unit(-toward+Z*.34)*((17.+19.*source.power())*pressure*fade);
}
inline void release(Sim& sim,V center,double charge){
    sim.wind.pulses.push_back({Element::Tornado,center,{},sim.now,reach(charge),charge,tail});
}
inline void impact(Sim& sim,Element element,V at,double radius,double power,V direction,int trigger){
    // The singularity already carries its own expanding wave. Only put
    // independent pressure fronts into the short-lived list.
    if(element==Element::Gust)
        sim.wind.pulses.push_back({element,at,unit(direction),sim.now,radius+3.6,12.+15.*sat(power),.72});
    else if(element==Element::Meteor)
        sim.wind.pulses.push_back({element,at,{},sim.now,radius+4.2,17.+13.*sat(power),.89});
    else if(element==Element::Fire&&trigger!=100)
        sim.wind.pulses.push_back({element,at,{},sim.now,radius+1.85,6.+8.*sat(power),.47});
}
inline V pulse(V point,const AirPulse& wave,double now){
    const double age=now-wave.born;
    if(age<0.||age>=wave.duration)return {};
    if(wave.element==Element::Tornado)return funnel(point,wave.origin,wave.strength,age);
    const V out=point-wave.origin;
    const double distance=length(out);
    if(distance>=wave.radius)return {};
    const double t=age/wave.duration-.38*distance/wave.radius;
    if(t<0.)return {};
    const double force=smooth(t/.094)*(1.-smooth((t-.12)/.50))*(1.-smooth(distance/wave.radius));
    const V direction=wave.element==Element::Gust?
        unit(wave.direction+Z*.16+unit(out)*.18):unit(out+Z*.45);
    return direction*(wave.strength*force);
}
inline V local(const Sim& sim,V point){
    const auto& air=sim.wind;
    V flow=funnel(point,air.funnel,air.charge,0.);
    if(air.inward)flow=flow+singularity(point,sim.heldWell);
    for(const auto& source:sim.wells)flow=flow+singularity(point,source);
    for(const auto& wave:air.pulses)flow=flow+pulse(point,wave,sim.now);
    return clampLength(flow,36.);
}
inline V at(const Sim& sim,V point){
    const auto& sky=sim.weather;
    return clampLength(local(sim,point)+sky.cloudDirection*(sky.shade()*4.1)+storm::windAt(sky,point),36.);
}
inline void respond(WindLoad& load,V air,double dt){
    load.air=air;
    const double speed=length(air);
    const V aim=unit(air)*smooth((speed-3.)/15.);
    // Exact critically damped response. A sudden push bends the torso
    // faster than a person can settle back to a relaxed working posture.
    const double k=dot(aim,aim)>dot(load.lean,load.lean)?23.:9.;
    const V error=load.lean-aim,change=load.rate+error*k;
    const double decay=std::exp(-k*dt);
    load.lean=aim+(error+change*dt)*decay;
    load.rate=(load.rate-change*(k*dt))*decay;
    if(speed<3.&&dot(load.lean,load.lean)<1.e-10&&dot(load.rate,load.rate)<1.e-8){
        load.lean={};load.rate={};
    }
}
inline void advance(Session& session,double dt){
    auto& sim=session.sim;
    auto& pulses=sim.wind.pulses;
    pulses.erase(std::remove_if(pulses.begin(),pulses.end(),[&](const AirPulse& pulse){
        return sim.now-pulse.born>=pulse.duration;
    }),pulses.end());
    const bool calm=!sim.weather.active&&!sim.wind.inward&&sim.wind.charge<=0.&&
                    sim.wells.empty()&&pulses.empty();
    for(int k=0;k<int(sim.residents.size());k++){
        auto& body=sim.residents[k];
        if(body.dead()){body.wind={};continue;}
        if(calm&&!body.wind.active()){body.wind={};continue;}
        const V chest=people::town::mark(session,k)+Z*1.22;
        respond(body.wind,calm?V{}:at(sim,chest),dt);
    }
}
} // namespace ain::play::airflow
