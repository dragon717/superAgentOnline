#include "Estuary.h"
#include "TideRig.h"
#include "Spatial/Geography.h"

namespace ain::tide {
namespace {
struct Sample { double z,h; };
Sample raw(V p){
    const auto q=p+site;
    const auto r=land::riverQuery(q.x,q.y);
    const double floor=land::field(q.x,q.y);
    const double wet=r.dist<=r.halfWidth+2.65 && !r.isWaterfall?
        land::streamHeight(r.waterZ,r.dist/(r.halfWidth+2.65)):(land::lakeShape(q.x,q.y)<1.05?3.:-500.);
    return {floor,wet};
}
// Cache the high frequency gameplay queries on a half metre lattice. Far
// silhouettes use the very same height function without the cache.
struct Shoal {
    static constexpr int nx=385,ny=289;
    std::vector<Sample> a=std::vector<Sample>(nx*ny);
    std::vector<uint8_t> ready=std::vector<uint8_t>(nx*ny);
    void ensure(int i){
        if(ready[i])return;
        a[i]=raw({(i%nx)*.5-96.,(i/nx)*.5-72.,0});ready[i]=1;
    }
    Sample at(V p){
        const double u=(p.x+96.)*2,v=(p.y+72.)*2;
        if(u<0||u>=nx-1||v<0||v>=ny-1)return raw(p);
        const int x=int(u),y=int(v);const double dx=u-x,dy=v-y;int i=y*nx+x;
        ensure(i);ensure(i+1);ensure(i+nx);ensure(i+nx+1);
        auto mix=[&](double Sample::*k){
            return ((a[i].*k)*(1-dx)+(a[i+1].*k)*dx)*(1-dy)+((a[i+nx].*k)*(1-dx)+(a[i+nx+1].*k)*dx)*dy;
        };
        return {mix(&Sample::z),mix(&Sample::h)};
    }
};
Sample sample(V p){static thread_local Shoal field;return field.at(p);}
double clampStep(double v,double amount){return std::clamp(v,-amount,amount);}
V clampLen(V v,double n){const double l=length(v);return l>n?v*(n/l):v;}
V nearest(V p,V a,V b){
    V d=b-a;return a+d*sat(dot(p-a,d)/std::max(1.e-10,dot(d,d)));
}
V footGoal(const Beast& b,int id){
    const auto& point=rig::leg[b.id][id][3];
    return xy(b.local(point.x,point.y,0));
}
void change(Beast& b,Mode m){
    b.mode=m;b.age=0;
    if(m!=Mode::Attack && m!=Mode::Brace)b.committed=false;
}
}
const char* label(Mode v){
    static constexpr const char* names[]={"walk","brace","attack","recover","recoil","withdraw","rest"};
    return names[int(v)];
}
const char* label(Kind v){
    static constexpr const char* names[]={"step","splash","prepare","lock","stamp","horn","stone","break","clash","hurt","bell","throw","chime","dodge","retreat","finish"};
    return names[int(v)];
}
const char* label(Outcome v){return v==Outcome::Open?"contested":v==Outcome::Crossing?"crossed":"repelled";}
double bed(V p){return sample(p).z;}
double water(V p){return sample(p).h;}
double deck(V p){
    const auto w=site+p;
    if(std::abs(w.x-land::bridgeCenterX)>land::bridgeHalfW||std::abs(w.y-land::bridgeCenterY)>land::bridgeHalfSpan)return -500.;
    return land::bridgeDeckZ(w.y)+.06;
}
double State::ground(V p)const{
    double depth=0.;
    for(auto& d:prints){
        if(std::abs(d.p.x-p.x)>d.r||std::abs(d.p.y-p.y)>d.r)continue;
        const double u=gap(p,d.p)/d.r;
        if(u<1)depth=std::max(depth,d.depth*(1-smooth(u)));
    }
    return bed(p)-depth;
}
double State::stand(V p)const{
    return std::max(ground(p),land::bridgeSupport(p.x+site.x,p.y+site.y,brokenSpans));
}
double State::wave(const Beast& b)const{
    return b.carrier() && b.mode==Mode::Attack?std::min(21.5,1.92+21.2*b.age):0.;
}
int State::nearestBell()const{
    if(outcome!=Outcome::Open)return -1;
    double best=4.8;int index=-1;
    for(size_t i=0;i<objects.size();++i){
        const auto& o=objects[i];
        if(o.kind!=PropKind::Bell || !o.intact())continue;
        const double d=length(player.p-o.p);
        if(d<best){best=d;index=int(i);}
    }
    return index;
}
bool State::clear(V p)const{
    for(const auto& b:beasts){
        for(const auto& foot:b.feet)if(std::abs(foot.sole.z-p.z)<1.80 &&
            gap(p,foot.sole)<b.footRadius()+.28)return false;
        const auto h=b.head(time());
        if(h.z-p.z<(b.carrier()?4.77:3.67) && gap(p,h)<(b.carrier()?3.65:2.83))return false;
    }
    for(const auto& o:objects){
        if(o.intact()){
            if(gap(p,o.p)<o.radius+.29)return false;
        }else if(o.kind==PropKind::Pillar || o.kind==PropKind::Post){
            // Fallen timber and stone stay in the walkable space.
            const V foot=xy(o.p),top=foot+o.fall*o.height*.88;
            if(gap(p,nearest(xy(p),foot,top))<o.radius*.74+.28)return false;
        }
    }
    return true;
}
V State::landing()const{
    const V eye=player.eye(),dir=player.sight();
    V last=eye;
    for(double u=.6;u<=46.;u+=.31){
        V p=eye+dir*u-up*(.0035*u*u);
        const double g=std::max(stand(p),water(p));
        p.z=std::max(p.z,g);
        last=p;
        if(p.z<=g+.002)break;
    }
    last.z=std::max(stand(last),water(last))+.11;
    return last;
}
double Beast::lean()const{
    if(mode==Mode::Brace)return smooth(age/(windTime()*.78));
    if(mode==Mode::Attack)return carrier()?(1-smooth(age/.31)):1.;
    if((mode==Mode::Recover||mode==Mode::Recoil)&&!carrier())return 1.-smooth(age/.86);
    return 0.;
}
double Beast::exertion()const{
    if(mode==Mode::Attack)return carrier()?std::sin(pi*sat(age/.52)):smooth(age/.32);
    if((mode==Mode::Recover||mode==Mode::Recoil)&&!carrier())return 1-smooth(age/.58);
    return 0.;
}
V Beast::body(double t)const{
    const double gait=sat(length(v)/(carrier()?3.2:5.));
    const double bob=(.11+.082*gait)*std::sin(t*(carrier()?1.58:2.12)+id*1.8)+.19*gait*std::sin(pace*(carrier()?1.13:1.44));
    const double raise=carrier()?1.08*lean()-.66*exertion():-.72*lean();
    const double rock=carrier()?-1.02*lean()+.46*exertion():-.51*lean()+.62*exertion();
    return p+up*(height()+raise+bob-.35*flinch)+axis*(rock-.62*flinch)+side()*(.22*gait*std::sin(.62*pace)+(carrier()?(leg==0?-1.:1.)*.64*lean():0.));
}
double Beast::tilt(double t)const{
    return .012*std::sin(t*1.36)+.011*std::sin(.71*pace)+(carrier()?.061*lean()-.057*exertion():-.07*lean());
}
double Beast::bankAngle()const{
    return .023*std::sin(pace*.53)+(carrier()?(leg==0?1.:-1.)*.063*lean():0.);
}
double Beast::headPitch(double t)const{
    return .022*std::sin(t*1.68)+(carrier()?.155*lean()-.21*exertion():-(aim==0?.207:.478)*lean()+(aim==0?.222:.06)*exertion())+.17*flinch;
}
V Beast::head(double t)const{
    const auto anchor=rig::skull[id];
    const double lift=carrier()?.98*lean()-1.45*exertion():-(aim==0?.77:2.45)*lean()+.18*exertion();
    V pos=body(t)+axis*anchor.x+side()*(std::sin(t*1.21+id)*.21)+
         up*(anchor.z-height()+lift+.36*flinch+.14*std::sin(t*1.47));
    // Ground sample under the ACTUAL tip. Do not float a charge high above a
    // downhill target or drive the sweeping chin under a rising bank.
    if(!carrier()){
        const V delta=rig::hornTip[id]-anchor;const double a=headPitch(t);
        const double sinA=std::sin(a),cosA=std::cos(a);
        V tip=pos+axis*(delta.x*cosA-delta.z*sinA)+up*(delta.z*cosA+delta.x*sinA);
        const double low=bed(tip)+.87;
        pos.z+=std::max(0.,low-tip.z);
    }
    return pos;
}
V Beast::horn(double t,int edge)const{
    const V delta=rig::hornTip[id]-rig::skull[id];const double a=headPitch(t);
    return head(t)+axis*(delta.x*std::cos(a)-delta.z*std::sin(a))+side()*(std::abs(delta.y)*edge)+
        up*(delta.x*std::sin(a)+delta.z*std::cos(a));
}
V Beast::joint(int i,double t)const{
    const V j=rig::leg[id][i][0];const double a=tilt(t),r=bankAngle();
    V dx=axis*std::cos(a)+up*std::sin(a),dz=up*std::cos(a)-axis*std::sin(a);
    return body(t)+dx*j.x+(side()*std::cos(r)+dz*std::sin(r))*j.y+
            (dz*std::cos(r)-side()*std::sin(r))*(j.z-height());
}
void Encounter::event(Kind k,int id,V p,double power,int other){
    events.push_back({k,id,p,s.time(),power,other});
}
void Encounter::reset(double offset){
    history.clear();events.clear();s=State{};
    auto object=[&](PropKind kind,double x,double y,double rad,double h){
        V p{x,y,0};p.z=bed(p);s.objects.push_back({kind,p,{},rad,h,-1});
    };
    object(PropKind::Bell,bellSite.x,bellSite.y,.69,3.45);
    object(PropKind::Bell,highBell.x,highBell.y,.69,3.45);
    // Only the bell and breakable crossing markers belong to the encounter.
    // Terrain, the bridge, vegetation and water come from Floor 1.
    // Keep the near arc of the first stomp clear from both banks. The
    // far markers still break as the ground front reaches them.
    object(PropKind::Pillar,-11.8,-8.8,.67,3.85);
    for(int i=0;i<3;i++)object(PropKind::Post,-1.4+2.85*i,.9+.62*i,.26,2.21+.16*i);
    object(PropKind::Rock,-7.7,-19.1,2.37,3.86);
    object(PropKind::Rock,14.6,-24.73,2.79,4.5);
    s.player.p=approach;s.player.p.z=s.stand(s.player.p);
    s.player.view=s.player.p+up*eyeHeight;
    for(int i=0;i<2;i++){
        auto& b=s.beasts[i];b.id=i;
        b.p=i?V{46.2,3.5+offset,0}:V{-44.8,-.9+offset,0};
        b.p.z=b.ground=bed(b.p);b.destination=i?V{-18,0,0}:V{49,9,0};
        b.yaw=i?pi+.04:.052;b.axis=bearing(b.yaw);
        b.health=i?95.:105.;
        for(int j=0;j<4;j++){
            V p=footGoal(b,j);p.z=s.stand(p);b.feet[j].sole=p;b.feet[j].yaw=b.yaw;
        }
        b.prevHorn=b.horn(0,0);
    }
}
void Encounter::noise(V p,double life,int source){
    s.lure=p;s.lureUntil=s.time()+life;s.lureIndex=source;s.noiseAt=s.time();
    if(source!=-2)ripple(p,1.,2);
}
void Encounter::ripple(V p,double power,int type){
    if(s.rings.size()>=48)s.rings.erase(s.rings.begin());
    s.rings.push_back({p,s.time(),power,type});
}
void Encounter::mark(V p,V dir,double radius,int actor,double power,bool deep){
    const bool wet=water(p)>bed(p) && p.z<=water(p)+.035;
    if(s.prints.size()>=96)s.prints.erase(s.prints.begin());
    s.prints.push_back({p,dir,s.time(),radius,deep?.43:.135,actor,wet});
    s.version++;
    if(wet){
        p.z=water(p);
        const auto& beast=s.beasts[actor];
        auto& surface=s.swell;
        const double depth=p.z-bed(p);
        // Push the footprint's entire displaced volume outwards. The heel
        // drives a second front when a steep strike reaches the riverbed.
        surface.strike(p,{p.z,depth},dir*std::max(1.,length(beast.v))-up*(deep?16.:4.1),
            radius,deep?6.:2.4,deep?ain::water::Cause::Stomp:ain::water::Cause::Step,s.time());
    }
    ripple(p,power,wet?1:0);
    event(wet?Kind::Splash:Kind::Step,actor,p,power);
}
void Encounter::shatter(int index,V from,int owner){
    auto& o=s.objects[index];if(!o.intact())return;
    o.broke=s.time();o.fall=unit(xy(o.p-from));if(length(o.fall)<.2)o.fall=north;
    ++s.broken;++s.version;
    const double top=water(o.p);
    if(top>bed(o.p))s.swell.strike(o.p,{top,top-bed(o.p)},o.fall*2.-up*4.,
        o.radius,1.15,ain::water::Cause::Stone,s.time());
    ripple(o.p,1.3,0);event(Kind::Crack,owner,o.p,.9,index);
    if(o.kind==PropKind::Bell && s.lureIndex==index)s.lureUntil=-1;
}
void Encounter::strike(V p,V direction,double range,double strength){
    for(size_t i=0;i<s.objects.size();i++){
        auto& object=s.objects[i];
        if(!object.intact())continue;
        V near=object.p;near.z=std::clamp(p.z,near.z,near.z+object.height);
        const double d=length(p-near);
        const double r=object.kind==PropKind::Bell?1.44:object.radius;
        if(d>range+r)continue;
        const double resistance=object.kind==PropKind::Rock?2.7:object.kind==PropKind::Pillar?1.38:
            object.kind==PropKind::Bell?1.12:.48;
        object.integrity-=strength*(1.-.65*sat((d-r)/range))/resistance;
        if(object.integrity<=0.)shatter(int(i),p-direction,2);
    }
}
void Encounter::walker(const Order& order){
    auto& m=s.player;const double now=s.time();
    m.yaw=wrap(order.yaw);m.pitch=std::clamp(order.pitch,-1.47,1.52);
    m.p=order.foot;m.view=order.eye;m.energy=order.health;
    if(m.energy>0 && order.ring && s.nearBell() && now-s.lastBell>3.8){
        s.lastBell=now;s.ringTime=now;
        const int index=s.nearestBell();
        auto p=s.objects[index].p+up*2.36;
        noise(p,14.5,index);event(Kind::Ring,2,p);
    }
    auto& stone=s.pebble;
    if(s.outcome==Outcome::Open && m.energy>0 && order.cast && now-s.lastCast>3.6 && stone.span<=0){
        s.lastCast=now;stone.age=0.;stone.from=m.eye()+m.right()*.32-up*.27;stone.to=s.landing();
        stone.span=.38+gap(stone.to,stone.from)/36.;stone.p=stone.from;event(Kind::Toss,2,stone.p,.45);
    }
    if(stone.span>0){
        stone.age+=dt;double a=sat(stone.age/stone.span);
        stone.p=blend(stone.from,stone.to,a)+up*(4.*a*(1.-a)*stone.span*stone.span*1.91);
        if(a>=1. || stone.p.z<s.stand(stone.p)){
            stone.p.z=std::max(s.stand(stone.p),water(stone.p))+.1;
            const double surface=water(stone.p);
            if(surface>s.stand(stone.p) && surface>bed(stone.p))
                s.swell.strike(stone.p,{surface,surface-bed(stone.p)},(stone.to-stone.from)/stone.span-up*6.,
                    .23,1.46,ain::water::Cause::Stone,now);
            stone.span=0;event(Kind::Chime,2,stone.p,.79);
            noise(stone.p,7.25,-2);
        }
    }
}

void Encounter::decide(Beast& b){
    const auto& enemy=s.beasts[1-b.id];const double now=s.time();
    const bool heavy=b.carrier();const double dist=gap(enemy.p,b.p);
    const double userGap=gap(s.player.p,b.p);
    b.age+=dt;b.cool=std::max(0.,b.cool-dt);
    b.flinch*=std::exp(-3.3*dt);
    V goal=b.destination;int id=-1;bool threat=false;double desired=0.;
    const double yawBefore=b.yaw;
    const bool won=s.outcome==Outcome::Crossing;
    const bool lost=s.outcome==Outcome::Repelled;
    if((lost&&heavy)||(!heavy&&(b.health<=0||won))){
        if(b.mode!=Mode::Withdraw && !b.home){
            change(b,Mode::Withdraw);b.home=true;
            b.destination=heavy?V{-47,-1,0}:V{45,28,0};
            event(Kind::Retreat,b.id,b.p);
        }
    }
    if(b.home){goal=b.destination;}
    else if(!heavy && s.outcome==Outcome::Open && s.lureUntil>now && gap(s.lure,b.p)<73.){
        id=3;goal=s.lure;threat=true;
    // The warden defends the channel. A spectator on either bank does not
    // outrank the approaching giant. Horn and stomp contacts still apply.
    }else if(!heavy && s.player.energy>0 && userGap<21. &&
             (userGap<10. || (dist>35. && water(s.player.p)>s.player.p.z+.025)
                 || (s.noiseAt>=0. && now-s.noiseAt<17. && (dist>35. || userGap<14.)))
             && s.outcome==Outcome::Open){
        id=2;goal=s.player.p;threat=true;
    }else if(heavy){
        bool ahead=enemy.p.x>b.p.x-2. && std::abs(b.p.y-enemy.p.y)<19.5;
        if(s.outcome==Outcome::Open&&enemy.health>0&&ahead&&dist<43.2){
            id=1;goal=enemy.p;threat=true;
        }else goal={49.,7.,0};
    }else if(!lost && enemy.health>0){
        id=0;goal=enemy.p;threat=true;
    }else goal={34,6.,0};
    const V to=xy(goal-b.p);const double distance=length(to);
    auto face=[&](double rad){
        if(distance<=.01)return;
        b.yaw=wrap(b.yaw+clampStep(wrap(angleOf(to)-b.yaw),rad*dt));
        b.axis=bearing(b.yaw);
    };
    if(b.mode==Mode::Rest && (distance>4||threat))change(b,b.home?Mode::Withdraw:Mode::Walk);
    const bool targetBeast=id==0||id==1;
    const double reach=heavy?39.8:targetBeast?47.3:24.8;
    if(b.mode==Mode::Walk||b.mode==Mode::Withdraw){
        b.intent=goal;b.aim=id;
        const double headingError=std::abs(wrap(angleOf(to)-b.yaw));
        face(heavy?.335:.79);
        double speed=heavy?3.9:4.5;
        if(id==3)speed=6.82;
        if(b.home)speed=heavy?3.24:5.15;
        desired=speed*smooth((1.8-headingError)/1.35)*smooth((distance-1.2)/4.);
        if(distance<1.55 && !threat)change(b,Mode::Rest);
        if(threat){
            if(distance<reach && headingError<(heavy?.47:.26)&&b.cool<=0){
                change(b,Mode::Brace);b.hitFlags=0;b.intent=goal;
                if(heavy)b.leg=dot(b.side(),to)<0?1:0;
                desired=0.;
                event(Kind::Settle,b.id,b.head(now),1.,id);
            }else if(distance<(targetBeast?(heavy?37.2:39.8):11.8)){
                desired=!heavy&&targetBeast&&distance<37.?-3.4:0.;
            }
        }
    }else if(b.mode==Mode::Brace){
        if(!b.committed){
            if(id!=b.aim&&threat){b.aim=id;b.intent=goal;}
            if(!threat || distance>reach+5. || std::abs(wrap(angleOf(to)-b.yaw))>1.05){
                change(b,Mode::Walk);b.cool=.18;
            }else{
                face(heavy?.36:.91);b.intent=goal;
                if(b.age>=(heavy?.82:.58)){
                    b.committed=true;b.lock=b.axis;b.aim=id;
                    b.slam=xy(b.local(13.98,b.leg==0?5.24:-5.24,0));
                    b.slam.z=s.stand(b.slam);
                    event(Kind::Lock,b.id,heavy?b.slam:b.horn(now,0),1.,b.aim);
                }
            }
        }
        if(b.mode==Mode::Brace && b.age>=b.windTime()){
            change(b,Mode::Attack);++b.blows;b.hitFlags=0;b.axis=b.lock;b.v={};
            if(heavy){
                auto& l=b.feet[b.leg];l.span=0;l.sole=b.slam;
                mark(b.slam,b.axis,4.41,b.id,1.8,true);
                b.slam.z=s.stand(b.slam);l.sole=b.slam;
                event(Kind::Stamp,b.id,b.slam,1.,b.aim);
            }else{
                event(Kind::Horn,b.id,b.horn(now,0),1.,b.aim);
            }
        }
    }else if(b.mode==Mode::Attack){
        if(!heavy)desired=13.4*smooth(b.age/.23);
        if(b.age>=(heavy?1.:1.04)){
            change(b,Mode::Recover);desired=0.;
            b.v=b.v*.43;
        }
    }else if(b.mode==Mode::Recover||b.mode==Mode::Recoil){
        const double wait=heavy?1.92:b.aim==3?3.25:1.47;
        if(b.age>wait){change(b,Mode::Walk);b.cool=heavy?.45:.33;}
    }
    const double force=b.mode==Mode::Attack?88.:b.mode==Mode::Brace?18.:heavy?4.8:7.32;
    b.v=b.v+clampLen(b.axis*desired-b.v,force*dt);
    if(b.mode==Mode::Rest)b.v={};
    b.knock=b.knock*std::exp(-3.72*dt);
    V movement=(b.v+b.knock)*dt;
    b.p=b.p+xy(movement);b.p.x=std::clamp(b.p.x,-49.,59.);b.p.y=std::clamp(b.p.y,-47.,44.);
    b.turnRate=wrap(b.yaw-yawBefore)/dt;
    b.pace+=length(movement)+std::abs(b.turnRate)*dt*3.3;
}
void Encounter::legs(Beast& b){
    const bool heavy=b.carrier();const double speed=length(b.v);const double now=s.time();
    int swinging=0;
    for(int i=0;i<4;i++){
        auto& l=b.feet[i];const bool slamFoot=heavy && i==b.leg;
        if(slamFoot&&b.mode==Mode::Brace&&b.committed){
            if(l.span>=0){l.from=l.sole;l.span=-1.;l.startYaw=l.yaw;l.targetYaw=b.yaw;}
            const double t=sat((b.age-.82)/(b.windTime()-.82));
            l.yaw=l.startYaw+wrap(l.targetYaw-l.startYaw)*smooth(t/.82);
            const double height=5.74*smooth(t/.67)*(1.-smooth((t-.76)/.24));
            l.sole=blend(l.from,b.slam,smooth(t/.82))+up*height;
            ++swinging;continue;
        }
        if(!l.airborne() && l.span==0. && l.sole.z-s.stand(l.sole)>.58){
            // An arch gave way under a planted foot. Set it down in the gap.
            l.from=l.sole;l.to=l.sole;l.to.z=s.stand(l.sole);
            l.elapsed=0.;l.span=.52;l.startYaw=l.targetYaw=l.yaw;
        }
        if(l.span<0){
            // A retreat can interrupt a lifted stamp. Set it down instead
            // of leaving it suspended when the target has gone away.
            l.from=l.sole;l.elapsed=0;l.span=.36;l.startYaw=l.yaw;l.targetYaw=b.yaw;
            l.to=footGoal(b,i);l.to.z=s.stand(l.to);
        }
        if(l.airborne()){
            l.elapsed+=dt;const double t=sat(l.elapsed/l.span);
            l.yaw=l.startYaw+wrap(l.targetYaw-l.startYaw)*smooth(t);
            l.sole=blend(l.from,l.to,smooth(t))+up*((heavy?1.25:1.15)+.042*speed)*std::sin(pi*t);
            if(t>=1.){
                l.sole=l.to;l.span=0;l.last=now;
                ++b.steps;mark(l.sole,b.axis,b.footRadius()*1.13,b.id,heavy?.88:.67,false);
                l.sole.z=s.stand(l.sole);
            }else ++swinging;
        }
    }
    // A diagonal pair may leave the ground at a run. At rest, return one
    // misplaced leg at a time without ever translating a planted footprint.
    const double travel=speed+std::abs(b.turnRate)*(heavy?12.:5.9);
    if(swinging>=2 || (swinging&&travel<1.7))return;
    int best=-1;double worst=0.;
    for(int i=0;i<4;i++){
        auto& l=b.feet[i];
        if(l.airborne()||l.span<0||now-l.last<.106)continue;
        if(heavy&&i==b.leg&&(b.mode==Mode::Brace||b.mode==Mode::Attack))continue;
        if(swinging&&(!b.feet[3-i].airborne()))continue;
        double error=gap(l.sole,footGoal(b,i))+std::abs(wrap(l.yaw-b.yaw))*1.31;
        double trigger=(heavy?2.15:1.74)+(i==1||i==2?.36:0.);
        if(travel<.15)trigger=.84;
        if(error>trigger&&error>worst){worst=error;best=i;}
    }
    if(best>=0){
        auto& l=b.feet[best];l.from=l.sole;l.elapsed=0;l.startYaw=l.yaw;
        l.span=std::clamp((heavy?.53:.43)-travel*.017,.225,.49);
        const double reach=std::min(3.55,speed*(l.span+.21));
        const V anchor=footGoal(b,best)-xy(b.p);
        const double turn=b.turnRate*(l.span+.12);l.targetYaw=b.yaw+turn;
        l.to=xy(b.p)+anchor*std::cos(turn)+perpendicular(anchor)*std::sin(turn)+unit(b.v)*reach;
        l.to.z=s.stand(l.to);
    }
}
void Encounter::place(Beast& b){
    double z=0.;
    for(int k=0;k<4;k++)z+=s.stand(footGoal(b,k));
    z=.25*z;
    b.ground+=clampStep((z-b.ground)*(1.-std::exp(-dt*6.1)),dt*4.4);
    b.p.z=b.ground;
}
void Encounter::hurt(int id,Beast& b,double severity,V from){
    if((b.hitFlags&(1<<id))!=0)return;
    b.hitFlags|=1<<id;
    if(id==2){
        auto& m=s.player;if(m.energy<=0)return;
        m.energy=std::max(0.,m.energy-severity);m.ouch=s.time();
        m.reaction=unit(xy(m.p-from))*6.7;
        event(Kind::Hit,b.id,m.p,1.,2);return;
    }
    auto& other=s.beasts[id];
    if(other.home||other.health<=0)return;
    ++b.landed;
    other.health=std::max(0.,other.health-severity);
    other.knock=unit(xy(other.p-b.p))*(b.carrier()?9.35:6.5);
    other.flinch=1.;
    V at=b.horn(s.time(),0);
    if(b.carrier())at=from+up*.26;
    event(Kind::Impact,b.id,at,1.,id);ripple(at,1.4,3);
}
void Encounter::hitTest(Beast& b){
    const auto& q=s.beasts[1-b.id];const auto t=s.time();
    const V nose=b.horn(t,0);
    bool attacking=b.mode==Mode::Attack;
    for(int j=0;j<4;j++){
        if(b.feet[j].sole.z-s.ground(b.feet[j].sole)>.9)continue;
        for(size_t k=0;k<s.objects.size();k++){
            auto& o=s.objects[k];
            if(o.intact()&&gap(b.feet[j].sole,o.p)<o.radius+b.footRadius()*.96)
                shatter(int(k),b.p,b.id);
        }
    }
    if(attacking&&b.carrier()){
        double outer=s.wave(b);
        auto touches=[&](V p,double radius){
            const double range=gap(p,b.slam);
            if(range>outer+radius||range<outer-.41-radius)return false;
            if(p.z-s.ground(p)>1.42+radius)return false;
            // A large boulder casts a real shadow in the propagating ground front.
            for(const auto& o:s.objects)if(o.intact()&&o.kind==PropKind::Rock&&gap(o.p,b.slam)>o.radius &&
               gap(o.p,nearest(xy(o.p),xy(b.slam),xy(p)))<o.radius-.1 && range>gap(o.p,b.slam))return false;
            return true;
        };
        for(const auto& f:q.feet)if(touches(f.sole,q.footRadius())){hurt(q.id,b,27.,f.sole);break;}
        if(touches(s.player.p,.3))hurt(2,b,36.,b.slam);
        for(size_t i=0;i<s.objects.size();i++){
            auto& o=s.objects[i];if(o.intact()&&touches(o.p,o.radius))shatter(int(i),b.slam,b.id);
        }
    }else if(attacking){
        auto reaches=[&](V p,double radius){
            const V h=nearest(xy(p),xy(b.prevHorn),xy(nose));
            const double lateral=std::abs(dot(xy(p)-h,b.side()));
            return lateral<radius+2.76 && std::abs(dot(xy(p)-h,b.axis))<radius+.87 &&
                   p.z<=nose.z+1.5+radius;
        };
        bool stop=false;
        for(size_t i=0;i<s.objects.size();i++){
            auto& o=s.objects[i];if(!o.intact()||!reaches(o.p,o.radius))continue;
            if(o.kind==PropKind::Rock){stop=true;shatter(int(i),b.p,b.id);ripple(nose,1.,3);}
            else {shatter(int(i),b.p,b.id);if(o.kind==PropKind::Bell && (b.aim!=3 || s.lureIndex==int(i)))stop=true;}
        }
        if(!stop){
            if(reaches(s.player.p,.33)&&s.player.p.z+bodyHeight+.48>=nose.z)hurt(2,b,42.,b.p);
            const V jaw=q.head(t)+q.axis*3.94-up*1.85;
            if(reaches(jaw,3.05)||reaches(q.p,q.radius())||reaches(q.local(8.3,0,0),6.66)){
                hurt(q.id,b,31.,b.p);stop=true;
            }
        }
        if(stop){
            change(b,Mode::Recoil);b.knock=-b.axis*4.55;b.v={};
        }else if(b.aim==3&&s.lureIndex==-2&&gap(nose,b.intent)<2.34){
            if(gap(b.intent,s.lure)<1.&&s.lureIndex==-2)s.lureUntil=-1;
            change(b,Mode::Recoil);b.v={};
        }
    }
    b.prevHorn=nose;
}
void Encounter::solveSpace(){
    auto& a=s.beasts[0];auto& b=s.beasts[1];
    V d=xy(a.p-b.p);const double dist=length(d);const V n=dist>.001?d/dist:east;
    // Torso and shoulder support in the direction of separation. Horns may
    // interlock, but neither trunk may occupy the other trunk.
    const double need=13.8+11.4*std::abs(dot(n,a.axis))+8.7*std::abs(dot(n,b.axis));
    if(dist<need){
        a.p=a.p+n*((need-dist)*.33);b.p=b.p-n*((need-dist)*.67);
    }
    for(auto& giant:s.beasts){
        for(const auto& o:s.objects){
            if(o.kind!=PropKind::Rock || !o.intact())continue;
            const double span=o.radius+giant.radius();
            const V delta=xy(giant.p-o.p);
            if(length(delta)<span)giant.p=giant.p+unit(delta)*(span-length(delta));
        }
    }
}
void Encounter::resolve(){
    if(s.outcome!=Outcome::Open)return;
    auto& a=s.beasts[0];auto& b=s.beasts[1];
    if(a.health<=0.)s.outcome=Outcome::Repelled;
    else if(a.p.x>=20. && a.p.y>=-10. && a.p.y<=18.)s.outcome=Outcome::Crossing;
    if(s.outcome==Outcome::Open)return;
    s.ending=s.time();event(Kind::Finish,s.outcome==Outcome::Crossing?0:1,a.p);
    if(s.outcome==Outcome::Repelled && !b.home)b.destination={34,6,0};
    s.lureUntil=-1;
}
void Encounter::advance(const Order& order){
    if(recordHistory){if(int(history.size())>=maxHistory)history.pop_front();history.push_back(s);}
    events.clear();++s.tick;
    walker(order);
    for(auto& b:s.beasts)decide(b);
    solveSpace();
    for(auto& b:s.beasts){place(b);legs(b);}
    for(auto& b:s.beasts)hitTest(b);
    // Falling timber can contact the river after the original strike.
    for(const auto& o:s.objects)if(!o.intact() && !o.settled && o.kind!=PropKind::Rock){
        const double age=s.time()-o.broke;
        if(age>=.89 && age<.89+dt){
            const auto end=o.p+o.fall*(.88*o.height);
            const double line=water(end);
            if(line>bed(end))s.swell.strike(end,{line,line-bed(end)},o.fall*2.-up*5.,
                std::min(1.2,o.radius*1.7),1.25,ain::water::Cause::Timber,s.time());
        }
    }
    s.swell.age(s.time());
    for(const auto& b:s.beasts)for(int i=0;i<4;i++){
        const auto& foot=b.feet[i];
        const double top=water(foot.sole);
        const auto index=b.id*4+i;
        // Bottom 1.3 m of the two authored forefeet extend 4.45/3.28 m
        // forward of the sole. Use the very same tilt as rig::Pose.
        const double lift=foot.airborne()?std::sin(pi*sat(foot.elapsed/foot.span)):0.;
        const double pitch=lift*.185+(foot.span<0?.16*b.lean():0.);
        const double extent=b.carrier()?4.19:3.06;
        const auto ahead=bearing(foot.yaw);
        const V tip=foot.sole+ahead*(extent*std::cos(pitch))+up*(.08+extent*std::sin(pitch));
        const double line=water(tip);
        const bool inside=line>bed(tip) && tip.z<=line;
        if(inside && s.tick>1 && !s.toeWet[index]){
            const bool heavy=foot.span<0. && b.carrier();
            const double velocity=heavy?12.2:2.6;
            for(int toe=-1;toe<=1;++toe){
                const auto edge=tip+perpendicular(ahead)*(toe*b.footRadius()*.49)-ahead*(.24*std::abs(toe));
                const double z=water(edge);
                if(z<=bed(edge) || edge.z>z+.035)continue;
                s.swell.strike(edge,{z,z-bed(edge)},ahead*(heavy?6.4:1.3)-up*velocity,
                    (heavy?.44:.22)*b.footRadius(),heavy?2.34:.51,
                    heavy?ain::water::Cause::Step:ain::water::Cause::Body,s.time());
            }
        }
        s.toeWet[index]=inside;
        // Toe entry and draw-out precede/follow bottom contact. A planted
        // foot stays quiet even though overhead simulation continues.
        if(foot.last>=s.time()-dt && foot.span==0.)continue;
        s.swell.track(s.wading[b.id*4+i],foot.sole,{top,top-bed(foot.sole)},
            b.footRadius()*.78,1.3,ain::water::Cause::Body,s.time(),72.);
    }
    // Low points measured on the two finished meshes. Pose uses the exact
    // head, jaw and tail pivots used by skinning. A trace high above water
    // cannot key an impact merely because an attack is playing.
    for(const auto& b:s.beasts){
        const rig::Pose pose(b,s.time());
        auto contact=[&](int i,int bone,V local,double radius){
            const V p=rig::point(pose.maps[bone],local);
            const auto h=sample(p);
            s.swell.track(s.bodyWater[b.id*6+i],p,{h.h,h.h-h.z},radius,2.22,
                          ain::water::Cause::Body,s.time(),110.);
        };
        if(b.carrier()){
            contact(0,5,{19.36,.19,2.23},1.42);
            contact(1,0,{-13.27,2.04,3.05},2.7);
            contact(2,30,{-23.52,-.89,4.45},.88);
            contact(3,31,{-24.84,-.08,3.71},.61);
        }else{
            contact(0,2,{11.24,.26,3.96},1.35);
            contact(1,0,{3.76,.16,3.16},1.82);
            contact(2,28,{-15.75,.06,3.17},.85);
            contact(3,30,{-18.39,-.35,3.46},.72);
        }
        const auto tip=rig::hornTip[b.id];
        contact(4,1,tip,.64);
        contact(5,1,{tip.x,-tip.y,tip.z},.64);
    }
    s.rings.erase(std::remove_if(s.rings.begin(),s.rings.end(),[&](const Ripple& r){return s.time()-r.at>3.2;}),s.rings.end());
    resolve();
}
bool Encounter::reverse(){
    events.clear();if(history.empty())return false;
    s=std::move(history.back());history.pop_back();return true;
}
} // namespace ain::tide
