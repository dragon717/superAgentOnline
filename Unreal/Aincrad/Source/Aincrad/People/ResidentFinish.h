#pragma once
#include "People/Performance.h"
#include "Play/ResidentControls.h"
namespace ain::people::town {
// Keep the native material and its world shadows. This modest, head-relative
// light rig controls the portrait fill without moving the first-floor sun.
inline void finishResident(Mesh& mesh,const BodyPose& p,const portrait::State& state,
                           size_t skinBegin,size_t hairBegin,size_t hairEnd){
    const bool clay=!state.value[portrait::Pigment];
    const bool extra=state.value[portrait::StudioLight]!=0;
    if(!clay&&!extra&&state.value[portrait::HairShine]==100&&state.value[portrait::SoftSkin]==100)return;
    const auto light=portrait::rig(state);
    const V key=p.skull.world({light.keyX,light.keyY,light.keyZ});
    const V bounce=p.skull.world({-.72,.652,.24});
    const V rim=p.skull.world({-.55,-.62,.56});
    for(size_t k=0;k<mesh.vertices.size();++k){
        auto& v=mesh.vertices[k];
        const bool hair=k>=hairBegin && k<hairEnd && v.surface==SurfaceGroup::Hair;
        const bool head=k>=skinBegin && k<hairBegin;
        const bool skin=v.surface==SurfaceGroup::Skin;
        if(hair)v.response=uint8_t(state.value[portrait::HairShine]);
        if(skin)v.response=uint8_t(state.value[portrait::SoftSkin]);
        if(clay){
            // Retain dark eye landmarks and brows for reading the expression.
            if(v.surface==SurfaceGroup::Globe)v.color=0x525252;
            else if(!head || skin)v.color=hair?0x9f9e9e:0xbdbdbd;
            else v.color=0x303030;
            v.rough=.64f;v.metal=0;v.finish=ClothFinish::None;v.damp=0;
        }
        if(hair)v.rough=float(std::clamp(double(v.rough)+.22*(1.-light.sheen),.19,.95));
        if(!extra && !(skin&&light.wrap!=1.))continue;
        double lift=1.,bias=0;
        if(extra){
            double f=std::max(0.,dot(v.normal,key)),r=std::max(0.,dot(v.normal,rim));
            double side=std::max(0.,dot(v.normal,bounce));
            lift=.70+.46*f*light.key+.31*side*light.fill+.46*r*r*light.rim;
            if(hair)lift+=.21*r*light.sheen;
            bias=light.warm*(.05+.12*f);
        }
        if(skin)lift+=.085*(light.wrap-1.)*(1.-std::abs(dot(v.normal,key)));
        auto component=[&](unsigned shift,double scale){
            return uint32_t(std::clamp(double((v.color>>shift)&255u)*scale+.5,0.,255.));
        };
        v.color=(component(16,lift+bias)<<16)|(component(8,lift)<<8)|component(0,lift-bias);
    }
}
} // namespace ain::people::town
