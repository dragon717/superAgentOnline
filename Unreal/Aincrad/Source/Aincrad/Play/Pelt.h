#pragma once
#include "Draw.h"
#include "Gait.h"
namespace ain::play {
struct PigLayers {
    std::vector<size_t> torso;
    size_t head=0,legs=0,tail=0;
};
struct PigFrame {
    PigLayers* layers=nullptr;
    V center{},advance{0,1,0},rightSide{1,0,0};
    double coatRange=0;
    double dip=0.,sway=0.,heave=0.,lean=0.,age=0.,clock=0.,stride=0.,fall=0.;
    Pace pace=Pace::Stand;
    Skeleton rig{};
    V position(V p)const {
        double z=p.z-.488;
        V q{p.x*std::cos(lean)-z*std::sin(lean),p.y,z*std::cos(lean)+p.x*std::sin(lean)};
        return center+rightSide*q.x+advance*q.y+Z*(q.z+.488);
    }
    Basis sideFrame()const{return {rightSide,advance,Z};}
};
using Rib=af::animal::Rib;
inline Rib profile(double y){return afedit::boarBack.sample(y);}
inline V peltRest(double y,double phi){
    Rib r=profile(y);
    double lateral=std::cos(phi),z=std::sin(phi);
    double forwardLength=y-.131*smooth((y-.60)/.45);
    return {lateral*r.width*(1.-.086*z),forwardLength,.5*(r.top+r.bottom+(r.top-r.bottom)*z)};
}
inline V peltPosition(const PigFrame& pose,double y,double phi){
    return pose.position(pose.rig.skin(peltRest(y,phi)));
}
inline V headSite(const PigFrame& b,double x,double y,double z){
    return b.position(b.rig.skin({x,y-.131*smooth((y-.60)/.45),z}));
}
void quadruped(Model&,const PigFrame&,const Boar&);
} // namespace ain::play
