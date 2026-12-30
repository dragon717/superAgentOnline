#pragma once
#include "AssetScope.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace af::animal {
// Shared C++17 kernel. Distances and sampling stations are in metres,
// with the origin between the feet, forward Y and vertical Z.
struct Rib { double y,width,top,bottom; };

template<size_t N>
struct Profile {
    static_assert(N>=2);
    std::array<Rib,N> sections;
    bool valid() const {
        for(size_t i=0;i<N;i++){
            const auto& v=sections[i];
            if(!(std::isfinite(v.y) && std::isfinite(v.top) && std::isfinite(v.bottom) &&
                v.width>0 && std::isfinite(v.width) && v.top>v.bottom &&
                (!i || sections[i-1].y<v.y)))return false;
        }
        return true;
    }
    Rib sample(double y)const {
        size_t j=0;
        while(j<N-2 && y>sections[j+1].y)++j;
        const Rib a=sections[j?j-1:0], b=sections[j], c=sections[j+1], d=sections[std::min(N-1,j+2)];
        const double t=std::clamp((y-b.y)/(c.y-b.y),0.,1.);
        auto blend=[&](double A,double B,double C,double D){
            const double u=(C-A)*(c.y-b.y)/(c.y-a.y),v=(D-B)*(c.y-b.y)/(d.y-b.y);
            return B+t*(u+t*(3*(C-B)-2*u-v+t*(2*(B-C)+u+v)));
        };
        return {y,blend(a.width,b.width,c.width,d.width),blend(a.top,b.top,c.top,d.top),blend(a.bottom,b.bottom,c.bottom,d.bottom)};
    }
};

// Forward-facing socket and curved tusk coordinates use the same ordered
// cross sections as the skin. Values below are evaluated in rest metres.
struct Snout {
    double eyeY,eyeRise,eyeYaw,muzzleY,discZ,width,height,tipY,tipZ,rootY,rootZ,bend,rise;
    double eyePitch=.12,bridgeProjection=0.,socketDepth=0.;
    constexpr bool valid()const {
        return eyeRise>.0&&eyeRise<.99&&eyeYaw>.16&&eyeYaw<1.56&&
               eyePitch> -1.3&&eyePitch<1.3&&bridgeProjection>=0.&&bridgeProjection<muzzleY-eyeY&&
               socketDepth>=0.&&socketDepth<width&&
               eyeY<rootY&&rootY<muzzleY&&width>.01&&height>.005&&height<width&&
               tipY<eyeY&&tipZ>discZ&&rootZ<tipZ&&rise>0.&&bend>0.;
    }
    // The two eyes, follicles and cut traces share a single angular
    // coordinate on the hide. The upper meridian is pi/2.
    double eyeArc(int side)const{return 1.5707963267948966-side*std::acos(eyeRise);}
    double eyeOffset(double phi)const{
        return std::abs(std::remainder(phi-1.5707963267948966,6.283185307179586))-std::acos(eyeRise);
    }
    double eyeX(Rib r)const {
        return r.width*std::sqrt(std::max(0.,1.-eyeRise*eyeRise))*(1.-.086*eyeRise);
    }
    double eyeZ(Rib r)const{return .5*(r.top+r.bottom+eyeRise*(r.top-r.bottom));}
};
struct Leg {
    double hipX,hipY,hipZ,footX,footY,upper,lower,pastern,hoof;
    bool valid() const {
        return std::isfinite(hipX+hipY+hipZ+footX+footY+upper+lower+pastern+hoof) &&
               std::min({hipX,hipZ,footX,upper,lower,pastern,hoof})>0;
    }
};
enum class Pace : unsigned char { Stand, Walk, Trot, Bound };
struct Cycle {
    double span,frontDuty,rearDuty,frontLift,rearLift;
    std::array<double,4> delay; // rear left, rear right, front left, front right
    double duty(bool front)const {return front?frontDuty:rearDuty;}
    bool valid()const{
        if(!(span>0. && std::isfinite(span) && frontDuty>0 && frontDuty<1 && rearDuty>0 && rearDuty<1 &&
             std::isfinite(frontLift+rearLift) && frontLift>=0 && rearLift>=0))return false;
        for(double onset:delay)if(!(onset>=0 && onset<1))return false;
        return true;
    }
};
struct Step {
    double phase,swing,reach,lift,load;
    bool planted;
};
struct Supports {
    Leg fore,hind;
    std::array<Cycle,3> gait;
    bool valid()const{
        if(!fore.valid()||!hind.valid()||fore.hipY<=hind.hipY)return false;
        for(const Cycle& c:gait)if(!c.valid())return false;
        return true;
    }
    const Leg& leg(bool front)const{return front?fore:hind;}
    const Cycle& stride(Pace pace)const{return gait[pace==Pace::Bound?2:pace==Pace::Trot?1:0];}
    Step step(Pace pace,bool front,int side,double distance)const {
        constexpr double pi=3.14159265358979323846;
        const Cycle& timing=stride(pace);
        const double duty=timing.duty(front);
        const bool moving=pace!=Pace::Stand;
        const double lag=moving?timing.delay[(front?2:0)+(side>0?1:0)]:0.;
        const double phase=distance/timing.span+lag,t=phase-std::floor(phase);
        const double s=std::clamp((t-duty)/(1.-duty),0.,1.);
        // At support the local contact moves exactly opposite to the body.
        // The swing has matching endpoint derivatives at takeoff and landing.
        const double swingEase=s*s*(3.-2.*s);
        const double reach=moving?timing.span*(duty*.5-t+swingEase):0.;
        const double lift=moving?std::pow(std::sin(s*pi),1.74)*(front?timing.frontLift:timing.rearLift):0.;
        const double load=moving?std::pow(std::sin(pi*std::clamp(t/duty,0.,1.)),1.47):.61;
        return {t,s,reach,lift,load,!moving || t<duty};
    }
};
}
