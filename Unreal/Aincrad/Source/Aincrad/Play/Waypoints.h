#pragma once
#include "Play.h"
namespace ain::play::waypoint {
// Absolute metres in the first floor's coordinate system. The arrival disk
// and the statue have separate centres. Ground heights come from the actual
// walkable triangles. They are checked again against the player's live world.
enum Place { Field,Square,Guild,Market,Bridge,Lake,Tower,Stair,Creek,HighBank,Forest,Cliff,Meadow,Falls,Count };
struct Site {
    V landing;
    double offsetX,offsetY,offsetZ;
    V statue()const{return landing+V{offsetX,offsetY,offsetZ};}
};
inline constexpr std::array<Site,Count> sites={{
    {{-91.75,-4336.25,9.40},-4.525,-4.525,0}, {{0,-4796.8,0},5.321,3.556,.001},
    {{0,-4667,0},-6.277,-1.249,0}, {{66,-4772,0},-1.249,6.277,0},
    {{157,-2820,7.85},-2.667,3.991,-.147}, {{254,-2632,2.72},-5.913,-2.449,.248},
    {{0,4836,0},-5.321,3.556,0}, {{0,stairEnd,levelRise},4.525,4.525,0},
    {{234,-2839,4.08},3.556,5.321,-1.315}, {{241,-2850,11.01},-11.087,-4.592,.106},
    {{196,-3282,5.70},0,6.4,.599}, {{-280.22,470.92,33.83},3.061,7.391,.401},
    {{422,2310,29.35},-4.435,1.837,-.005}, {{-50,-2880,8.36},3.556,-5.321,.129}
}};
inline bool valid(int id){return id>=0 && id<Count;}
inline int nearest(V at,bool recovery=false){
    int index=Field;
    double best=1.e20;
    for(int i=0;i<Count;i++){
        if(recovery && (i==Bridge || i==Creek))continue;
        const double distance=length(sites[i].landing-at);
        if(distance<best){best=distance;index=i;}
    }
    return index;
}
constexpr int Directory=209,Rescue=210,First=211,Fly=First+Count,Alert=Fly+1,Dismiss=Alert+1;
constexpr int Sidebar=Dismiss+1,People=Sidebar+1,Marker=People+1,LastMarker=Marker+10;
inline constexpr bool marker(int id){return id>=Marker && id<=LastMarker;}
inline constexpr bool button(int id){return (id>=Directory && id<=Dismiss) || id==People || marker(id);}
inline constexpr bool side(int id){
    return id==35 || id==People || marker(id) || id==Directory || (id>=First && id<=Fly);
}
inline constexpr bool mapControl(int id){return id==Sidebar || side(id);}

// Keep this independent of simulation time. A real stall is reported on the
// first responsive frame. Waiting, a single hitch and tracking loss are distinct.
struct Trouble {
    enum Reason : int { None,Blocked,Slow,Stalled };
    double prior=-1,blocked=0,slow=0,cooldown=0,shownUntil=0;
    int reason=None;
    void dismiss(double now){
        reason=None;slow=blocked=0;cooldown=now+30.;shownUntil=0;
    }
    void tick(double now,bool playing,double wish,double actual){
        const double dt=now-prior;
        const bool first=prior<0;prior=now;
        if(!playing || first || !std::isfinite(dt) || dt<=0.){
            blocked=slow=0;reason=None;return;
        }
        if(reason && now>=shownUntil)dismiss(now);
        if(reason || now<cooldown)return;
        blocked=wish>.002 && actual<wish*.11?blocked+std::min(.10,dt):0.;
        slow=std::clamp(slow+(dt>.046?dt:-dt*1.6),0.,3.);
        if(dt>.85)reason=Stalled;
        else if(blocked>=1.35)reason=Blocked;
        else if(slow>=2.4)reason=Slow;
        if(reason)shownUntil=now+12.;
    }
};
}
