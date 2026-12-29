#pragma once
#include <algorithm>
#include <cmath>
namespace ain::afedit {
// The same angular function drives AF review views and the in-world joints.
// At rest every angle is exactly zero. The longest feather lags at takeoff.
struct WingMotion {
    static double angle(int primary,int featherCount,double extension){
        if(primary<0 || primary>=featherCount || featherCount<2)return 0.;
        const double u=primary/double(featherCount-1);
        const double f=std::clamp((extension-u*.19)/(1.-u*.19),0.,1.);
        return (1.43-.17*u)*f*f*(3-2*f);
    }
};
}
