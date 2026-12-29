#pragma once
#include <algorithm>
#include <cmath>
namespace ain::afedit {
// The same angular function drives AF review views and the in-world joints.
// At rest every angle is exactly zero. The longest feather lags at takeoff.
struct WingMotion {
    // The travel signal is the only trigger. Reverse from the current
    // pose on cancellation or a second departure without snapping the tips.
    double phase=0.;
    double update(bool opening,double dt){
        if(!std::isfinite(dt) || dt<=0.)return phase;
        phase=std::clamp(phase+std::min(dt,1./12.)*(opening?1./.78:-1./1.05),0.,1.);
        return phase;
    }
    static double angle(int primary,int featherCount,double extension){
        if(primary<0 || primary>=featherCount || featherCount<2)return 0.;
        const double u=primary/double(featherCount-1);
        const double f=std::clamp((extension-u*.19)/(1.-u*.19),0.,1.);
        return (1.43-.17*u)*f*f*(3-2*f);
    }
};
}
