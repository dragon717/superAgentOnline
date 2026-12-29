#pragma once
#include "ResidentControls.h"
#include "../Deform/NeDO.h"
#include "../Deform/HairMaterial.h"
namespace ain::portrait {
// Fixed-size guides are shared by generated game locks and the high-density
// workshop meshes. The rest curve and all calculations are in local mm.
constexpr int knots=9;
struct Point {
    double x=0,y=0,z=0;
    Point operator+(Point b)const{return {x+b.x,y+b.y,z+b.z};}
    Point operator-(Point b)const{return {x-b.x,y-b.y,z-b.z};}
    Point operator*(double f)const{return {x*f,y*f,z*f};}
};
inline double dot3(Point p,Point q){return p.x*q.x+p.y*q.y+p.z*q.z;}
inline double mag(Point p){return __builtin_sqrt(dot3(p,p));}
inline Point axis(Point p){const double n=mag(p);return n>1.e-8?p*(1./n):Point{0,0,-1};}
inline Point along(Point a,Point b,double f){return a+(b-a)*f;}
inline double wave(double t){
    // Periodic, smooth envelope of the gust, evaluated in simulation time.
    t-=int(t);if(t<0)t+=1.;
    return t<.5?1.-2.*smooth01(2.*t):-1.+2.*smooth01(2.*t-1.);
}
enum Zone : int {Short,Loose,Temple,Fringe,Plait,Tied,Detail,Ribbon};
// Convex support planes of a draped cape, in chest-local millimetres.
// One set per pose serves both the guides and the skinned tips. Slide out
// along a continuous direction even where the supporting plane changes.
struct Cape {
    struct Plane { Point normal;double limit; };
    Plane planes[35];
    double rim=0.;
    void start(){
        for(int j=0;j<=4;j++){
            Point n=axis({0.,double(j-4),double(j)});
            for(int i=-3;i<=3;i++){
                const double slope=i*(.25+.10*magnitude(i));
                planes[7*j+i+3]={axis({slope,n.y,n.z}),-1.e6};
            }
        }
    }
    void include(Point p){
        for(auto& plane:planes){
            const double d=dot3(plane.normal,p);
            if(d>plane.limit)plane.limit=d;
        }
    }
    Point slip(Point p,double clearance)const{
        if(p.z>110. || p.z< -310.)return {};
        const double flank=smooth01((magnitude(p.x)-76.)/61.);
        const double apron=10.+102.*flank;
        if(p.y>=apron)return {};
        const double over=flank*smooth01((p.y+51.)/80.);
        const Point dir{.0014*p.x,-.86*(1.-over),.57+.48*over};
        double distance=1.e6;
        for(auto plane:planes){
            const double depth=plane.limit+clearance-dot3(p,plane.normal);
            if(depth<=0.)return {};
            const double speed=dot3(dir,plane.normal);
            if(speed>1.e-5 && depth<distance*speed)distance=depth/speed;
        }
        return dir*(distance*smooth01((apron-p.y)/35.));
    }
};
// Capsule-like shoulder envelope in skull space. Programme in mm so the
// studio and game can both evaluate it without engine-specific types.
struct Shoulder {
    Point centre{},right{},front{},up{};
    double width=0,depth=0,height=0;
    const Cape* cape=nullptr;
    Point push(Point p)const{
        Point r=p-centre;
        if(cape){
            auto slide=cape->slip({dot3(r,right),dot3(r,front)+4.,dot3(r,up)-115.},13.);
            r=r+right*slide.x+front*slide.y+up*slide.z;
        }
        const auto offset=r-(p-centre);
        Point q{dot3(r,right)/width,dot3(r,front)/depth,dot3(r,up)/height};
        double r2=dot3(q,q);
        if(r2>=1.)return offset;
        // Slip around a shoulder, not straight up into the head.
        Point n=axis({q.x*.76,q.y<-.32?q.y:-.32,q.z*.46});
        double h=dot3(q,n);
        double hit=__builtin_sqrt(h*h+1.-r2)-h;
        return offset+(right*(n.x*width)+front*(n.y*depth)+up*(n.z*height))*hit;
    }
};
// Change in rigid head velocity over one tick, in skull-local mm/tick.
// The affine term captures angular acceleration at each knot.
struct HeadMotion {
    Point start{},dx{},dy{},dz{};
    Point down{0,0,-1},air{};
    double wet=0;
    Point at(Point p)const{return start+dx*p.x+dy*p.y+dz*p.z;}
};
struct GuideState {
    nedo::History<Point> history[knots]{};
    Point impulse[knots]{};
    Point rest[knots]{},q[knots]{},vel[knots]{};
    double mobile=0.,seed=0,span=0;
    int zone=Short;
    bool ready=false;
    void place(){
        span=0;
        for(int j=0;j<knots;++j){
            if(j)span+=mag(rest[j]-rest[j-1]);
            q[j]=rest[j];vel[j]={};history[j]={};impulse[j]={};
        }
        ready=true;
    }
    Point collision(Point v,Point ref,double u)const{
        // Respect each authored scalp stand-off. Keep original intersections
        // at planted roots and permit only small compression of outer layers.
        Point centre{0,-70,16};
        Point scale{1./69.,1./90.,1./91.};
        auto shell=[&](Point a){
            auto d=a-centre;return Point{d.x*scale.x,d.y*scale.y,d.z*scale.z};
        };
        auto d=shell(v);
        double n=mag(d),n0=mag(shell(ref));
        const double target=n0>1.128?1.10:n0-.028;
        if(n<target&&n>1.e-5)v=centre+(v-centre)*(target/n);
        // Eye-side locks keep their lateral clearance. A swept lock cannot
        // cross from one cheek to the other when the head stops.
        if(zone==Fringe||zone==Temple){
            const double w=smooth01((34.-magnitude(ref.z))/19.)*smooth01((ref.y+12.)/25.);
            const double outer=42.*w,inner=17.+75.*(1.-w);
            if(ref.x>42. && v.x<outer)v.x=outer;
            if(ref.x< -42. && v.x> -outer)v.x=-outer;
            if(magnitude(ref.x)<17. && magnitude(v.x)>inner)v.x=v.x>0.?inner:-inner;
        }
        if(ref.z< -81. && u>.08){
            // Fade the allowed distance, not the correction. The same point
            // can be projected twice (shape and motion) without creeping.
            const double slack=5.+72.*(1.-smooth01((-81.-ref.z)/44.));
            if(ref.y< -90. && v.y>ref.y+slack)v.y=ref.y+slack;
            if(ref.y>8. && v.y<ref.y-slack)v.y=ref.y-slack;
        }
        return v;
    }
    // A cut fixes the arc length of each segment. Project the moving tip
    // onto its sphere, and when it touches a stop, slide it along the circle
    // shared by that sphere and the local contact plane.
    Point constrain(Point base,Point v,double radius,Point ref,double u)const{
        if(radius<1.e-8)return base;
        Point at=base+axis(v-base)*radius;
        for(int k=0;k<3;++k){
            const auto outside=collision(at,ref,u);
            const auto push=outside-at;
            const double distance2=dot3(push,push);
            if(distance2<1.e-14)return at;
            const auto normal=push*(1./__builtin_sqrt(distance2));
            const double height=dot3(outside-base,normal);
            // If the stop completely separates the sphere and the visible
            // region, preserve facial clearance rather than invert the lock.
            if(magnitude(height)>=radius)return outside;
            const auto tangent=(outside-base)-normal*height;
            if(dot3(tangent,tangent)<1.e-12)return outside;
            at=base+normal*height+axis(tangent)*__builtin_sqrt(radius*radius-height*height);
        }
        return collision(at,ref,u);
    }
    // Apply the same learned update to the open chain. The displacement
    // competes with inertia, so taut locks cannot gain energy from history.
    void relax(Point* x,const double* seg){
        const int end=zone==Tied?knots-1:knots;
        Point gradient[knots]{},delta[knots]{};
        double base=0.,norm2=0.;
        for(int k=1;k<knots;k++){
            Point edge=x[k]-x[k-1];const double n=mag(edge),e=n-seg[k];
            base+=e*e;
            const Point g=n>1.e-8?edge*(e/n):Point{};
            gradient[k]=gradient[k]+g;gradient[k-1]=gradient[k-1]-g;
        }
        gradient[0]={};
        if(end<knots)gradient[end]={};
        for(int j=1;j<end;j++){
            gradient[j]=gradient[j]*(1./(j==knots-1?1.1:2.1));
            norm2+=dot3(gradient[j],gradient[j]);
        }
        const double scale=__builtin_sqrt(norm2/(3.*(end-1)));
        if(scale<1.e-5){
            for(auto& h:history)h={};
            return;
        }
        double target=0.;
        for(int j=1;j<end;j++){
            Point near=j==knots-1?gradient[j-1]:(gradient[j-1]+gradient[j+1])*.5;
            auto step=history[j].propose(gradient[j],near,scale,.23*seg[j]);
            if(dot3(step,gradient[j])<0.)delta[j]=step;
            target+=.1*dot3(delta[j],delta[j]);
        }
        for(int j=1;j<knots;j++){
            const double e=mag((x[j]-x[j-1])+(delta[j]-delta[j-1]))-seg[j];
            target+=e*e;
        }
        for(int j=1;j<end;j++){
            const Point move=target<base?delta[j]:Point{};
            history[j].commit(gradient[j],move,scale);
            x[j]=x[j]+move;
        }
    }
    // Rotate a subchain about its chord. These degrees of freedom preserve
    // every segment and BOTH pinned ends exactly, including taut plaits.
    void fitSpan(Point* chain,const Point* target,int a,int b)const{
        const auto pivot=chain[a],chord=axis(chain[b]-pivot);
        auto cross3=[](Point u,Point v){
            return Point{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        };
        double c=0.,s=0.;
        Point tangent[knots],radial[knots];
        for(int j=a+1;j<b;j++){
            const auto r=chain[j]-pivot;
            radial[j]=r-chord*dot3(r,chord);
            tangent[j]=cross3(chord,radial[j]);
            c+=dot3(radial[j],target[j]-pivot);s+=dot3(tangent[j],target[j]-pivot);
        }
        if(c<1.e-9 || magnitude(s)<1.e-10)return;
        double t=s/c;
        t=t<-.4?-.4:t>.4?.4:t;
        for(int attempt=0;attempt<6;attempt++,t*=.5){
            const double cosine=1./__builtin_sqrt(1.+t*t);
            Point move[knots];bool clear=true;
            for(int j=a+1;j<b;j++){
                move[j]=radial[j]*(cosine-1.)+tangent[j]*(cosine*t);
                const Point trial=chain[j]+move[j];
                if(nedo::squared(collision(trial,rest[j],j/double(knots-1))-trial)>1.e-12){
                    clear=false;break;
                }
            }
            if(!clear)continue;
            for(int j=a+1;j<b;j++)chain[j]=chain[j]+move[j];
            return;
        }
    }
    // If a stop lies beyond the last segment's reach, move the preceding
    // joints too. Backtrack towards a feasible curve, never through the eye.
    void projectCurve(Point* result,const Point* candidate,const Point* stable,
                      const double* seg,bool initial){
        const Point* base=initial?stable:q;
        result[0]=rest[0];
        double fraction=1.;
        for(int pass=0;pass<10;++pass,fraction*=.5){
            bool fits=true;
            for(int j=1;j<knots;++j){
                const Point end=along(base[j],candidate[j],fraction);
                const double u=j/double(knots-1);
                result[j]=constrain(result[j-1],end,seg[j],rest[j],u);
                if(magnitude(mag(result[j]-result[j-1])-seg[j])>.0001){
                    fits=false;break;
                }
            }
            if(fits){
                if(pass)for(auto& h:history)h.applied=h.applied*fraction;
                return;
            }
        }
        for(int j=1;j<knots;++j){result[j]=base[j];history[j]={};}
    }
    void drape(Point* target,const double* seg,const Shoulder& shoulder)const{
        // Spread each hit over the curve before projecting back to arc length.
        // A single knot taking all of the contact makes a visible hinge.
        Point moves[knots]{};
        bool touches=false;
        for(int j=1;j<knots;++j){
            if(rest[j].z> -45.)continue;
            const Point shift=shoulder.push(target[j]);
            if(dot3(shift,shift)<1.e-8)continue;
            touches=true;
            for(int k=1;k<knots;++k){
                double w=bump((k-j)*span/8.,195.)*smooth01(k*.5);
                if(dot3(moves[k],moves[k])<w*w*dot3(shift,shift))moves[k]=shift*w;
            }
        }
        if(!touches)return;
        Point wanted[knots];
        for(int j=0;j<knots;j++)wanted[j]=target[j]+moves[j];
        for(int j=1;j<knots;j++){
            const double u=j/double(knots-1);
            const auto next=constrain(target[j-1],wanted[j],seg[j],rest[j],u);
            const auto slip=rest[j].z< -45.?shoulder.push(next):Point{};
            target[j]=constrain(target[j-1],next+slip,seg[j],rest[j],u);
        }
    }
    // The rolled collar projects above the cape. A loose nape lock can
    // rest on this lip. Use the intersection of a sphere and the support
    // plane so that a lifted tip never stretches the preceding link.
    void onRim(Point* curve,const double* lengths,const Shoulder& shell)const{
        if(!shell.cape||!shell.cape->rim||zone!=Detail)return;
        const Point up=shell.up;
        const double height=shell.cape->rim+115.;
        auto level=[&](Point p){return dot3(p-shell.centre,up)-height;};
        for(int j=1;j<knots;j++){
            const auto base=curve[j-1],target=curve[j];
            const auto local=target-shell.centre;
            const double side=dot3(local,shell.right),depth=dot3(local,shell.front)+4.;
            const double len=lengths[j];
            const auto dir=axis(target-base);
            const double required=-level(base);
            if(depth>36.||side*side+depth*depth>153.*153.||dot3(dir,up)*len>=required){
                curve[j]=base+dir*len;continue;
            }
            const auto tangent=dir-up*dot3(dir,up);
            curve[j]=required>=len?base+up*len:base+up*required+
                (mag(tangent)>1.e-6?axis(tangent):shell.right)*__builtin_sqrt(len*len-required*required);
        }
    }
    void solve(const State& s,double seconds,double dt,bool settle=false,const HeadMotion& motion={},
               const Shoulder* shoulder=nullptr){
        if(!(dt>0.)||!__builtin_isfinite(dt)||!__builtin_isfinite(seconds))return;
        if(!ready)place();
        if(!s.solveHair()&&!(shoulder&&shoulder->cape)){place();return;}
        const bool run=s.value[Dynamics]!=0;
        const bool ribbon=zone==Ribbon;
        const double stiff=ribbon?.41:s.get(Stiffness),hold=ribbon?.25:s.get(Hold);
        const double damping=ribbon?.49:s.get(Damping);
        const nedo::HairMaterial fibre(ribbon?0.:hold,seed);
        const double variation=wave(seed)*.08;
        const double freedom=mobile*(zone==Tied?.68:zone==Plait?.59:zone==Detail?.85:1.);
        const double headroom=clamp01(span/130.);
        const double loose=freedom*headroom;
        const double L=s.get(Length)-1.,lift=(s.get(RootLift)-.5)*31.,fluff=(s.get(Volume)-.5)*39.;
        const double flare=(s.get(TipFan)-.5)*32.;
        const double air=run?s.get(Wind)*(1.+.44*wave(.59*seconds+.043*seed)+.14*wave(1.37*seconds)):0.;
        // The studio gravity slider represents strand weight. The same
        // fabric tails hang under their own weight across styling presets.
        const double weight=run?(ribbon?.39:s.get(Gravity)):0.;
        const double flex=(1.-.76*stiff)*(ribbon?.83:fibre.mobility());
        const double response=ribbon?1.:1.+.68*fibre.variation();
        const double limb=span<120?.52:span>350?1.:.52+(span-120)/480.;
        Point wanted[knots],stableCut[knots];double seg[knots]{};
        stableCut[0]=wanted[0]=q[0]=rest[0];vel[0]={};
        Point previousLift{},calm=rest[0];
        for(int j=1;j<knots;j++){
            const double u=double(j)/(knots-1);
            const double unlock=smooth01((u-.08)/.60);
            Point normal=axis({rest[j].x,(rest[j].y+70.)*.78,(rest[j].z-14.)*.76});
            if(rest[j].z<-85.)normal=axis({normal.x,normal.y,.03});
            const double root=lift*bump(u-.315,.39)*smooth01(u/.23);
            const double volume=fluff*(.84+.16*wave(seed))*smooth01(u/.39)*(1.-.42*u);
            const double tip=flare*unlock*u*u;
            Point sculpt=ribbon?Point{}:normal*((root+volume+tip)*loose);
            Point vector=rest[j]-rest[j-1];
            const double old=mag(vector);
            const double lengthFactor=ribbon?0.:zone==Tied?.06:zone==Fringe?.45:zone==Plait?.64:1.;
            seg[j]=old*(1.+L*unlock*lengthFactor*mobile);
            const double freeTip=unlock*(.32+.68*u)*loose;
            const double sign=rest[j].x<0.?-1.:1.;
            const Point load=Point{-sign*weight*.22,0.,0.}+
                motion.down*(weight*(.90+.13*(1.-stiff))*(1.+.18*motion.wet));
            const double drive=flex*freeTip*old*limb*response;
            const Point shape=vector+(sculpt-previousLift);
            previousLift=sculpt;
            const double pin=ribbon?.014:zone==Tied?.18:zone==Fringe?.23:.055;
            auto planted=[&](Point previous,Point bend){
                Point target=along(previous+axis(bend)*seg[j],rest[j],pin);
                if(zone==Tied)target=along(target,rest[j],smooth01((u-.58)/.42));
                return target;
            };
            const bool end=zone==Tied && j==knots-1;
            const auto stable=end?rest[j]:collision(planted(calm,shape),rest[j],u);
            const double radius=mag(stable-calm);
            stableCut[j]=calm=stable;
            if(!run || (air==0. && weight==0. && dot3(motion.air,motion.air)==0.) || end){
                wanted[j]=stable;
            }else{
                Point force={air*(.68+.21*wave(.85*seconds+seed)), -air*.28,0.};
                force=force+motion.air*(.19/(1.+.7*motion.wet));
                if(!ribbon){
                    // Shared wind in head space; a lock parallel to the
                    // current sees less drag than a broadside lock.
                    const Point tangent=axis(vector);
                    const Point p=rest[j];
                    force=(force-tangent*(.68*dot3(force,tangent)))*
                        fibre.exposure(seconds,p.x,p.y,p.z);
                }
                if(zone==Fringe)force.x*=.36;
                if(ribbon){
                    force.y-=air*(.48+.36*wave(seconds*1.67+seed+.68*u));
                    force.z+=air*(.49+.46*wave(seconds*1.22+seed+.44*u));
                }
                const auto next=planted(wanted[j-1],shape+(force+load)*drive);
                wanted[j]=constrain(wanted[j-1],next,radius,rest[j],u);
            }
            seg[j]=radius;
        }
        const bool back=shoulder && zone!=Tied && zone!=Plait && rest[knots-1].y< -85.;
        if(back)drape(wanted,seg,*shoulder);
        if(zone==Tied){
            // Fit the load to the fixed span before using it as a spring
            // target. Unprojected gravity would keep creeping the middle
            // of a settled braid, carrying every branch with it.
            fitSpan(stableCut,wanted,0,knots-1);
            fitSpan(stableCut,wanted,0,5);
            fitSpan(stableCut,wanted,3,knots-1);
            for(int j=1;j<knots;j++)wanted[j]=stableCut[j];
        }
        Point candidate[knots];
        candidate[0]=q[0];
        for(int j=1;j<knots;j++){
            const double u=double(j)/(knots-1);
            if(!run||settle||(zone==Tied && j==knots-1)){
                candidate[j]=wanted[j];history[j]={};impulse[j]={};continue;
            }
            const double omega=(17.+24.*stiff+7.*hold)*(1.-.55*u)*response;
            const double drag=2.*omega*(.21+.78*damping+.16*motion.wet);
            // Momentum propagates along a lock. Long, soft ends respond
            // later than the tied section. The delay comes from arc length.
            const double travel=smooth01((span*u-90.)/385.)*(1.-.75*hold);
            const double slip=smooth01((u-.06)/.88)*loose*(1.-.56*hold)*(.34+.62*limb)*
                (zone==Fringe?.36:1.);
            Point drive=nedo::limit(motion.at(q[j]),.052*span)*slip;
            impulse[j]=along(impulse[j],drive,dt/(dt+.084*travel*(1.+variation)));
            const Point inertia=impulse[j];
            const Point spring=(wanted[j]-q[j])*(omega*omega*dt*dt);
            // Use the implicit spring at the next position, as for the
            // child curves. The previous step only treated drag implicitly,
            // allowing free locks to retain energy after a gust.
            candidate[j]=q[j]+(vel[j]*dt+spring-inertia)*(1./(1.+dt*drag+omega*omega*dt*dt));
        }
        if(run&&!settle)relax(candidate,seg);
        if(back && shoulder->cape && run && !settle)drape(candidate,seg,*shoulder);
        if(zone==Tied){
            fitSpan(stableCut,candidate,0,knots-1);
            fitSpan(stableCut,candidate,0,5);
            fitSpan(stableCut,candidate,3,knots-1);
        }
        Point solved[knots];
        if(zone!=Tied)projectCurve(solved,candidate,stableCut,seg,!run||settle);
        if(shoulder)onRim(solved,seg,*shoulder);
        for(int j=1;j<knots;j++){
            const Point next=zone==Tied?stableCut[j]:solved[j];
            vel[j]=run&&!settle?nedo::limit(next-q[j],.085*span)*(1./dt):Point{};
            q[j]=next;
        }
    }
    Point offset(double t)const{
        const double s=clamp01(t)*(knots-1);const int a=int(s)>=knots-1?knots-2:int(s);
        return along(q[a]-rest[a],q[a+1]-rest[a+1],s-a);
    }
};
struct Rotation {
    double x=0,y=0,z=0,w=1;
    Point apply(Point v)const{
        const Point t{2.*(y*v.z-z*v.y),2.*(z*v.x-x*v.z),2.*(x*v.y-y*v.x)};
        return v+t*w+Point{y*t.z-z*t.y,z*t.x-x*t.z,x*t.y-y*t.x};
    }
};
// The AF editor keeps its ancestry outside the compact simulation state.
// AFH4 and the game also carry the motion of each branch's point of departure.
struct Guide : GuideState {
    int parent=-1;
    double attach=0.;
    Point carried[knots]{};
    Rotation rootTurn{};
};
inline Rotation rotation(const Point* rest,const Point* q,int zone,int k){
    const int a=k?k-1:0,b=k+1<knots?k+1:k;
    auto u=axis(rest[b]-rest[a]),v=axis(q[b]-q[a]);
    double i=u.y*v.z-u.z*v.y,j=u.z*v.x-u.x*v.z,h=u.x*v.y-u.y*v.x,w=1.+dot3(u,v);
    const double size=__builtin_sqrt(i*i+j*j+h*h+w*w);
    if(k==0 || (k==knots-1 && zone==Tied) || size<1.e-6){i=j=h=0;w=1;}
    else{i/=size;j/=size;h/=size;w/=size;}
    return {i,j,h,w};
}
inline Rotation rotation(const GuideState& g,int k){
    return rotation(g.rest,g.q,g.zone,k);
}
inline Rotation rotation(const Guide& g,int k){
    if(k==0&&g.parent>=0)return g.rootTurn;
    return rotation(g.rest,g.q,g.zone,k);
}
inline Rotation between(Rotation a,Rotation b,double f){
    const double t=(a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w)<0?-f:f;
    Rotation q{a.x*(1.-f)+b.x*t,a.y*(1.-f)+b.y*t,a.z*(1.-f)+b.z*t,a.w*(1.-f)+b.w*t};
    const double inv=1./__builtin_sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
    return {q.x*inv,q.y*inv,q.z*inv,q.w*inv};
}
// The bind point is on a swept cross-section. Preserve its eccentricity.
// Two affine maps match the preview shader, even at a sharp bend.
inline Point onGuide(const Guide& parent,double u,Point point,Rotation* orientation=nullptr){
    const double at=clamp01(u)*(knots-1);
    const int i=int(at)<knots-1?int(at):knots-2;
    const auto a=rotation(parent,i),b=rotation(parent,i+1);
    if(orientation)*orientation=between(a,b,at-i);
    return along(parent.q[i]+a.apply(point-parent.rest[i]),
                 parent.q[i+1]+b.apply(point-parent.rest[i+1]),at-i);
}
inline void solveBranch(Guide& g,const Guide& parent,const State& s,double sec,double dt,bool settle,
                        const HeadMotion& motion,const Shoulder* shoulder){
    if(!g.ready||!s.solveHair()){
        g.place();g.rootTurn={};
        if(!s.solveHair()&&!(shoulder&&shoulder->cape))return;
        settle=true;
    }
    const bool run=s.value[Dynamics]!=0;
    const double hold=s.get(Hold);
    const nedo::HairMaterial fibre(hold,g.seed);
    const double aero=fibre.mobility()*g.mobile/(1.+.7*motion.wet);
    const double rate=run?s.get(Wind)*(1.+.31*wave(.59*sec)):0.;
    const auto air=motion.air+Point{rate*4.8,-rate*1.25,.38*rate};
    Point wanted[knots],trial[knots],carry[knots]{};
    double size[knots]{};
    trial[0]=wanted[0]=g.q[0]=onGuide(parent,g.attach,g.rest[0],&g.rootTurn);
    const double exposed=smooth01((g.span-42.)/205.);
    const double omega=(40.-20.*exposed)*(.63+.74*s.get(Stiffness))*fibre.frequency();
    for(int j=1;j<knots;j++){
        const double u=double(j)/(knots-1);
        const auto r=g.rest[j];
        size[j]=mag(r-g.rest[j-1])*(1.+(s.get(Length)-1.)*smooth01(u/.72)*g.mobile);
        const auto mapped=onGuide(parent,g.attach+u*(1.-g.attach),r);
        auto tangent=axis(mapped-wanted[j-1]);
        // The free brush below a tied braid hangs under its own weight.
        if(parent.zone==Plait)tangent=axis(along(tangent,motion.down,.32+.55*u));
        auto flow=(air-tangent*(.72*dot3(air,tangent)))*fibre.exposure(sec,r.x,r.y,r.z);
        const double free=smooth01((u-.025)/.86)*aero;
        if(run)tangent=axis(tangent+flow*(free*(.027+.039*exposed)));
        wanted[j]=wanted[j-1]+tangent*size[j];
    }
    if(shoulder&&g.rest[knots-1].z< -45.&&g.rest[knots-1].y< -80.)
        g.drape(wanted,size,*shoulder);
    auto project=[&](Point* x){
        for(int j=1;j<knots;j++){
            const auto start=x[j-1];
            const auto target=g.constrain(start,x[j],size[j],g.rest[j],j/double(knots-1));
            x[j]=start+axis(target-start)*size[j];
        }
        if(shoulder)g.onRim(x,size,*shoulder);
    };
    // The relaxed pose must itself be feasible. Otherwise the spring
    // and the scalp projection would fight even after the wind has stopped.
    project(wanted);
    for(int j=1;j<knots;j++){
        const double u=double(j)/(knots-1);
        const auto movement=wanted[j]-g.carried[j];
        g.carried[j]=wanted[j];
        if(settle||!run){
            g.history[j]={};g.impulse[j]={};trial[j]=wanted[j];continue;
        }
        carry[j]=movement*(1.-.86*u*u*(1.-hold));
        const Point base=g.q[j]+carry[j];
        const auto drive=nedo::limit(motion.at(g.q[j]),.04*g.span)*(aero*u*u*.58);
        g.impulse[j]=along(g.impulse[j],drive,dt/(dt+.052*exposed*u));
        const double k=omega*(1.35-.35*u);
        const double drag=2.*k*(.29+.61*s.get(Damping)+.19*motion.wet)*fibre.friction();
        const auto delta=(g.vel[j]*dt+(wanted[j]-base)*(k*k*dt*dt)-g.impulse[j])*
                         (1./(1.+drag*dt+k*k*dt*dt));
        trial[j]=base+nedo::limit(delta,.45*size[j]);
    }
    if(!settle&&run)g.relax(trial,size);
    project(trial);
    for(int j=1;j<knots;j++){
        g.vel[j]=run&&!settle?nedo::limit((trial[j]-g.q[j]-carry[j])*(1./dt),1620.):Point{};
        g.q[j]=trial[j];
    }
}
// Curves are topologically ordered. Advance all parents before following a
// branch at this same tick, including when a render spans several substeps.
inline void solveGuides(Guide* curves,int total,const State& s,double seconds,double dt,bool settle=false,
                        const HeadMotion& motion={},const Shoulder* shoulder=nullptr){
    if(!(dt>0.)||!__builtin_isfinite(dt)||!__builtin_isfinite(seconds))return;
    for(int i=0;i<total;i++){
        auto& g=curves[i];
        if(g.parent>=0&&g.parent<i)solveBranch(g,curves[g.parent],s,seconds,dt,settle,motion,shoulder);
        else g.solve(s,seconds,dt,settle,motion,shoulder);
    }
}
} // namespace ain::portrait
