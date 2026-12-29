#pragma once
#include "../Spatial/Space.h"
#include <cmath>
#include <cstdint>

namespace ain::water {
// Metres in the same local frame as the touching body. The renderer translates
// creek events to field metres exactly once. No gain or camera data here.
inline constexpr double wadeLimit=1.12;
enum class Cause : uint8_t { Hand, Blade, Person, Boar, Fruit, Timber, Stone, Magic, Step, Stomp, Body, Rain };
struct Surface {
    double z=-1.e6,depth=0.;
    V stream{};
    bool wet()const{return depth>.002;}
    bool falling()const{return stream.z<-.05;}
    double immersion(double centre,double half,double rise=0.)const{
        if(!wet() || (falling() && centre+half<z-depth))return 0.;
        return std::clamp((z+rise-centre+half)/std::max(.001,2.*half),0.,1.);
    }
};
struct Pulse {
    V at{},axis{};
    double born=0.,radius=0.,lift=0.,speed=0.,spray=0.,life=0.;
    Cause cause=Cause::Hand;
    uint32_t seed=0;
    V stream{};
    bool massive()const{return cause==Cause::Stomp || cause==Cause::Step || cause==Cause::Body;}
};
struct Contact {
    V point{};
    double clock=-1.,last=-100.;
    bool immersed=false;
};
struct Ripples {
    std::vector<Pulse> active;
    uint32_t sequence=0;
    void age(double t);
    void strike(V p,Surface water,V velocity,double radius,double load,Cause kind,double t);
    // point is the lowest contacting point. Idle immersion does not make new waves.
    bool track(Contact& state,V point,Surface water,double radius,double load,Cause kind,double t,double maxSpeed=45.);
};
// Local water query for the first floor. Rigid objects and hands share this datum.
Surface level(V local);
double floorAt(V local);
double height(const Pulse& wave,double distance,double age);
struct Flow {
    double rise=0.;
    V velocity{};
};
Flow response(V point,const Ripples& pulses,double time);
struct Texel {uint8_t b,g,r,a;};
struct Map {
    static constexpr int side=192;
    static constexpr double diameter=112.,detail=8.;
    std::vector<Texel> pixels;
    V centre{};
    struct Point {float z,foam;};
    std::vector<Point> buffer;
    // The upper tile carries the metre-scale surface; the lower one resolves
    // fingertips. Both are read in world space by the two eye views.
    bool build(V eye,const Ripples& field,double fieldTime,
               const Ripples* creek=nullptr,double creekTime=0.,V offset={});
};
}
