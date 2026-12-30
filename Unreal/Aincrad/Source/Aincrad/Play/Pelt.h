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
inline V profileSite(double y,double phi){
    Rib r=profile(y);
    double lateral=std::cos(phi),z=std::sin(phi);
    double forwardLength=y-.131*smooth((y-.60)/.45);
    const auto& face=afedit::boarFace;
    // A projected nasal bridge gives the eyes a lateral seat instead of
    // placing them on the visible skyline of the forehead.
    const double front=smooth((y-face.eyeY+.147)/.13)*smooth((face.muzzleY-y-.042)/.153);
    forwardLength+=face.bridgeProjection*front*smooth((z-face.eyeRise)/(1.-face.eyeRise));
    return {lateral*r.width*(1.-.086*z),forwardLength,.5*(r.top+r.bottom+(r.top-r.bottom)*z)};
}
inline V peltRest(double y,double phi){
    const auto& face=afedit::boarFace;
    V p=profileSite(y,phi);
    if(std::abs(y-face.eyeY)<.073){
        // Recess the hide beneath each eye without cutting a hole. The
        // coat and all wound marks use this same local surface.
        const double arc=face.eyeOffset(phi);
        const double h=(y-face.eyeY)/.073,v=arc/.322;
        const double pocket=face.socketDepth*smooth((1.-h*h-v*v)/.91);
        p=p-V{std::copysign(.58,p.x),.57,.58}*pocket;
    }
    return p;
}
inline V peltPosition(const PigFrame& pose,double y,double phi){
    return pose.position(pose.rig.skin(peltRest(y,phi)));
}
inline V headSite(const PigFrame& b,double x,double y,double z){
    return b.position(b.rig.skin({x,y-.131*smooth((y-.60)/.45),z}));
}
struct EyeSocket {
    V seat{};
    Basis axes{};
};
inline EyeSocket eyeSocket(const PigFrame& b,int side){
    const auto& face=afedit::boarFace;
    const double arc=face.eyeArc(side);
    const V at=profileSite(face.eyeY,arc);
    // Apply the same twist, skull articulation and body roll to the lid
    // axes as to the skin anchor. Y is already shortened in peltRest.
    auto world=[&](V p){return b.position(b.rig.skin(p));};
    auto axis=[&](V e){return unit(world(at+e*.001)-world(at-e*.001));};
    const V forward=axis(Y),lateral=unit(cross(forward,axis(Z)));
    const Basis skull{lateral,forward,cross(lateral,forward)};
    return {world(at),skull.combine(axes(side*face.eyeYaw,face.eyePitch))};
}
void quadruped(Model&,const PigFrame&,const Boar&);
} // namespace ain::play
