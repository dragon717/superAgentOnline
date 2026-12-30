#pragma once
#include "Performance.h"
#include "People/Scalp.h"
#include "Play/ResidentStrands.h"

namespace ain::people {
// The fitted player mesh stores the fall as a skinned surface, without per-resident
// guides. Use a continuous strip of guide curves across its back and retain
// the authored position of each strand relative to that strip.
struct TravelerHair {
    Scalp crown;
    static constexpr int width=11,rows=portrait::knots;
    static constexpr double root=1.345,drop=.56,dt=1./60.;
    struct Strip {
        portrait::Guide guide;
        V sample[rows]{},base[rows]{},step[rows]{},motion[rows]{},offset[rows]{};
    };
    std::vector<Strip> strips;
    double time=-1.,clock=0.;
    V head{},pelvis{},rootTravel{};
    int armour=-1;
    // Bind only the freely hanging portion, once per loaded asset. The
    // topological edges are taken from the shipped mesh, not a reference GLB.
    struct Binding {
        struct Edge {unsigned a,b;double rest;};
        struct Knot {unsigned vertex;V rest;double free;};
        std::vector<Knot> knots;
        std::vector<Edge> edges;
        template<class Points> void build(const Points& points,const std::vector<uint32_t>& faces){
            knots.clear();edges.clear();
            std::vector<unsigned> index(points.size(),~0u);
            for(unsigned k=0;k<points.size();k++){
                const auto& v=points[k];
                if(v.part!=2 || v.pos.z>root+.065)continue;
                index[k]=unsigned(knots.size());
                knots.push_back({k,{v.pos.x,v.pos.y,v.pos.z},smooth((root-v.pos.z)/.058)});
            }
            for(size_t i=0;i<faces.size();i+=3)for(int k=0;k<3;k++){
                const auto a=index[faces[i+k]],b=index[faces[i+(k+1)%3]];
                if(a==~0u||b==~0u||a==b||knots[a].free+knots[b].free==0.)continue;
                edges.push_back({a,b,length(knots[a].rest-knots[b].rest)});
            }
            // Propagate load from the planted scalp to the tips.
            for(auto& e:edges)if(knots[e.a].rest.z<knots[e.b].rest.z)std::swap(e.a,e.b);
            std::sort(edges.begin(),edges.end(),[&](const auto& a,const auto& b){
                return knots[a.b].rest.z>knots[b.b].rest.z;
            });
        }
    };
    struct SurfacePoint {V position{},bind{},normal{},old{},turn{};int n=0;};
    std::vector<SurfacePoint> skin;
    double rendered=-1.;
    void transfer(const Binding& binding,Mesh& mesh,unsigned start,double floor,double now){
        const double elapsed=now-rendered;
        const bool fresh=rendered<0.||elapsed<0.||elapsed>.16||skin.size()!=binding.knots.size();
        skin.resize(binding.knots.size());
        const double retain=fresh?0.:std::exp(-34.8*elapsed);
        for(size_t i=0;i<skin.size();++i){
            const auto& k=binding.knots[i];auto& a=skin[i];
            auto& v=mesh.vertices[start+k.vertex];
            if(!fresh && elapsed==0.){
                v.position=a.position;v.normal=a.normal;continue;
            }
            // Bound only relative slip. Character locomotion is not a
            // simulation error and must not detach the hair from its roots.
            a.old=a.position+rootTravel+clampLength(v.position-a.bind-rootTravel,elapsed*2.7);
            a.bind=v.position;a.turn={};a.n=0;
            a.position=a.bind+displacement(k.rest);
            a.position=a.position+(a.old-a.position)*(retain*k.free);
            if(k.free>0.)a.position.z=std::max(a.position.z,floor+.006);
        }
        if(!fresh && elapsed==0.)return;
        rendered=now;
        for(int it=0;it<8;it++){
            for(auto& e:binding.edges){
                auto& a=skin[e.a];auto& b=skin[e.b];
                V d=b.position-a.position;
                double l2=dot(d,d),cap=e.rest*1.045+.00018;
                if(l2<=cap*cap){
                    // Restore thickness first, then finish on extension only.
                    if(it>=4 || l2>=e.rest*e.rest*.64 || l2<1.e-14)continue;
                    cap=e.rest*.8;
                }
                double u=binding.knots[e.a].free,v=binding.knots[e.b].free;
                if(binding.knots[e.a].rest.z-binding.knots[e.b].rest.z>.35*e.rest)u*=.05;
                V pull=d*((1.-cap/std::sqrt(l2))/(u+v));
                a.position=a.position+pull*u;b.position=b.position-pull*v;
            }
            for(size_t i=0;i<skin.size();++i)if(binding.knots[i].free>0.){
                auto& p=skin[i];
                if(!fresh && !it)p.position=p.old+clampLength(p.position-p.old,elapsed*.87);
                p.position.z=std::max(p.position.z,floor+.006);
            }
        }
        // Transport the authored normals with the mean rotation of incident edges.
        for(auto& e:binding.edges){
            auto& a=skin[e.a];auto& b=skin[e.b];
            V spin=cross(unit(b.bind-a.bind),unit(b.position-a.position));
            a.turn=a.turn+spin;b.turn=b.turn+spin;++a.n;++b.n;
        }
        for(size_t i=0;i<skin.size();++i){
            auto& a=skin[i];auto& v=mesh.vertices[start+binding.knots[i].vertex];
            a.normal=unit(v.normal+cross(a.turn,v.normal)/std::max(1,a.n));
            v.normal=a.normal;v.position=a.position;
        }
    }
    static double blend(V rest){return smooth((root-rest.z)/.205);}
    static double halfWidth(double t){return .109+.099*smooth(t/.61);}
    static V surface(V src,V pos,const Pose& chest,V front,V across,int layer){
        // Preserve the volume, including the authored front strands.
        const double w=blend(src);
        pos=pos+(chest.at(src)-pos)*(.87*w);
        const double back=smooth((-.014-src.y)/.063)*smooth((1.357-src.z)/.164);
        return pos-front*(back*(.075+.012*layer))-across*(back*src.x*.19);
    }
    // Carry a loose temple lock over the same moving garment as the belt
    // and sleeves. Work in the chest frame, preserving the frozen scalp.
    static V clearLining(V src,V position,const BodyPose& pose,int layer){
        if(src.z>=root || src.y<-.055)return position;
        const double attachment=smooth((root-src.z)/.115)*smooth((src.y+.055)/.036);
        const double rise=sat((src.z-.975)/.315);
        const double belt=1.-smooth((std::abs(src.z-.981)-.021)/.108);
        const double bust=std::sin(pi*rise);
        const V axis=pose.hip+(pose.neck-pose.hip)*sat((src.z-.869)/.419);
        V v=pose.chest.local(position-axis);
        const double x=.156+.021*belt+.018*layer;
        const double y=.132+.022*bust+.012*belt+.024*layer;
        const double tilt=smooth((root-src.z)/.17);
        const double sign=src.x<0.?-1.:1.;
        const double f=std::clamp(std::abs(src.x*.71+v.x*.29)/x,.0,.984);
        const double target=y*std::sqrt(std::max(0.,1.-f*f));
        const double shoulder=smooth((src.z-1.038)/.217);
        const double guide=(.119+.027*shoulder+.021*layer)*smooth((1.357-src.z)/.148);
        const double contact=std::max(target,guide*(1.-.18*belt));
        // The face-side strands can slide tangentially. Move them along
        // their own side of the shirt, never across the neck or under the belt.
        const double lateral=smooth((x+.079-std::abs(v.x))/.102);
        const double torso=smooth((dot(pose.chest.z,pose.pelvis.z)-.55)/.45);
        const double approach=smooth((v.y+.116)/.151)*attachment*lateral*(.63+.37*torso);
        if(v.y>=contact || approach<.0001)return position;
        const double clearance=contact-v.y;
        const double retreat=.167*std::tanh(clearance/.167);
        return position+pose.chest.world({-sign*.075*tilt*retreat,retreat,0.})*approach;
    }
    static portrait::Point mm(V v){return {v.x*1000.,v.y*1000.,v.z*1000.};}
    static V metres(portrait::Point v){return {v.x*.001,v.y*.001,v.z*.001};}
    // Keep a planted root. A tip reaching the floor slides laterally along
    // the segment's sphere instead of flattening the whole lock onto a plane.
    static V floorSlide(V base,V next,double radius,double floor,V side){
        V d=next-base;
        if(length(d)<1.e-9)return base;
        V projected=base+unit(d)*radius;
        if(projected.z>=floor)return projected;
        const double h=std::clamp(floor-base.z,-radius,radius);
        auto tangent=flat(d);
        if(length(tangent)<1.e-6)tangent=flat(side);
        return base+unit(tangent)*std::sqrt(std::max(0.,radius*radius-h*h))+Z*h;
    }
    void advance(const Pose& skull,const Pose& chest,const BodyPose& pose,V front,int layer,
                 double floor,double now,V wind,double wet){
        const double elapsed=now-time;
        bool reset=time<0.||elapsed<0.||elapsed>.16||layer!=armour||length(head-pose.eyes)>.65;
        if(!reset&&elapsed==0.)return;
        rootTravel=reset?V{}:pose.hip-pelvis;pelvis=pose.hip;
        if(reset){strips.assign(width,Strip{});clock=0.;rendered=-1.;}
        else clock+=elapsed;
        const int steps=int(clock/dt+1.e-8);
        clock=std::max(0.,clock-steps*dt);
        for(int i=0;i<width;i++){
            auto& s=strips[i];
            const double f=2.*i/(width-1)-1.;
            V goal[rows];
            for(int j=0;j<rows;j++){
                double t=double(j)/(rows-1);
                V src{f*halfWidth(t),-.105-.097*t+.034*f*f,root-t*drop};
                goal[j]=surface(src,skull.at(src),chest,front,pose.chest.x,layer);
                if(reset)s.sample[j]=s.base[j]=goal[j];
            }
            for(int k=0;k<steps;k++){
                const double phase=sat(1.-(clock+(steps-1-k)*dt)/elapsed);
                V target[rows],old[rows];
                portrait::Point trial[rows];double lengths[rows]{};
                for(int j=0;j<rows;j++){
                    const double t=double(j)/(rows-1),free=smooth(t);
                    target[j]=s.sample[j]+(goal[j]-s.sample[j])*phase;
                    old[j]=s.base[j]+s.offset[j];
                    const V carried=target[j]-s.base[j];
                    const V kick=clampLength(s.motion[j]-carried,.032);
                    const V air=clampLength(wind-carried/dt,9.);
                    const V load=(pose.chest.z-Z)*9.81+air*(1.27/(1.+wet));
                    const V accel=load*free-s.offset[j]*(328.-231.*free);
                    const V travel=s.step[j]*(.83-.062*wet)+kick*(.66*free)+accel*(dt*dt);
                    trial[j]=mm(target[j]+s.offset[j]+travel);
                    if(j)lengths[j]=1000.*length(target[j]-target[j-1]);
                    s.motion[j]=carried;s.base[j]=target[j];
                }
                s.guide.relax(trial,lengths);
                V base=target[0];
                for(int j=1;j<rows;j++){
                    const double t=double(j)/(rows-1);
                    V move=metres(trial[j])-target[j];
                    // The coat blocks inward travel. Tangential motion and
                    // separation from the back remain independent.
                    move=move-front*std::max(0.,dot(move,front)-(.004+.009*t));
                    const V proposed=target[j]+clampLength(move,.009+.119*t);
                    const V next=floorSlide(base,proposed,lengths[j]*.001,floor+.015,-front);
                    s.step[j]=clampLength(next-old[j]-s.motion[j],.035);
                    s.offset[j]=next-target[j];
                    base=next;
                }
            }
            for(int j=0;j<rows;j++)s.sample[j]=goal[j];
        }
        time=now;head=pose.eyes;armour=layer;
    }
    V displacement(V src)const{
        if(strips.empty())return {};
        const double t=sat((root-src.z)/drop);
        const double x=sat(.5+.5*src.x/halfWidth(t))*(width-1),y=t*(rows-1);
        const int i=std::min(width-2,int(x)),j=std::min(rows-2,int(y));
        auto sample=[&](int k){
            auto& p=strips[k].offset;
            return p[j]+(p[j+1]-p[j])*(y-j);
        };
        return (sample(i)*(1.-(x-i))+sample(i+1)*(x-i))*
            (smooth(t/.22)*smooth((.012-src.y)/.079));
    }
};
} // namespace ain::people
