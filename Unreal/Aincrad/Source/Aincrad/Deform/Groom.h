#pragma once
#include "../Play/ResidentStrands.h"
#include "HairMaterial.h"

// Nine-knot hair rods for fitted heads. No renderer, heap, or platform math
// dependencies: the native exporter and the WebAssembly preview share this.
namespace ain::nedo::groom {
using portrait::Point;
using portrait::dot3;
using portrait::axis;
using portrait::mag;
using portrait::along;
using portrait::knots;
using portrait::smooth01;
using portrait::clamp01;
using portrait::magnitude;
inline double smaller(double a,double b){return a<b?a:b;}
inline double larger(double a,double b){return a>b?a:b;}
inline bool finite(Point p){return __builtin_isfinite(p.x+p.y+p.z);}
struct Field {
    const short* data=nullptr;
    Point origin{};
    double pitch=1;
    int nx=0,ny=0,nz=0;
    double sample(Point v,double limit=8190.)const{
        auto t=(v-origin)*(1./pitch);
        if(!data || !(t.x>=0 && t.x<nx-1 && t.y>=0 && t.y<ny-1 && t.z>=0 && t.z<nz-1))
            return 8190.;
        const int x=int(t.x),y=int(t.y),z=int(t.z);
        const double u=t.x-x,w=t.y-y,s=t.z-z;
        const auto* base=data+(z*ny+y)*nx+x;
        // The nearest corner bounds the interpolated distance. Grid
        // differences along each axis are at most pitch plus quantisation.
        if(limit<8190.){
            const int near=int(u>=.5)+nx*(int(w>=.5)+ny*int(s>=.5));
            if(.25*base[near]>limit+1.5*(pitch+.25))return 8190.;
        }
        auto row=[&](int i){return base[i]+(base[i+1]-base[i])*u;};
        auto plane=[&](int k){return row(k)*(1.-w)+row(k+nx)*w;};
        return .25*(plane(0)*(1.-s)+plane(nx*ny)*s);
    }
    Point normal(Point p,Point fallback)const{
        const double h=.75*pitch;
        Point g{sample(p+Point{h,0,0})-sample(p-Point{h,0,0}),
                sample(p+Point{0,h,0})-sample(p-Point{0,h,0}),
                sample(p+Point{0,0,h})-sample(p-Point{0,0,h})};
        return squared(g)>1.e-8?axis(g):axis(fallback);
    }
};
// Keep the fine torso field intact. A strip at either side captures the
// entire outstretched sleeve without allocating a full empty torso box.
struct Outfit {
    Field core,side[2];
    static constexpr double pitch=4.;
    double sample(Point p,double limit=8190.)const{
        if(magnitude(p.x)<=338.||!side[0].data)return core.sample(p,limit);
        const auto& sleeve=side[p.x>0.];
        if(magnitude(p.x)>=354.)return sleeve.sample(p,limit);
        const auto outside=sleeve.sample(p);
        const auto inside=core.sample(p);
        if(outside>=8190.)return inside;
        const double w=smooth01((magnitude(p.x)-338.)/16.);
        return inside+w*(outside-inside);
    }
    Point normal(Point p,Point safe)const{
        if(magnitude(p.x)<=338.||!side[0].data)return core.normal(p,safe);
        return side[p.x>0.].normal(p,safe);
    }
};
struct Pose {
    double cosine=1,sine=0;
    Point pivot{},wind{};
    double time=0,rate=0,acceleration=0;
    Point turn(Point r)const{return {cosine*r.x-sine*r.y,sine*r.x+cosine*r.y,r.z};}
    Point local(Point r)const{return {cosine*r.x+sine*r.y,-sine*r.x+cosine*r.y,r.z};}
    Point world(Point q)const{return pivot+turn(q-pivot);}
};
struct Stats {
    double stretch=0,root=0,coatDepth=0,scalpLoss=0,speed=0;
    unsigned accepted=0,attempts=0;
};
struct Surface {
    Field skin;
    Outfit coat;
    Pose pose;
    double stiffness=1.,drag=1.,windScale=1.,hold=0.;
};
struct Overhang {
    float arc,x,y,z;
    Point position()const{return {x,y,z};}
};
struct Rod {
    const Overhang* overhang=nullptr;
    unsigned overhangs=0;
    const Rod* parent=nullptr;
    double attach=0.;
    portrait::GuideState g;
    portrait::Rotation rootTurn{0,0,0,0};
    Point anchor{},transport[knots]{};
    struct FrameRotation {double x,y,z,w;};
    FrameRotation frames[knots]{};
    bool hasChildren=false;
    void cacheFrame(){
        if(!hasChildren)return;
        for(int j=0;j<knots;++j){
            const auto r=turnAt(j);
            frames[j]={r.x,r.y,r.z,r.w};
        }
    }
    portrait::Rotation parentTurn(int j)const{
        const auto& r=frames[j];return {r.x,r.y,r.z,r.w};
    }
    double width[knots]{},length[knots]{},headLimit[knots]{},extent[knots]{};
    Point neutral[knots]{},support[knots]{},seatTarget[knots]{};
    double hold[knots]{},freedom=0,omega=0,damping=0;
    double lastCos=0.,lastSin=0.;
    bool draped=false;
    bool tied()const{return g.zone==portrait::Tied;}
    bool ribbon()const{return g.zone==portrait::Ribbon;}
    bool pinned(int k)const{return !k||!g.mobile||(tied()&&k==knots-1);}
    double clearance(Point p,double limit,double radius,int j)const{
        if(g.zone==portrait::Plait)
            return larger(limit,(20.+12.*smooth01((p.y+90.)/60.))*smooth01(.5*j));
        if(j<2||tied()||p.y< -39.||p.z>58.||p.z< -100.)return limit;
        const double eye=smooth01((p.y+39.)/14.)*smooth01((58.-p.z)/21.)*
            smooth01((p.z+100.)/22.)*smooth01((87.-magnitude(p.x))/14.);
        return larger(limit,eye*(radius+4.2));
    }
    void bind(const Surface& surface){
        const auto& head=surface.skin;
        using namespace portrait;
        g.place();anchor=g.rest[0];rootTurn={};
        double exposed=0.;
        for(int i=0;i<knots;i++){
            const auto& p=g.rest[i];
            const double gap=head.sample(p);
            // The deliberately embedded planting point may retain its
            // original stand-off. Do not introduce a new cut into the face.
            // Half a field quantisation step of clearance prevents a
            // planted tip chattering on a tangent voxel boundary.
            headLimit[i]=smaller(gap>0.?larger(0.,gap-.125):gap,width[i]+.65);
            if(!i)continue;
            // Keep a free fringe clear of the brows, lashes and sensitive
            // face, while preserving deliberately planted scalp vertices.
            if(!pinned(i)&&!tied()&&i>=2)headLimit[i]=clearance(p,headLimit[i],width[i],i);
            length[i]=mag(p-g.rest[i-1]);
            exposed+=length[i]*(.18+.82*smooth01((gap-3.)/28.));
        }
        for(int j=1;j<knots;j++)extent[j]=larger(width[j-1],width[j]);
        for(unsigned h=0;h<overhangs;h++){
            const auto& o=overhang[h];
            const int k=1+int(o.arc)<knots?1+int(o.arc):knots-1;
            const auto r=o.position()-along(g.rest[k-1],g.rest[k],o.arc-k+1.);
            extent[k]=larger(extent[k],mag(r));
            if(k>1&&o.arc==k-1)extent[k-1]=larger(extent[k-1],mag(r));
        }
        const bool close=g.zone==Fringe||g.zone==Temple;
        const bool bundle=g.zone==Plait;
        double freeLength=clamp01((exposed-35.)/410.);
        if(g.zone==Short||close||tied())freeLength*=.31;
        if(ribbon())freeLength=.62;
        if(bundle)freeLength*=.65;
        const double base=tied()?.09:close?.38:g.zone==Short?.53:bundle?.70:1.;
        freedom=base*g.mobile*(.38+.62*smooth01(exposed/150.));
        omega=(43.-33.*__builtin_sqrt(freeLength))*(.967+.066*g.seed);
        if(ribbon())omega=13.5;
        if(parent){
            const double lengthRatio=clamp01((g.span-48.)/245.);
            omega=42.-22.*lengthRatio;
            freedom=g.mobile*(.49+.42*lengthRatio);
        }
        damping=(ribbon()?.50:bundle?.76:.76-.22*freeLength);
        Surface still=surface;
        still.pose.cosine=1.;still.pose.sine=0.;
        lastCos=lastSin=2.;draped=false;
        for(int j=0;j<knots;j++){
            neutral[j]=support[j]=g.rest[j];hold[j]=0.;
            if(!pinned(j)&&!tied()&&(g.rest[j].z< -86.||head.sample(g.rest[j])<headLimit[j]))draped=true;
            transport[j]={};
        }
        if(!draped||parent)return;
        // A strand cut through a collar has no resting pose in the body.
        // Fit its relaxed shape once in the neutral pose. The shoulder
        // carries the lower part while the hairline follows the skull.
        for(int pass=0;pass<10;pass++){
            if(bundle)for(int j=1;j<knots;j++){
                const double t=double(j)/(knots-1);
                neutral[j].z-=3.*t*t;
            }
            resolve(still,neutral);
        }
        double seat=0.;
        for(int j=1;j<knots;j++){
            const double depth=mag(neutral[j]-g.rest[j]);
            seat=larger(seat,clamp01(depth/36.));
            hold[j]=bundle?.85*smooth01((j-1.)/5.):.78*seat*smooth01((-g.rest[j].z-50.)/145.);
        }
    }
    portrait::Rotation turnAt(int j)const{
        return !j&&parent?rootTurn:portrait::rotation(g,j);
    }
    // Propagate a branch by the *same* two affine maps as the renderer.
    // A branch departs from the surface of a lock, not its centre line.
    Point mapped(double u,Point rest,portrait::Rotation* orientation=nullptr)const{
        const double a=clamp01(u)*(knots-1);
        const int j=int(a)<knots-1?int(a):knots-2;
        const auto left=parentTurn(j),right=parentTurn(j+1);
        if(orientation)*orientation=portrait::between(left,right,a-j);
        return along(g.q[j]+left.apply(rest-g.rest[j]),g.q[j+1]+right.apply(rest-g.rest[j+1]),a-j);
    }
    void follow(const Surface& s,bool initial){
        anchor=parent->mapped(attach,g.rest[0],&rootTurn);
        g.q[0]=support[0]=seatTarget[0]=anchor;
        const bool brush=parent->g.zone==portrait::Plait;
        for(int j=1;j<knots;j++){
            const double t=j/double(knots-1);
            Point goal=parent->mapped(attach+t*(1.-attach),g.rest[j]);
            if(brush){
                const auto tangent=axis(goal-seatTarget[j-1]);
                goal=seatTarget[j-1]+axis(along(tangent,{0.,0.,-1.},.32+.55*t))*length[j];
            }
            seatTarget[j]=goal;
        }
        settle(s,seatTarget);
        for(int j=1;j<knots;j++){
            // In a free wisp only the attachment is kinematic. The
            // increasingly compliant tip can lag behind its moving parent.
            const double u=j/double(knots-1);
            const double stick=1.-.82*u*u*(1.-s.hold);
            transport[j]=initial?Point{}:(seatTarget[j]-support[j])*stick;
            support[j]=seatTarget[j];
        }
    }
    void settle(const Surface& s,Point* at)const{
        for(int pass=0;pass<12;pass++){
            Point old[knots];
            for(int j=1;j<knots;j++)old[j]=at[j];
            resolve(s,at);
            double change=0.;
            for(int j=1;j<knots;j++)change=larger(change,squared(at[j]-old[j]));
            if(change<1.e-7)return;
        }
    }
    void equilibrate(const Surface& s, double dt, bool initial){
        const auto& pose=s.pose;
        if(!draped)return;
        if(pose.cosine!=lastCos||pose.sine!=lastSin){
            lastCos=pose.cosine;lastSin=pose.sine;
            for(int j=1;j<knots;j++){
                const auto r=neutral[j]-pose.pivot;
                const auto dir=along(r,pose.local(r),hold[j]);
                seatTarget[j]=pose.pivot+axis(dir)*mag(r);
            }
            // The free end of a plait can slide down the shoulder under
            // its own weight. Re-project each trial to the same cut.
            for(int pass=0;pass<5;pass++){
                if(g.zone==portrait::Plait)for(int j=1;j<knots;j++){
                    const double t=j/double(knots-1);
                    seatTarget[j].z-=9.*t;
                }
                resolve(s,seatTarget);
            }
            settle(s,seatTarget);
        }
        for(int j=1;j<knots;j++)
            support[j]=initial?seatTarget[j]:along(support[j],seatTarget[j],dt/(dt+.043));
    }
    Point contact(const Surface& s,Point p,double h,double coatGap)const{
        const double at=s.skin.sample(p,h);
        if(at<h)p=p+s.skin.normal(p,p-Point{0,-74,0})*(h-at);
        if(p.z> -29.)return p;
        auto world=s.pose.world(p);
        const auto d=s.coat.sample(world,coatGap);
        if(d<coatGap){
            Point n=s.coat.normal(world,{world.x,world.y-s.pose.pivot.y,.12});
            p=p+s.pose.local(n)*(coatGap-d);
        }
        return p;
    }
    // Project on the segment sphere and the contact tangent plane.
    // Moving along their circle keeps the hair free to slide over a collar.
    Point fit(const Surface& s,Point base,Point target,int j)const{
        const double radius=length[j];
        auto d=target-base;
        Point p=base+(squared(d)>1.e-16?axis(d)*radius:g.rest[j]-g.rest[j-1]);
        for(int i=0;i<4;i++){
            auto outside=contact(s,p,clearance(p,headLimit[j],width[j],j),width[j]+2.);
            auto push=outside-p;
            if(squared(push)<1.e-10)return p;
            auto n=axis(push);
            double h=dot3(outside-base,n);
            if(h>=radius)return base+n*radius;
            const Point tangent=(outside-base)-n*h;
            if(h<=-radius||squared(tangent)<1.e-12)return p;
            p=base+n*h+axis(tangent)*__builtin_sqrt(larger(0.,radius*radius-h*h));
        }
        return p;
    }
    void resolve(const Surface& s,Point* q)const{
        q[0]=anchor;
        Point pushes[knots]{};
        auto spread=[&](double at,Point w,double gap){
            const auto n=s.pose.local(s.coat.normal(w,{w.x,w.y-s.pose.pivot.y,.2}));
            for(int k=1;k<knots;++k){
                const double dist=(k-at)*g.span/(knots-1);
                const double gain=smooth01(k*.5)/(1.+dist*dist/(105.*105.));
                // Sequentially satisfy each contact plane. An abrupt switch
                // between two equally deep contacts injects a tip impulse.
                const double deficit=gap*gain-dot3(pushes[k],n);
                if(deficit>0.)pushes[k]=pushes[k]+n*deficit;
            }
        };
        unsigned first=0;
        // A mid-segment contact must also move its parent. Spread the
        // correction over physical arc length before restoring each bond.
        for(int j=1;j<knots;++j){
            if(q[j].z> -34. && q[j-1].z> -34.)continue;
            // Blending the two rigid copies of a bound point bows the
            // rendered centre away from the straight rod by t(1-t)(Ra-Rb)d.
            const auto edge=g.rest[j]-g.rest[j-1];
            const auto left=j==1&&parent?rootTurn:portrait::rotation(g.rest,q,g.zone,j-1);
            const auto right=portrait::rotation(g.rest,q,g.zone,j);
            const auto bow=left.apply(edge)-right.apply(edge);
            const double arch=.25*mag(bow);
            const auto mid=s.pose.world((q[j-1]+q[j])*.5);
            const double reach=.5*mag(q[j]-q[j-1])+arch+extent[j]+4.+s.coat.pitch;
            if(mid.z< -45.&&s.coat.sample(mid,reach)>reach)continue;
            // Test the outer material using the very two transformations
            // consumed by the shader, including asymmetric tie decorations.
            for(;first<overhangs&&overhang[first].arc<=j;++first){
                const auto& probe=overhang[first];
                if(probe.arc<j-1)continue;
                const auto a=q[j-1]+left.apply(probe.position()-g.rest[j-1]);
                const auto b=q[j]+right.apply(probe.position()-g.rest[j]);
                const auto w=s.pose.world(along(a,b,probe.arc-(j-1)));
                const double gap=3.1-s.coat.sample(w,3.1);
                if(gap>0.)spread(probe.arc,w,gap);
            }
            int count=3+int(length[j]/25.);
            // A narrow wisp can straddle a raised binding. Refine the
            // swept centre wherever its radius is below a voxel width.
            if(larger(width[j-1],width[j])<s.coat.pitch)count+=int(.55*length[j]/s.coat.pitch);
            for(int sub=1;sub<=count;++sub){
                const double t=double(sub)/count;
                const auto p=along(q[j-1],q[j],t);
                auto w=s.pose.world(p);
                const double radius=width[j-1]+t*(width[j]-width[j-1]);
                double gap=radius+2.6-s.coat.sample(w,radius+6.6+arch);
                if(sub<count&&gap> -arch-4.){
                    const auto visible=s.pose.world(p+bow*(t*(1.-t)));
                    const double extra=radius+2.6-s.coat.sample(visible,radius+2.6);
                    if(extra>gap){gap=extra;w=visible;}
                }
                if(gap>0)spread(j-1.+t,w,gap);
            }
        }
        for(int k=1;k<knots;k++)q[k]=fit(s,q[k-1],q[k]+pushes[k],k);
    }
    // Implicit angular springs couple adjacent offsets and velocities.
    // The root is prescribed. Solve the three components together in O(n).
    void bend(Point* trial,double dt,const Surface& s)const{
        const double elastic=18.*18.*s.stiffness*dt*dt;
        const double viscous=12.*__builtin_sqrt(s.drag)*dt;
        const double off=elastic+viscous;
        Point rhs[knots]{};
        double factor[knots]{};
        for(int j=1;j<knots;j++){
            auto equilibrium=[&](int k){return support[k]*elastic+g.q[k]*viscous;};
            const bool more=j<knots-1;
            const double inv=1./(1.+(more?2.:1.)*off-off*factor[j-1]);
            Point target=trial[j]+(equilibrium(j)-equilibrium(j-1));
            if(more)target=target+(equilibrium(j)-equilibrium(j+1));
            rhs[j]=(target+(j==1?trial[0]:rhs[j-1])*off)*inv;
            factor[j]=off*inv;
        }
        trial[knots-1]=rhs[knots-1];
        for(int j=knots-2;j>0;--j)trial[j]=rhs[j]+trial[j+1]*factor[j];
    }
    void advance(const Surface& s,double dt,Stats& stats,bool initial=false){
        if(!g.mobile)return;
        if(parent)follow(s,initial);else equilibrate(s,dt,initial);
        const auto& pose=s.pose;
        Point trial[knots];trial[0]=anchor;
        const HairMaterial material(ribbon()?0.:s.hold,g.seed);
        auto air=pose.local(pose.wind)*(1000.*s.windScale);
        for(int j=1;j<knots;++j){
            const double t=double(j)/(knots-1);
            if(pinned(j)){trial[j]=g.rest[j];continue;}
            const auto q=initial?support[j]:g.q[j]+transport[j],r=q-pose.pivot,v=g.vel[j];
            const double a=pose.acceleration,w=pose.rate;
            Point rigid{-w*r.y,w*r.x,0};
            Point inertial{a*r.y+w*w*r.x+2*w*v.y,-a*r.x+w*w*r.y-2*w*v.x,0};
            const double free=freedom*smooth01((t-.055)/.80)*material.mobility();
            const double loose=g.zone==portrait::Loose&&!parent?
                smooth01((g.span-180.)/240.)*(1.-s.hold)*t:0.;
            const double delay=(ribbon()?.025:.058)*t*smooth01(g.span/365.);
            g.impulse[j]=along(g.impulse[j],limit(inertial,64000.),dt/(dt+delay));
            Point localAir=air;
            const auto tangent=axis(g.q[j]-g.q[j-1]);
            const auto world=pose.world(q);
            if(squared(air)>1.e-9){
                // Shield leeward locks. Parallel air slides past a fibre
                // more easily than a flow normal to its tangent.
                const auto upwind=q-axis(air)*52.;
                const double wake=.42+.58*smooth01((s.skin.sample(upwind,24.)+10.)/34.);
                localAir=(air-tangent*(.72*dot3(air,tangent)))*
                    (wake*material.exposure(pose.time,world.x,world.y,world.z));
            }
            const auto drag=(localAir*(1.-.18*loose)-rigid-v)*(ribbon()?3.5:parent?2.9:2.48);
            // Finite rotations progressively tension a curved bundle.
            const double reach=parent?8.+.12*t*g.span:24.+.295*t*g.span;
            const double bendRatio=squared(support[j]-q)/(reach*reach);
            const double k=omega*material.frequency()*(1.-.115*loose)*__builtin_sqrt(s.stiffness*(1.+bendRatio*bendRatio))*(1.42-.42*t);
            const auto force=(g.impulse[j]+drag)*free+(support[j]-q)*(k*k);
            const auto delta=(v*dt+force*(dt*dt))*(1./(1.+2.*damping*material.friction()*(1.-.12*loose)*s.drag*k*dt+k*k*dt*dt));
            trial[j]=initial?q:q+limit(delta,smaller(16.,length[j]*.45));
        }
        if(!initial){
            if(!tied()&&draped)bend(trial,dt,s);
            g.relax(trial,length);
            ++stats.attempts;
            for(int j=1;j<knots;j++)if(squared(g.history[j].applied)>0){++stats.accepted;break;}
        }
        Point next[knots];
        if(tied()){
            for(int j=0;j<knots;j++)next[j]=g.rest[j];
            g.fitSpan(next,trial,0,knots-1);
            g.fitSpan(next,trial,0,5);
            g.fitSpan(next,trial,3,knots-1);
        }else{
            for(int j=0;j<knots;j++)next[j]=trial[j];
            resolve(s,next);
            if(draped)resolve(s,next);
        }
        for(int j=1;j<knots;j++){
            auto v=(next[j]-g.q[j]-transport[j])*(1./dt);
            g.vel[j]=initial||pinned(j)?Point{}:limit(v,1850.);
            g.q[j]=next[j];
        }
    }
    void measure(const Surface& s,Stats& stats)const{
        for(int j=0;j<knots;j++){
            if(pinned(j))stats.root=larger(stats.root,mag(g.q[j]-(j?g.rest[j]:anchor)));
            if(j)stats.stretch=larger(stats.stretch,magnitude(mag(g.q[j]-g.q[j-1])-length[j]));
            stats.speed=larger(stats.speed,mag(g.vel[j]));
            if(!pinned(j))stats.scalpLoss=larger(stats.scalpLoss,headLimit[j]-s.skin.sample(g.q[j]));
            if(j)for(int k=1;k<=4;k++){
                Point q=along(g.q[j-1],g.q[j],k*.25);
                if(q.z< -32.)stats.coatDepth=larger(stats.coatDepth,-s.coat.sample(s.pose.world(q)));
            }
        }
    }
    void pack(Point eye,float* out)const{
        for(int j=0;j<knots;j++,out+=8){
            const auto rot=hasChildren?parentTurn(j):turnAt(j);
            const auto delta=(eye+g.q[j]-rot.apply(eye+g.rest[j]))*.001;
            out[0]=float(rot.x);out[1]=float(rot.y);out[2]=float(rot.z);out[3]=float(rot.w);
            out[4]=float(delta.x);out[5]=float(delta.y);out[6]=float(delta.z);out[7]=0;
        }
    }
};
} // namespace ain::nedo::groom
