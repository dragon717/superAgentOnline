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
inline void stature(BodyPose& p,Local id,double yaw,double time){
    const auto& m=style(id);
    p.scale*=lady(id)?.937:.944;
    const V top=(p.shoulder[0]+p.shoulder[1])*.5;
    const auto& ref=dimensions[int(id)];
    const double pitch[]={.059,.12,-.018,.123,.112,.086,.115,.206};
    p.skull=axes(yaw+m.turn+.043*std::sin(time*1.17),pitch[int(id)]+.018*std::cos(.88*time+int(id)),m.tilt);
    p.eyes=top+p.chest.z*ref.up+p.chest.y*ref.forward;
    p.head=p.eyes+p.skull.world({0,-.061,-.077})*p.scale;
    p.crown=p.eyes+p.skull.world({0,-.063,ref.crownZ-ref.eyeZ});
    p.neck=top+(p.chest.z*.024+p.chest.y*.015)*p.scale;
    for(int j:{0,1}){
        const auto shift=(top-p.shoulder[j])*(lady(id)?.118:.072);
        p.shoulder[j]=p.shoulder[j]+shift;p.wrist[j]=p.wrist[j]+shift;p.elbow[j]=p.elbow[j]+shift;
    }
}
} // namespace ain::people::town
