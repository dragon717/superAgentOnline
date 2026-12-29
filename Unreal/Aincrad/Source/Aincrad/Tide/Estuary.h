#pragma once
// This layer knows only metres, seconds and the first-floor terrain. There is
// no camera, audio mixer, replay logic or UE object in the encounter solver.
#include "Spatial/Space.h"
#include "Play/Water.h"
#include <cstdint>
#include <deque>
namespace ain::tide {
constexpr V east{1,0,0},north{0,1,0},up{0,0,1};
constexpr V site{218,-2829,0}; // Starfall Creek, above node 27
// The GM has two real banks, in the same metre-based stream as the player.
constexpr V approach{16.,-10.,0},overlook{23.,-21.,0};
constexpr V bellSite{19.,-9.,0},highBell{26.75,-19.45,0};
constexpr double dt=1./60.;
inline double sat(double x){return std::clamp(x,0.,1.);}
inline double smooth(double t){t=sat(t);return t*t*(3.-2.*t);}
inline V blend(V a,V b,double t){return a+(b-a)*t;}
inline V xy(V a){return {a.x,a.y,0};}
inline V perpendicular(V v){return {-v.y,v.x,0};}
inline double gap(V a,V b){return length(xy(a-b));}
inline V bearing(double a){return {std::cos(a),std::sin(a),0};}
inline double angleOf(V a){return std::atan2(a.y,a.x);}
inline double wrap(double a){return std::remainder(a,2*pi);}
inline V yawPitch(double yaw,double pitch){
    return V{std::sin(yaw)*std::cos(pitch),std::cos(yaw)*std::cos(pitch),std::sin(pitch)};
}
inline double hash01(int n){
    uint32_t z=uint32_t(n)+0x9e3779b9u;z=(z^(z>>16))*0x7feb352du;z=(z^(z>>15))*0x846ca68bu;
    return double(z^(z>>16))/4294967296.;
}
double bed(V p);
double water(V p);
double deck(V p);
enum class Mode { Walk, Brace, Attack, Recover, Recoil, Withdraw, Rest };
enum class Kind { Step, Splash, Settle, Lock, Stamp, Horn, Stone, Crack, Impact, Hit, Ring, Toss, Chime, Roll, Retreat, Finish };
enum class Outcome { Open, Crossing, Repelled };
enum class PropKind { Bell, Pillar, Post, Rock };
const char* label(Mode v);
const char* label(Kind v);
const char* label(Outcome v);
struct Order {
    V foot{approach},eye{approach.x,approach.y,eyeHeight};
    double yaw=0,pitch=0,health=100;
    bool ring=false,cast=false;
};
struct Event {Kind kind; int actor; V at; double time; double power; int other=-1;};
struct Limb {
    V sole{},from{},to{};
    double elapsed=0,span=0,last=-100,yaw=0,startYaw=0,targetYaw=0;
    bool airborne()const{return span>0.;}
};
struct Beast {
    int id=0;
    V p{},v{},axis{},lock{},intent{},knock{},prevHorn{},slam{},destination{};
    Mode mode=Mode::Walk;
    double yaw=0,turnRate=0,age=0,pace=0,health=100,cool=0,ground=0,flinch=0,shove=0,focus=0;
    bool committed=false,home=false;
    int aim=-1,leg=0,hitFlags=0,steps=0,blows=0,landed=0;
    std::array<Limb,4> feet{};
    bool carrier()const{return id==0;}
    double windTime()const{return carrier()?2.42:1.66;}
    double wind()const{return mode==Mode::Brace?sat(age/windTime()):mode==Mode::Attack?1.:0.;}
    double alert()const{return mode==Mode::Brace?smooth(age/.45):mode==Mode::Attack?1.:0.;}
    double radius()const{return carrier()?8.22:4.56;}
    double footRadius()const{return carrier()?2.96:1.93;}
    double height()const{return carrier()?9.25:5.8;}
    V side()const{return perpendicular(axis);}
    V local(double x,double y,double z)const{return p+axis*x+side()*y+up*z;}
    double lean()const;
    double exertion()const;
    V body(double t)const;
    V head(double t)const;
    double headPitch(double t)const;
    double tilt(double t)const;
    double bankAngle()const;
    V horn(double t,int edge)const;
    V joint(int i,double t)const;
};
struct Object {
    PropKind kind;
    V p,fall{};
    double radius=0,height=0,broke=-1;
    double integrity=1.;
    bool settled=false;
    bool intact()const{return broke<0;}
};
struct Print {
    V p{},dir{};
    double at=-1,r=0,depth=0;
    int owner=0;
    bool wet=false;
};
struct Ripple {
    V p{};double at=-1,energy=0;int type=0;
};
struct Rock {
    V from{},to{},p{}; double age=0,span=0;
};
struct Man {
    V p{},view{},reaction{};
    double yaw=0,pitch=.041,energy=100,ouch=-10;
    V eye()const{return view;}
    V sight()const{return yawPitch(yaw,pitch);}
    V right()const{return yawPitch(yaw+pi*.5,0);}
};
struct State {
    uint64_t tick=0;
    Man player;
    std::array<Beast,2> beasts{};
    std::vector<Object> objects;
    std::vector<Print> prints;
    std::vector<Ripple> rings;
    ain::water::Ripples swell;
    std::array<ain::water::Contact,8> wading{};
    std::array<ain::water::Contact,12> bodyWater{};
    std::array<bool,8> toeWet{};
    Rock pebble;
    V lure{};
    double lureUntil=-1,lastBell=-20,lastCast=-20,ringTime=-50,ending=-1,noiseAt=-1;
    int version=0,broken=0,lureIndex=-1;
    uint32_t brokenSpans=0;
    Outcome outcome=Outcome::Open;
    double time()const{return tick*dt;}
    double ground(V p)const;
    double stand(V p)const;
    double wave(const Beast& b)const;
    int nearestBell()const;
    bool nearBell()const{return nearestBell()>=0;}
    V landing()const;
    bool clear(V p)const;
};
struct Encounter {
    State s;std::vector<Event> events;
    std::deque<State> history;
    bool recordHistory=true;
    int maxHistory=600;
    Encounter(){reset();}
    void reset(double offset=0);
    void advance(const Order& order);
    bool reverse();
    void strike(V p,V direction,double range,double strength);
private:
    void event(Kind kind,int id,V p,double power=1.,int other=-1);
    void mark(V p,V dir,double radius,int actor,double power,bool deep);
    void ripple(V p,double power,int type);
    void shatter(int i,V from,int owner);
    void hurt(int id,Beast& b,double severity,V from);
    void decide(Beast& b);
    void legs(Beast& b);
    void place(Beast& b);
    void hitTest(Beast& b);
    void walker(const Order& order);
    void noise(V target,double seconds,int source);
    void solveSpace();
    void resolve();
};
}
