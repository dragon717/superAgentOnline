#pragma once
#include "SpatialSettings.h"
#include "Storm.h"

namespace ain::play::environment {
// World metres, X east, Y north. Wind bearing is the direction of travel,
// clockwise from north. The same vector is converted to UE space only once.
struct Wind {
    V direction{};
    double speed=0.,phase=0.;
};
inline Wind sample(const SpatialSettings& p,const Sim& sim,V point={}){
    const double theta=p.windBearing*pi/180.;
    const V wind=heading(theta)*p.windSpeed;
    V flow=wind;
    if(sim.weather.active && p.windSpeed>0.){
        const auto& weather=sim.weather;
        const double weight=smooth((25.-length(flat(point-weather.eye)))/11.);
        flow=wind*(1.+.75*weather.shade()*weight)+
             storm::windAt(weather,point)*std::min(1.,p.windSpeed/3.5);
    }
    const auto speed=length(flow);
    return {speed>.00001?flow/speed:heading(theta),std::min(24.,speed),sim.now};
}
inline double pulse(const Wind& w,const SpatialSettings& p,V point){
    return std::max(.12,1.+p.gust*std::sin(w.phase*(2.*pi/p.gustPeriod)-dot(point,w.direction)*.099));
}
inline double force(const Wind& w,const SpatialSettings& p,V point,double exposed){
    return std::min(2.9,w.speed/3.5)*pulse(w,p,point)*(1.-.88*p.shelter*(1.-sat(exposed)));
}
inline double keyFactor(const SpatialSettings& p){return p.keyGain*std::exp2(.5*p.balance);}
inline double skyFactor(const SpatialSettings& p){return p.skyGain*std::exp2(-.5*p.balance);}
}
