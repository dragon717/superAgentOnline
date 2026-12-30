#pragma once
#include "People/Traveler.h"
#include "People/Outfit.h"
#include "People/ResidentFinish.h"
#include "People/ResidentDimensions.h"

namespace ain::people::town {
enum class Local:int { Potter, Courier, Herbalist, Scout, Smith, Orchard, Warden, Bard };
struct Identity {
    uint32_t skin,coat,shirt,trim,panel,sash;
    double turn,tilt;
};
// Clothing and resting head attitude. Each head carries its own colours.
inline constexpr Identity looks[]={
    {0xe7ad8c, 0x183f45, 0x315456, 0xb59564, 0x184247, 0x674635, -.10, .104},
    {0xefbea5, 0x9e3327, 0xefe2c9, 0xe0b46d, 0x98432c, 0x794028, .091, -.145},
    {0xf1c5b8, 0x394866, 0xacc5c7, 0xb2aa8b, 0x465677, 0x527e7f, .125, .078},
    {0xcd8762, 0x273f32, 0x9c5240, 0xc29d62, 0x284235, 0x603429, -.14, -.084},
    {0xe6b9a6, 0x843126, 0x9e3830, 0xbd8856, 0x2f2527, 0x413332, -.087, -.10},
    {0xf3c9ac, 0x293f31, 0xe4d1ad, 0xc7a567, 0x264238, 0x6c4128, .073, .133},
    {0xe7bfbb, 0x192b50, 0x23335a, 0xd6b889, 0x425888, 0x222532, -.226, .015},
    {0xedc0b0, 0x48243e, 0xefe2cd, 0xdaa952, 0x472842, 0x653346, .161, -.123},
};
inline const Identity& style(Local id){return looks[int(id)];}
inline bool hasMantle(Local id){return id==Local::Courier||id==Local::Warden||id==Local::Scout;}
inline bool lady(Local id){return int(id)<4;}
inline int variant(Local id){return lady(id)?1:id==Local::Smith?2:0;}
inline double height(Local id){return dimensions[int(id)].motionScale;}
inline double gauss(double q){return std::exp(-q*q);}
// Head points are measured for each actor. The locomotion clip scale applies only to the body.
inline double faceScale(const BodyPose&){return 1.;}
inline V headPoint(const BodyPose& p,V local){return p.eyes+p.skull.world(local)*faceScale(p);}
// The clip describes upper-arm centres, not the external shoulder surface.
// Undo its measured rest pitch before placing landmarks from the upright
// AF mannequin. Neither the card's head nor its collar uses the gait scale.
struct ShoulderFrame {
    const ShoulderProfile& fit;
    const Dimensions& size;
    Basis axes0;
    V root,eye,pivot;
    V rotor{};
    double scalar=1.;
    static Basis rest(){
        auto axis=[](int i){
            const auto* row=shoulderRest[i];return V{row[0],row[1],row[2]};
        };
        return {axis(0),axis(1),axis(2)};
    }
    ShoulderFrame(const BodyPose& p,Local id):fit(shouldersAF[int(id)]),size(dimensions[int(id)]),
        axes0(p.chest.combine(rest())),root((p.shoulder[0]+p.shoulder[1])*.5){
        eye=root+axes0.world({0.,fit.eyeForward,size.eyeZ-size.shoulderZ});
        pivot=eye+axes0.world(joint());
        const Basis r=axes0.inverse().combine(p.skull);
        // One head-to-chest quaternion for the whole surface. Normalised
        // rotation preserves girth where a blend of points would shrink it.
        const double trace=1.+r.x.x+r.y.y+r.z.z;
        if(trace>1.e-8){
            scalar=.5*std::sqrt(trace);
            rotor=V{r.y.z-r.z.y,r.z.x-r.x.z,r.x.y-r.y.x}/(4.*scalar);
        }else{
            const V axisX=r.x+V{1,0,0},axisY=r.y+V{0,1,0},axisZ=r.z+V{0,0,1};
            const V axis=dot(axisX,axisX)>dot(axisY,axisY)?axisX:axisY;
            rotor=unit(dot(axis,axis)>dot(axisZ,axisZ)?axis:axisZ);scalar=0.;
        }
    }
    V joint()const{return {0.,fit.pivotY,fit.pivotZ};}
    V world(V q)const{return root+axes0.world(q);}
    void aim(BodyPose& p)const{
        p.head=pivot;
        p.eyes=pivot-p.skull.world(joint());
        p.crown=p.eyes+p.skull.world({0.,-.063,size.crownZ-size.eyeZ});
    }
    // A jaw point remains rigid. Across the nape and below the chin,
    // rotate the entire section about the same upper cervical pivot.
    double neckShare(V local)const{
        const double start=-fit.pivotZ*.78;
        const double bottom=size.eyeZ-size.shoulderZ-fit.neck[3].height;
        const double rear=smooth((-local.y-.009)/.029);
        return rear*smooth((-local.z-start)/(bottom-start));
    }
    V transport(V v,double share)const{
        const V r=rotor*(1.-share);
        const double w=scalar+(1.-scalar)*share;
        return axes0.world(v+cross(r,cross(r,v)+v*w)*(2./std::max(1.e-12,w*w+dot(r,r))));
    }
    V skin(const BodyPose& pose,V local)const{
        const double share=neckShare(local);
        const V centre=tailoring::between(headPoint(pose,joint()),pivot,share);
        return centre+transport(local-joint(),share);
    }
    NeckSection sample(double h)const{
        const auto& q=fit.neck;
        const double f=std::clamp((q[0].height-h)*3./(q[0].height-q[3].height),0.,3.);
        const int k=std::min(int(f),2);
        const double u=f-k;
        return {h,q[k].radiusX+(q[k+1].radiusX-q[k].radiusX)*u,
            q[k].radiusY+(q[k+1].radiusY-q[k].radiusY)*u,
            q[k].centreY+(q[k+1].centreY-q[k].centreY)*u};
    }
    V section(const BodyPose& p,double h,double x,double y)const{
        const auto a=sample(h);
        const V q{x*a.radiusX,y*a.radiusY+a.centreY-fit.eyeForward,h-(size.eyeZ-size.shoulderZ)};
        return skin(p,q);
    }
    double slope(double x)const{
        const double fraction=std::abs(x)/fit.halfSpan;
        const double a=smooth((fraction-.32)/.23),b=smooth((fraction-.546)/.301);
        return fit.inner+(fit.mid-fit.inner)*a+(fit.outer-fit.mid)*b;
    }
};
inline void orientHead(BodyPose& p,Local id,Basis rotation){
    p.skull=rotation;
    ShoulderFrame(p,id).aim(p);
}
inline void stature(BodyPose& p,Local id,double yaw,double time){
    const auto& m=style(id);
    p.scale*=lady(id)?.937:.944;
    const V top=(p.shoulder[0]+p.shoulder[1])*.5;
    const double pitch[]={.059,.12,-.018,.123,.112,.086,.115,.206};
    orientHead(p,id,axes(yaw+m.turn+.043*std::sin(time*1.17),pitch[int(id)]+.018*std::cos(.88*time+int(id)),m.tilt));
    p.neck=top+(p.chest.z*.024+p.chest.y*.015)*p.scale;
    for(int j:{0,1}){
        const auto radius=shouldersAF[int(id)].halfSpan;
        const auto shift=top+unit(p.shoulder[j]-top)*radius-p.shoulder[j];
        p.shoulder[j]=p.shoulder[j]+shift;p.wrist[j]=p.wrist[j]+shift;p.elbow[j]=p.elbow[j]+shift;
    }
}
} // namespace ain::people::town
