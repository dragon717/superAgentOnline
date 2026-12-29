#pragma once
#include "Sleeves.h"
#include "People/Performance.h"
namespace ain::wear {
using play::Basis;
struct LinkBody{
    V a{},b{};double base=0,end=0,boot=0;
    double radius(double u)const{
        double r=base+(end-base)*u;
        if(boot<=0.)return r;
        // The high part of the boot and its two rolled edges sit well
        // outside the tapered shin. Keep the same profile as Tailor::boots.
        double t=1.-u;
        double leather=.041+.021*std::exp(-16.*(t-.617)*(t-.617))+.008*ease(t/.29);
        return std::max(r,(leather+.010)*boot);
    }
    double project(V& at,double skin,V fallback)const{
        V ab=b-a;double u=clip(dot(at-a,ab)/std::max(.00001,dot(ab,ab)));
        V delta=at-a-ab*u;
        const double distance2=dot(delta,delta);
        if(boot>0.){
            // Evaluate the leather profile only inside the widest boot ring.
            const double outer=std::max({base,end,boot*.080})+skin;
            if(distance2>=outer*outer)return 0.;
        }
        double r=radius(u)+skin;
        if(distance2>=r*r)return 0;
        double mag=std::sqrt(distance2);
        V n=mag>.000001?delta/mag:fallback;
        at=at+n*(r-mag);return r-mag;
    }
};
struct Support {
    Basis basis;
    V hip{};
    std::array<LinkBody,10> links{};
    unsigned n=0;
    V arm[2][3]{};V armFront{0,1,0};
    double floorZ=0.,pad=0.;
    V world(V p)const{return hip+basis.world(p);}
    V local(V p)const{return basis.local(p-hip);}
    static Support interpolate(const Support& a,const Support& b,double t){
        if(t>=1.-1.e-9 || a.n!=b.n)return b;
        const auto mix=[t](V f,V g){return f+(g-f)*t;};
        Support result=b;
        result.hip=mix(a.hip,b.hip);
        V x=unit(mix(a.basis.x,b.basis.x)),z=unit(cross(x,mix(a.basis.y,b.basis.y)));
        if(length(z)<.99)return b;
        result.basis={x,cross(z,x),z};
        result.floorZ=a.floorZ+(b.floorZ-a.floorZ)*t;
        result.armFront=unit(mix(a.armFront,b.armFront));
        for(unsigned i=0;i<b.n;++i){
            result.links[i].a=mix(a.links[i].a,b.links[i].a);
            result.links[i].b=mix(a.links[i].b,b.links[i].b);
        }
        for(int j=0;j<2;++j)for(int i=0;i<3;++i)
            result.arm[j][i]=mix(a.arm[j][i],b.arm[j][i]);
        return result;
    }
    void add(V a,V b,double r,double t){if(n<links.size())links[n++]={a,b,r,t};}
    static LinkBody seat(V hip,const Basis& pelvis,double scale,bool light){
        V c=hip-pelvis.y*(light?.032:.023)*scale-pelvis.z*.019*scale;
        double r=(light?.101:.091)*scale;
        return {c-pelvis.x*.047*scale,c+pelvis.x*.047*scale,r,r};
    }
    static Support forPose(const people::BodyPose& b,bool light,Harness kit,double floor=0.){
        Support f;f.hip=b.hip;f.basis=b.pelvis;f.floorZ=floor;
        auto& p=b.pelvis;double s=b.scale;
        f.armFront=b.chest.y;
        for(int j:{0,1}){f.arm[j][0]=b.shoulder[j];f.arm[j][1]=b.elbow[j];f.arm[j][2]=b.wrist[j];}
        double base=light?.098:.089;
        double casing=kit.at(Zone::Knee)==Layer::Plate?.019:kit.at(Zone::Knee)==Layer::Quilted?.009:0.;
        double hipGuard=kit.at(Zone::Thigh)==Layer::Plate?.026:kit.at(Zone::Thigh)==Layer::Quilted?.014:0.;
        f.pad=hipGuard;
        for(int j:{0,1}){
            f.add(b.thigh[j],b.knee[j],s*(base+hipGuard*.65),s*(.066+casing*1.11));
            f.add(b.knee[j],b.ankle[j],s*(.055+casing),s*(.047+.42*casing));
            f.links[f.n-1].boot=s;
            f.add(b.ankle[j],b.toe[j],.049*s,.032*s);
        }
        f.links[f.n++]=seat(b.hip,p,s,light);
        f.add(b.hip-p.y*.006*s,b.hip+p.z*.135*s,(light?.086:.08)*s,(light?.061:.063)*s);
        // The outside forearm presses onto a coat. It may indent the free
        // panel, but cannot be projected radially through the pinned waist.
        for(int j:{0,1})f.add(b.elbow[j],b.wrist[j],(.034+casing*.64)*s,.029*s);
        return f;
    }
    // A folded panel cannot pass through a gap narrower than its rolled
    // edges. Before opposite thigh normals fight, carry the nearby fabric
    // along their shared tangent. Widening the gap releases it continuously.
    void pinch(V& pt,V outside)const{
        if(n<4)return;
        const auto& left=links[0];const auto& right=links[3];
        V top=(left.a+right.a)*.5,ray=(left.b+right.b)*.5-top;
        double span=dot(ray,ray);
        if(span<.01)return;
        double t=dot(pt-top,ray)/span;
        if(t<.12||t>1.04)return;
        t=clip(t);
        const V a=left.a+(left.b-left.a)*t,b=right.a+(right.b-right.a)*t;
        const V across=b-a;
        const double w=dot(across,across);
        const double r=.5*(left.radius(t)+right.radius(t))+.006;
        if(w<.00001||w>(2.*r+.08)*(2.*r+.08))return;
        const double u=dot(pt-a,across)/w;
        if(u<=0.||u>=1.)return;
        V back=unit(cross(ray,across));
        if(dot(back,basis.y)>0.)back=-back;
        if(dot(outside,back)<.27)return;
        double h=dot(pt-a,back);
        if(h>=r||h< -r*.46)return;
        const double blend=ease((2.*r+.08-std::sqrt(w))/.080)*ease(4.*u*(1.-u));
        pt=pt+back*((r-h)*blend);
    }
    // Clip an opening pleat against the contact planes at its current side
    // of each limb. A second positional projection alone can jump through
    // the centre of a leg and put the two edges on opposite sides.
    V slide(V at,V move,V fallback)const{
        for(unsigned i=0;i<std::min(n,8u);++i){
            const auto& link=links[i];
            V axis=link.b-link.a;
            double u=clip(dot(at-link.a,axis)/std::max(.00001,dot(axis,axis)));
            V d=at-link.a-axis*u;
            double r=link.radius(u)+.004;
            double dist=length(d);
            if(dist<1.e-8)continue;
            V outward=d/dist;
            double inward=std::max(0.,-dot(move,outward)-std::max(0.,dist-r));
            move=move+outward*inward;
        }
        V end=at+move;
        contact(end,.004,fallback,3);
        return end;
    }
    double contact(V& x,double gap,V normal,int count=1)const{
        double largest=0.;
        for(int k=0;k<count;k++){
            double dist=0;
            for(unsigned i=0;i<n;++i){
                const auto& link=links[i];
                double d=std::max({link.base,link.end,link.boot*.080})+gap;
                if(x.z<std::min(link.a.z,link.b.z)-d||x.z>std::max(link.a.z,link.b.z)+d)continue;
                if(x.x<std::min(link.a.x,link.b.x)-d||x.x>std::max(link.a.x,link.b.x)+d)continue;
                if(x.y<std::min(link.a.y,link.b.y)-d||x.y>std::max(link.a.y,link.b.y)+d)continue;
                if(i>=8){
                    V projected=x;
                    if(count==1&&link.project(projected,gap,normal)>0.){
                        double inward=std::min(.0029,std::max(0.,dot(x-projected,normal)));
                        x=x-normal*inward;
                    }
                }else dist=std::max(dist,link.project(x,gap,normal));
            }
            if(x.z<floorZ+gap){dist=std::max(dist,floorZ+gap-x.z);x.z=floorZ+gap;}
            largest=std::max(largest,dist);
            if(dist<.000002)break;
        }
        return largest;
    }
};
// Hinge at the centre of the rear waistband. The knee can lift the
// front without lifting the back or stretching the fixed waistline.
// The very same rigid transform drives the visible belt and coat opening.
struct Waist {
    double cosine=1.,sine=0.,hinge=0.,pivot=0.;
    V offset(V local)const{
        double y=local.y-hinge,z=local.z-pivot;
        return {0.,(cosine-1.)*y-sine*z,sine*y+(cosine-1.)*z};
    }
    V turn(V v)const{return {v.x,cosine*v.y-sine*v.z,sine*v.y+cosine*v.z};}
    void fit(const Pattern& p,const Support& body){
        hinge=p.cut.centre-p.cut.waistY;
        pivot=p.cut.aboveHip;
        auto clear=[&](double angle){
            cosine=std::cos(angle);sine=std::sin(angle);
            for(int panel=0;panel<4;++panel)for(int i=0;i<p.cut.guides;i++){
                const auto& v=p.vertices[p.at(panel,i,0)];
                V pt=body.world(v.initial+offset(v.initial));
                for(unsigned j:{0u,3u})if(j<body.n && body.links[j].project(pt,.009,v.normal)>0.)return false;
            }
            return true;
        };
        if(clear(0.))return;
        // The rear padding bounds travel in an extreme fold. Measure
        // penetration against the resulting pins as well as free vertices.
        double low=0.,high=.8;
        for(int k=0;k<11;++k){
            double mid=(low+high)*.5;
            if(clear(mid))high=mid;else low=mid;
        }
        clear(high);
    }
};
struct Cloth {
    Waist belt;
    Pattern pattern;
    Relax optimizer,extension;
    Tension tension;
    Sleeve sleeves[2][2];
    std::vector<V> x,prev,goals,localBase,prevGoals,normal,work;
    std::vector<double> lagrange;
    bool trained=true,ready=false;
    Support last{},input{};
    V lastWind{};
    double lastWet=0.,activity=1.;
    unsigned steps=0,resets=0;
    double clock=0,peakStretch=0,seamGap=0,bodyDepth=0,hemOffset=0,anchorError=0;
    double maxTravel=0,lowest=10;
    static constexpr double dt=1./60.;
    bool cut(const Tailoring& draft){
        if(!pattern.build(draft))return false;
        auto n=pattern.vertices.size();
        x.resize(n);prev.resize(n);goals.resize(n);prevGoals.resize(n);localBase.resize(n);normal.resize(n);work.resize(n);
        lagrange.resize(pattern.links.size());
        reset();return true;
    }
    void reset(){
        ready=false;clock=0;steps=0;activity=1.;maxTravel=0;lowest=10.;
        optimizer.reset(pattern);extension.reset(pattern);tension.build(pattern,1.010);
        for(auto& arm:sleeves)for(auto& s:arm)s.reset();
    }
    void anchors(const Support& body){
        belt.fit(pattern,body);
        for(unsigned i=0;i<x.size();i++){
            const auto& v=pattern.vertices[i];
            auto& l=body.links[v.side*3];V dir=unit(l.b-l.a),front=body.basis.y,up=body.basis.z;
            double f=v.v;double weight=clip(dot(front,v.normal.x*body.basis.x+v.normal.y*front)+.06);
            double ahead=std::max(0.,dot(dir,front)),rear=std::max(0.,-dot(dir,front));
            double lift=clip(1.+dot(up,dir));
            double y=std::max(0.,-v.initial.z+.034);
            V attachment=v.initial;attachment.z=pattern.cut.aboveHip;
            V pt=body.world(v.initial+belt.offset(attachment)*(1.-ease(f)));
            V n=body.basis.world(v.normal);
            V carry=front*(weight*y*ahead*.919)+up*(lift*y*weight*.86);
            carry=carry-front*(clip(-v.normal.y)*y*rear*.86);
            carry=carry+body.basis.x*((v.side?1.:-1.)*lift*(.062+.052*weight)*ease(f));
            if(v.panel%2==1){
                pt=pt+(up-play::Z)*(std::max(0.,-v.initial.z)*ease(f)*.84);
                carry=carry*(.89-.31*f);
            }
            pt=pt+carry+n*(ease(f*4.)*body.pad);
            goals[i]=pt;normal[i]=n;localBase[i]=body.world(v.initial);
            if(!v.mobile)x[i]=pt;
        }
    }
    void elastic(bool reverse,double wet){
        constexpr double compliance[]={.0000008,.000003,.000092,.00055,0.};
        for(size_t e=0;e<pattern.links.size();e++){
            auto k=reverse?pattern.links.size()-1-e:e;
            const auto& l=pattern.links[k];
            const double a=pattern.vertices[l.a].mobile,b=pattern.vertices[l.b].mobile;
            if(a+b<=0)continue;
            V q=x[l.a]-x[l.b];double d=length(q);
            if(d<.0000000001)continue;
            double alpha=compliance[unsigned(l.type)]*(1.+.43*wet)/(dt*dt);
            double increment=(-(d-l.natural)-alpha*lagrange[k])/(a+b+alpha);
            lagrange[k]+=increment;
            V correction=q*(increment/d);
            x[l.a]=x[l.a]+correction*a;x[l.b]=x[l.b]-correction*b;
        }
    }
    // A doubled hem has a finite bending radius. Limit the change of
    // tangent across three consecutive nodes of the free rear quarter.
    // The correction is internal: its three impulses sum to zero.
    void bendHem(bool reverse){
        const auto& cut=pattern.cut;
        if(cut.backSeam>=cut.back)return;
        const int lastGuide=cut.guides-1;
        for(int side:{1,3})for(int row=1;row<cut.rows;++row){
            const unsigned end=pattern.at(side,lastGuide,row);
            if(pattern.vertices[end].y<=cut.backSeam)continue;
            const double load=ease((pattern.vertices[end].y-cut.backSeam)/.112);
            for(int i=1;i<lastGuide-1;++i){
                const auto k=pattern.at(side,reverse?lastGuide-i:i+1,row);
                const V a=x[k]-x[k-1],b=x[k+1]-x[k];
                const double h=std::max(.0001,length(a)+length(b));
                const V curvature=b-a;
                const double angle=length(curvature)/h;
                if(angle<.13)continue;
                const V delta=bounded(curvature*((1.-.13/angle)*load/6.),.004);
                x[k-1]=x[k-1]-delta;
                x[k]=x[k]+delta*2.;
                x[k+1]=x[k+1]-delta;
            }
        }
    }
    void closeSeams(const Support& body){
        for(auto [a,b]:tension.joins)x[a]=x[b]=(x[a]+x[b])*.5;
        // At the kick pleat the two seam allowances carry a few millimetres
        // of thickness. Keep their unstitched edges on opposite sides.
        const auto& d=pattern.cut;
        for(int j=1;j<d.rows;j++){
            unsigned l=pattern.at(1,d.guides-1,j),r=pattern.at(3,d.guides-1,j);
            double q=pattern.vertices[l].y-d.backSeam;
            if(q<=0.)continue;
            const double open=dot(pattern.vertices[r].initial-pattern.vertices[l].initial,play::X);
            const double gap=std::max(.0045+.017*ease(q/.17),open*.86);
            double move=.5*std::max(0.,gap-dot(x[r]-x[l],body.basis.x));
            if(move>0.){
                x[r]=body.slide(x[r],body.basis.x*move,normal[r]);
                x[l]=body.slide(x[l],body.basis.x*(-move),normal[l]);
            }
        }
    }
    void collision(const Support& body,int depth,bool centers){
        for(size_t i=0;i<x.size();++i)if(pattern.vertices[i].mobile){
            const auto& v=pattern.vertices[i];
            if(v.panel%2==1 && v.normal.y<-.45)body.pinch(x[i],normal[i]);
            body.contact(x[i],.006,normal[i],depth);
        }
        if(!centers)return;
        const auto& d=pattern.cut;
        for(int p=0;p<4;p++)for(int j=1;j<d.rows;j++)for(int i=1;i<d.guides;i++){
            unsigned a=pattern.at(p,i,j),b=a-d.guides;
            V mid=(x[a]+x[b]+x[a-1]+x[b-1])*.25,adjust=mid;
            if(body.contact(adjust,.004,normal[a])<.00001)continue;
            V delta=bounded(adjust-mid,.041)*(j==1?1.99:1.);
            for(auto k:{a,b,a-1,b-1})if(pattern.vertices[k].mobile)x[k]=x[k]+delta;
        }
    }
    // Overlapping thighs can trap a guide even in an upright turn. A hip,
    // a tucked thigh and the floor can also form a concave pocket.
    // Resolve a trapped guide along the nearest open ray. Use one result
    // for both ends of a stitch and move the velocity reference with it.
    void freeTrapped(const Support& body){
        auto hard=body;
        hard.n=std::min(8u,body.n);
        for(unsigned i=0;i<x.size();i++){
            if(!pattern.vertices[i].mobile)continue;
            V test=x[i];
            if(hard.contact(test,.0009,normal[i])<.00002)continue;
            V next=test;
            if(hard.contact(next,.0009,normal[i],3)>.00002){
                V origin=x[i],best=next;
                // The closest exit from a pinch may be on the opposite side
                // of the thigh from the rest of the panel. Include the cost
                // of pulling adjacent threads through it.
                V neighbours{};
                for(auto& e:tension.bounds)if(i==e.i||i==e.j)
                    neighbours=neighbours+unit(x[i==e.i?e.j:e.i]-origin);
                double cost=1.e9;
                for(int d=-3;d<12;++d){
                    V axis=d==-3?unit(neighbours):d==-2?normal[i]:d==-1?play::Z:play::radial(d*pi/6.);
                    V pos=origin;
                    for(int k=0;k<24;++k){
                        V checkAt=pos;double depth=hard.contact(checkAt,.0018,normal[i]);
                        if(depth<.000015){
                            double distance=length(pos-origin)+.004*(1.-dot(axis,normal[i]));
                            for(auto& e:tension.bounds)if(i==e.i||i==e.j){
                                V other=x[i==e.i?e.j:e.i];
                                V mid=(other+pos)*.5;
                                distance+=4.*std::max(0.,length(other-pos)-e.span)+
                                    5.*hard.contact(mid,.002,normal[i]);
                            }
                            if(distance<cost){cost=distance;best=pos;}
                            break;
                        }
                        pos=pos+axis*std::max(.002,depth*.88);
                        pos.z=std::max(pos.z,body.floorZ+.004);
                        if(length(pos-origin)>std::min(.36,cost))break;
                    }
                }
                next=best;
            }
            prev[i]=prev[i]+(next-x[i])*.86;x[i]=next;
        }
        for(auto [a,b]:tension.joins)x[b]=x[a];
    }
    void measure(const Support& body){
        peakStretch=seamGap=bodyDepth=hemOffset=anchorError=0.;
        lowest=10.;
        for(size_t k=0;k<x.size();k++){
            auto& v=pattern.vertices[k];V z=x[k];
            if(!v.mobile)anchorError=std::max(anchorError,length(z-goals[k]));
            bodyDepth=std::max(bodyDepth,body.contact(z,0.,normal[k],2));
            if(v.v>.99)hemOffset=std::max(hemOffset,length(x[k]-localBase[k]));
            lowest=std::min(lowest,x[k].z);
        }
        for(const auto& l:pattern.links){
            double d=length(x[l.a]-x[l.b]);
            if(l.type==EdgeKind::Stitch)seamGap=std::max(seamGap,d);
            if(l.type==EdgeKind::Warp||l.type==EdgeKind::Weft)
                peakStretch=std::max(peakStretch,d/l.natural-1.);
        }
    }
    // The XPBD passes can trade a fold for stretch and then undo it on the
    // next tick. On a stationary support, shorten a correction that would
    // climb the local implicit potential. The inertial target includes wind.
    void settleStep(){
        double rate=0.,curve=0.,max2=0.;
        for(size_t i=0;i<x.size();++i){
            V d=x[i]-prev[i];
            rate+=dot(d,work[i]-prev[i]);
            curve+=dot(d,d);
            max2=std::max(max2,dot(d,d));
        }
        if(max2>.000225 || curve<1.e-24)return;
        for(auto& l:pattern.links){
            const V a=prev[l.a]-prev[l.b],b=x[l.a]-x[l.b];
            const double len=length(a);
            if(len<1.e-7)continue;
            const double slope=dot(a,b-a)/len;
            const double k=4.*Relax::stiffness(l.type);
            rate-=k*(len-l.natural)*slope;
            curve+=k*slope*slope;
        }
        double factor=clip(rate/curve);
        factor+=(1.-factor)*std::max(activity,ease((std::sqrt(max2)-.007)/.008));
        if(factor<1.){
            for(size_t i=0;i<x.size();i++)x[i]=prev[i]+(x[i]-prev[i])*factor;
        }
    }
    // Dampen relative motion along structural edges. Uniform translation is a
    // null mode. Filtering velocities, not positions, leaves contact intact.
    void smoothVelocity(){
        for(size_t i=0;i<x.size();++i)work[i]=x[i]-prev[i];
        for(const auto& e:tension.bounds){
            V diff=(work[e.j]-work[e.i])*.19;
            if(pattern.vertices[e.i].mobile)work[e.i]=work[e.i]+diff;
            if(pattern.vertices[e.j].mobile)work[e.j]=work[e.j]-diff;
        }
        for(auto seam:tension.joins)work[seam.second]=work[seam.first];
    }
    void step(const Support& body,V wind={},double wetness=0.,int iterations=12){
        if(x.empty())return;
        if(ready&&length(body.hip-last.hip)>1.5){reset();++resets;}
        double wet=clip(wetness);
        for(int side:{0,1})for(int part:{0,1}){
            V a=body.arm[side][part],b=body.arm[side][part+1];
            auto& piece=sleeves[side][part];
            double len=length(b-a);
            if(len<.001)continue;
            if(!ready||piece.xyz.empty())piece.cut(len,pattern.cut.light,part,pattern.cut.sleeveEase*1000.);
            piece.step(a,b,body.armFront,dt,wind,wet,trained);
        }
        anchors(body);
        if(!ready){
            x=prev=prevGoals=goals;last=body;
            for(int j=0;j<6;j++){
                std::fill(lagrange.begin(),lagrange.end(),0.);
                elastic(j%2,wet);collision(body,2,false);
            }
            closeSeams(body);prev=x;ready=true;
        }
        const V delta=body.hip-last.hip;
        const V relative=bounded(wind-delta/dt,11.);
        for(size_t i=0;i<x.size();i++){
            const auto& q=pattern.vertices[i];
            if(!q.mobile){prev[i]=x[i];continue;}
            double v=q.v;
            V turn=body.basis.world(last.basis.local(x[i]-last.hip))-(x[i]-last.hip);
            V carried=delta+bounded(turn,.126)*(.97-.39*v);
            V adjusted=bounded(goals[i]-prevGoals[i]-carried,.05);
            V inertia=bounded(x[i]-prev[i],.077)*(.91-.028*wet);
            V air=bounded(relative+inertia*(-.35/dt),10.);
            double flow=dot(air,normal[i]);
            V drag=(air*2.61+normal[i]*(flow*std::abs(flow)*.84))*((.26+.74*v)/(1.+.79*wet));
            double spring=(q.panel%2==1?17.:48.)+85.*(1.-v);
            V force=V{0,0,-9.81}+drag+(goals[i]-x[i])*spring;
            if(q.panel%2==1){
                const double nearFloor=ease((body.floorZ+.131-x[i].z)/.14);
                force=force+body.basis.x*((q.side?1.:-1.)*nearFloor*(4.5+2.3*std::cos(q.u*8.))*v)
                       -body.basis.y*(nearFloor*6.35*v)+play::Z*(nearFloor*std::sin(q.u*10.6)*7.);
            }
            double follow=.854-.615*v;
            V old=x[i];
            x[i]=x[i]+bounded(inertia+force*(dt*dt)+carried*follow+adjusted*.49,.147);
            prev[i]=old+carried*follow+adjusted*.30;
        }
        // Changes in the driver must be able to wake a resting fold, even
        // when its incremental potential was locally stationary.
        double change=length(body.hip-last.hip)+std::abs(body.floorZ-last.floorZ);
        for(unsigned i=0;i<body.n;i++){
            const auto& a=body.links[i];const auto& b=last.links[i];
            change=std::max(change,std::max(length(a.a-b.a),length(a.b-b.b)));
        }
        double wake=clip(change/.001+length(wind-lastWind)/.64+std::abs(wet-lastWet)*16.);
        activity=std::max(activity*.94,wake);
        lastWind=wind;lastWet=wet;
        if(activity<1.)work=x;
        if(trained)optimizer.apply(pattern,x);
        std::fill(lagrange.begin(),lagrange.end(),0.);
        for(int it=0;it<iterations;it++){
            elastic((it&1)!=0,wet);
            bendHem((it&1)!=0);
            if(it==0||it==iterations/2||it+1==iterations)collision(body,1,it==iterations-1);
        }
        closeSeams(body);
        constexpr int passes=24;
        for(int k=0;k<passes;k++){
            // Re-evaluate tensile energy after the contact pass. Keep its
            // history separate from the initial elastic prediction. Finish
            // with geometric constraints even if the network rejects a step.
            if(trained && k==passes-3)extension.apply(pattern,x,.0026,true);
            double error=tension.sweep(x,false,1.08);
            if(k%3==2 || error<.0001){
                collision(body,2,k==passes-4);
                closeSeams(body);
                if(error<.0001)break;
            }
        }
        if(activity<1.){
            settleStep();collision(body,2,false);closeSeams(body);
        }
        freeTrapped(body);
        smoothVelocity();
        for(unsigned i=0;i<x.size();i++)if(pattern.vertices[i].mobile){
            V d=work[i];
            if(x[i].z<=body.floorZ+.00601)d=d*.419;
            maxTravel=std::max(maxTravel,length(d));prev[i]=x[i]-bounded(d,.059);
        }
        prevGoals=goals;input=last=body;++steps;
    }
    // One simulation clock for the actor. Rendering a second eye reads x again.
    void advance(const Support& body,double elapsed,V wind={},double wet=0.){
        if(elapsed<=0||!std::isfinite(elapsed))return;
        if(elapsed>.25 || (ready&&length(body.hip-input.hip)>1.5)){
            reset();++resets;step(body,wind,wet);return;
        }
        const auto from=ready?input:body;
        clock+=elapsed;
        while(clock+1.e-10>=dt){
            clock=std::max(0.,clock-dt);
            step(Support::interpolate(from,body,clip(1.-clock/elapsed)),wind,wet);
        }
        input=body;
    }
};
}
