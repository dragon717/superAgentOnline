#include "Water.h"
#include "Play.h"
#include "ResidentMarks.h"
#include "../Spatial/Geography.h"
namespace ain::water {
namespace {
double clamp01(double x){return std::clamp(x,0.,1.);}
double fade(double x){x=clamp01(x);return x*x*(3.-2.*x);}
bool valid(V p){return dot(p,p)<1.e12;}
}
Surface level(V local){
    if(!valid(local))return {};
    if(play::inPond(local))return {.0227,.0227};
    const V p=local+play::origin;
    if(std::abs(p.x-189.)<78. && std::abs(p.y+4774.)<89.5)return {.106-play::origin.z,.106};
    const auto r=land::riverQuery(p.x,p.y);
    double z;
    if(r.dist<=r.halfWidth+2.65 && !r.isWaterfall)z=land::streamHeight(r.waterZ,r.dist/(r.halfWidth+2.65));
    else if(land::lakeShape(p.x,p.y)<1.05)z=3.;
    else return {};
    const double depth=z-land::field(p.x,p.y);
    if(depth<=.002)return {};
    return {z-play::origin.z,depth};
}
double floorAt(V local){
    const auto q=local+play::origin;
    if(std::abs(local.x)<32. && std::abs(local.y)<34.)return 0.;
    if(q.y<-4455.)return -play::origin.z;
    return land::field(q.x,q.y)-play::origin.z;
}
void Ripples::age(double t){
    active.erase(std::remove_if(active.begin(),active.end(),[&](const Pulse& p){
        return t<p.born-1.e-6 || t-p.born>=p.life;
    }),active.end());
}
void Ripples::strike(V p,Surface surface,V v,double radius,double load,Cause kind,double t){
    if(!surface.wet() || !valid(p) || !valid(v) || !std::isfinite(t+radius+load+surface.z+surface.depth) ||
       radius<=0 || load<=0)return;
    const bool stomp=kind==Cause::Stomp;
    const bool giant=stomp || kind==Cause::Body || kind==Cause::Step;
    if(surface.falling())v=v+surface.stream*.51;
    const double horizontal=std::hypot(v.x,v.y);
    const double speed=std::min(30.,std::abs(v.z)+.42*horizontal);
    if(speed<.045)return;
    const double r=std::clamp(radius,.021,5.);
    const double displaced=std::min(surface.depth,r*1.75);
    const double volume=r*r*displaced;
    const double pressure=std::sqrt(speed*std::min(9.,load));
    const double wakeScale=kind==Cause::Body?.14:kind==Cause::Step?.39:1.;
    const double lift=wakeScale*std::min({(stomp?1.62:giant?1.05:.58),.005+.144*std::cbrt(volume)*pressure,
        .012+surface.depth*(giant?1.28:.82)});
    // Energy goes into the outward front and a vertical sheet. A shallow
    // hoof cannot launch the mass of a deep plunge.
    p.z=surface.z;
    V axis=horizontal>.01?V{v.x/horizontal,v.y/horizontal,0}:V{};
    const double spread=std::clamp(1.02+std::sqrt(9.81*displaced)+.14*speed,.9,9.8);
    const double spray=std::min({stomp?7.2:giant?3.35:1.8,
        (stomp?2.8:1.68)*lift+.015*wakeScale*speed*speed*(.20+.80*clamp01(r)),.055+surface.depth*(stomp?5.5:3.8)});
    const double life=std::clamp(.73+.89*std::sqrt(r)+.23*pressure,.68,stomp?4.3:kind==Cause::Body?1.15:kind==Cause::Step?2.:3.25);
    Pulse next{p,axis,t,r,lift,spread,spray,life,kind,++sequence,surface.stream};
    // Coherent rubble fronts arrive as one packet. Combine their energy
    // instead of consuming the queue with many copies of the same contact.
    if(kind==Cause::Stone || kind==Cause::Timber || kind==Cause::Rain){
        for(auto it=active.rbegin();it!=active.rend();++it){
            if(it->cause!=kind || t<it->born || t-it->born>.128 || length(p-it->at)>std::max(1.18,r*2.25))continue;
            it->lift=std::min(.65,std::hypot(it->lift,lift*.68));
            it->spray=std::max(it->spray,spray);
            it->radius=std::max(it->radius,r);
            it->speed=std::max(it->speed,spread);
            return;
        }
    }
    if(active.size()>=48){
        auto score=[&](const Pulse& w){
            const double keep=w.cause==Cause::Stomp?2.:w.cause==Cause::Person?.86:
                w.cause==Cause::Blade || w.cause==Cause::Hand || w.cause==Cause::Fruit?.58:0.;
            return (w.lift+keep)*(1.-clamp01((t-w.born)/w.life));
        };
        auto it=std::min_element(active.begin(),active.end(),[&](const auto& a,const auto& b){return score(a)<score(b);});
        if(score(*it)>score(next))return;
        *it=next;
    }else active.push_back(next);
}
bool Ripples::track(Contact& h,V p,Surface s,double r,double load,Cause kind,double t,double vmax){
    if(!valid(p) || !std::isfinite(t)){h={};return false;}
    const bool touching=s.wet() && p.z<=s.z+.0002 && p.z>=s.z-s.depth-std::max(.2,r);
    const double dt=t-h.clock;
    if(h.clock<0. || dt<=0 || dt>.26 || length(p-h.point)>vmax*dt+.035){
        h={p,t,-100.,touching};return false;
    }
    const auto old=h;h.point=p;h.clock=t;h.immersed=touching;
    // A fast blade can traverse the entire shallow layer within one sample.
    const bool crossed=old.point.z>s.z && p.z<=s.z;
    if(!s.wet() || (!touching && !old.immersed && !crossed))return false;
    V vel=(p-old.point)/dt;
    const double drag=std::hypot(vel.x,vel.y);
    const bool changed=crossed || touching!=old.immersed;
    if(!changed && kind==Cause::Body && t-old.last<.48)return false;
    if(!changed && (t-old.last<std::clamp(r*.39,.08,.25) || drag<.14))return false;
    if(t-old.last<.050 || length(vel)<.065)return false;
    if(!touching && !crossed && p.z<=s.z)return false;
    const double u=std::abs(p.z-old.point.z)>.00001?clamp01((s.z-old.point.z)/(p.z-old.point.z)):1.;
    const V point=changed?old.point+(p-old.point)*u:p;
    strike(point,s,vel,r,load*(changed?(touching || crossed?1.:.38):.24),kind,t);h.last=t;
    return true;
}
namespace {
inline double pulseKernel(double x){
    const double q=x*x;
    if(q>=9.)return 0.;
    const double h=1.-q/9.;
    return h*h*h/(1.+q*1.45);
}
inline double shape(double d,double front,double width){
    const double x=(d-front)/width;
    return pulseKernel(x)-.51*pulseKernel(x+1.6)+.26*pulseKernel(x+3.26);
}
}
double height(const Pulse& w,double d,double t){
    if(t<0||t>=w.life)return 0.;
    const double width=std::max(.062,.31*w.radius)+t*.225;
    const double front=w.radius*.84+w.speed*t;
    const double falloff=(1.-fade(t/w.life))*std::sqrt((.24+w.radius)/(.24+w.radius+w.speed*t));
    return w.lift*falloff*shape(d,front,width);
}
bool Map::build(V eye,const Ripples& world,double now,const Ripples* tide,double tidalTime,V offset){
    constexpr int n=side,N=n*n;
    centre={std::round(eye.x*4.)*.25,std::round(eye.y*4.)*.25,0.};
    bool any=false;
    auto stamp=[&](const Pulse& w,double age,V shift){
        if(age<0. || age>=w.life)return;
        const V delta=w.at+shift-centre;
        const double width=std::max(.062,.31*w.radius)+age*.225;
        const double front=w.radius*.84+w.speed*age;
        const double reach=front+width*3.;
        if(std::abs(delta.x)>diameter*.5+reach || std::abs(delta.y)>diameter*.5+reach)return;
        if(!any){buffer.assign(2*N,{});pixels.resize(2*N);any=true;}
        if(w.stream.z<-.05)return; // A falling sheet has its own movable vertices.
        const double energy=w.lift*(1.-fade(age/w.life))*std::sqrt((.24+w.radius)/(.24+w.radius+w.speed*age));
        for(int tile=0;tile<2;++tile){
            const double dx=(tile?detail:diameter)/n;
            const double half=dx*n*.5;
            if(std::abs(delta.x)>half+reach || std::abs(delta.y)>half+reach)continue;
            const double cx=n*.5-.5+delta.x/dx,cy=n*.5-.5+delta.y/dx;
            const int x0=std::max(0,int(std::floor(cx-reach/dx))),x1=std::min(n-1,int(std::ceil(cx+reach/dx)));
            const int y0=std::max(0,int(std::floor(cy-reach/dx))),y1=std::min(n-1,int(std::ceil(cy+reach/dx)));
            const double inner=std::max(0.,front-width*6.26);
            for(int y=y0;y<=y1;++y){
                const double dy=(y-cy)*dx;
                for(int x=x0;x<=x1;++x){
                    const double a=(x-cx)*dx,q=a*a+dy*dy;
                    if(q>reach*reach || q<inner*inner)continue;
                    const double d=std::sqrt(q);
                    const double bow=1.+.29*(a*w.axis.x+dy*w.axis.y)/(.02+d);
                    const double z=energy*bow*shape(d,front,width);
                    auto& cell=buffer[tile*N+y*n+x];
                    cell.z+=float(z);
                    cell.foam=std::max(cell.foam,float(clamp01((z*.76+std::abs(z)*.24)/(.25+.47*w.lift))));
                }
            }
        }
    };
    for(auto& w:world.active)stamp(w,now-w.born,{});
    if(tide)for(auto& w:tide->active)stamp(w,tidalTime-w.born,offset);
    if(!any)return false;
    auto byte=[](float x){return uint8_t(std::clamp(128.f+64.f*x,0.f,255.f)+.5f);};
    for(int i=0;i<2*N;i++){
        const float scale=float(n*.5/(i>=N?detail:diameter));
        const int col=i%n,row=i%N/n;
        if(!col || !row || col==n-1 || row==n-1){pixels[i]={128,128,128,0};continue;}
        const auto& cell=buffer[i];
        const auto east=(buffer[i+1].z-buffer[i-1].z)*scale;
        const auto north=(buffer[i+n].z-buffer[i-n].z)*scale;
        pixels[i]={byte(cell.z),byte(-east),byte(-north),uint8_t(255.f*cell.foam+.5f)};
    }
    return true;
}
} // namespace ain::water

namespace ain::play {
void Session::touchWater(const Command& input){
    using C=ain::water::Cause;
    auto& waves=sim.waterMotion;
    waves.age(sim.now);
    auto watch=[&](int idx,V p,double radius,double weight,C kind,bool enabled=true){
        auto& h=sim.waterContacts[idx];
        if(!enabled || (inPond(p) && sim.at(p)==Surface::Frost)){h={};return;}
        waves.track(h,p,surfaceAt(p),radius,weight,kind,sim.now);
    };
    const auto lateral=axes(player.yaw).x;
    watch(0,feet()+lateral*.118,.16,1.45,C::Person);
    watch(1,feet()-lateral*.118,.16,1.45,C::Person);
    for(int j=0;j<2;++j){
        const auto& h=hand[j];
        watch(2+j,h.tip,.034,.42,C::Hand,h.valid);
        watch(4+j,h.grasp.p-Z*.044,.08,.74,C::Hand,h.valid);
    }
    for(int i=0;i<8;i++){
        const auto resident=people::town::mark(*this,i);
        watch(12+i,resident,.17,1.15,C::Person,!sim.residents[i].dead() && length(resident-feet())<32.);
    }
    watch(6,weaponTip(),.059,.88,C::Blade,hand[dominant].valid && equipped==Tool::Sword && kept.fruit.hand!=dominant);
    watch(7,input.shield.face.p-Z*ShieldFace::radius,.18,1.15,C::Blade,input.shield.active);
    watch(8,kept.fruit.pose.p-Z*appleRadius,appleRadius,.82,C::Fruit,!kept.fruit.stowed && !sim.breakage.broken(breakage::fruitId));
    const auto pool=ain::water::level(sim.boar.p);
    if(sim.water(sim.boar.p) || (pool.wet() && sim.boar.p.z<pool.z)){
        sim.boar.wet=std::max(sim.boar.wet,1.8);sim.boar.burn=0.;
    }
    watch(9,sim.boar.p,.35,1.72,C::Boar,sim.boar.phase!=Phase::Lost && sim.boar.phase!=Phase::Down);
    watch(10,input.point,.055,1.,C::Blade,input.physical && input.gripped);
    if(input.physical && input.gripped)watch(11,input.root,.074,.84,C::Blade);
    else sim.waterContacts[11]={};
}
}

namespace ain::water {
Flow response(V p,const Ripples& waves,double now){
    Flow sum;
    for(const auto& w:waves.active){
        const double age=now-w.born;
        if(age<0. || age>w.life || w.stream.z<-.05 || std::abs(w.at.z-p.z)>3.5)continue;
        V dir=p-w.at;dir.z=0.;
        const double d=length(dir);
        if(d>w.speed*age+w.radius*2.+2.)continue;
        const double z=height(w,d,age);
        sum.rise+=z;
        if(d>.001)sum.velocity=sum.velocity+(dir/d+w.axis*.11)*(z*w.speed/(.7+w.radius));
    }
    return sum;
}
}
namespace ain::play {
ain::water::Flow Session::current(V p)const{
    const auto a=ain::water::response(p,sim.waterMotion,sim.now);
    const auto b=ain::water::response(p,nearbySwell,sim.now);
    return {std::clamp(a.rise+b.rise,-.55,1.38),clampLength(a.velocity+b.velocity,4.8)};
}
}
