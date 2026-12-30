#pragma once
#include "Pelt.h"
#include "People/Reconstruction.h"
#include <cstdio>

namespace ain::play::boarReturn {
using af::reconstruction::Frame;
using af::reconstruction::Layer;
constexpr af::reconstruction::Timeline cut{2.12};
inline Frame sample(const Boar& b,double now){
    // A charge warning, grazing wound or direct grab immediately takes
    // precedence. No invisible attacker, bonus damage or invulnerability.
    if(b.assembledAt<0.||now<b.assembledAt||b.hp<100.||b.reaction>0.||b.towed||
       (b.phase!=Phase::Graze&&b.phase!=Phase::Approach))return Frame::sample(cut.duration,cut);
    return Frame::sample(now-b.assembledAt,cut);
}
// The boar is generated directly into the terrain's palette triangle
// stream. Work in place instead of duplicating a full coat as an AF mesh.
inline void show(Part& part,const Frame& f,const PigLayers& layers,V foot,V front,V eye){
    using namespace people::rebuild;
    char code[64];
    const auto ribs=profile(.251);
    std::snprintf(code,sizeof(code),"AF[01]%.0f.%.0f.%.0f",ribs.top*1000.,ribs.width*2000.,ribs.bottom*1000.);
    const Subject subject{foot,eye,1.047,21313u,code};
    people::Mesh glow,sites;
    Pattern pattern(subject,f,glow);
    const auto n=part.tris.size();
    size_t skin=0,shown=0;
    for(size_t i=0;i<n;++i){
        const auto& surface=part.tris[i];
        const V center=(surface.a+surface.b+surface.c)/3.;
        while(skin<layers.torso.size()&&i>=layers.torso[skin]+2)++skin;
        const bool base=skin<layers.torso.size()&&i>=layers.torso[skin];
        const bool limbs=i>=layers.legs&&i<layers.tail;
        const Layer layer=base||limbs?Layer::Form:i<layers.head?Layer::Garment:Layer::Feature;
        if(f.code>.001&&(base||limbs||i>=layers.head)&&i%5==0){
            const V normal=unit(cross(surface.b-surface.a,surface.c-surface.a));
            const auto start=uint32_t(sites.vertices.size());
            for(V p:{surface.a,surface.b,surface.c})sites.add({p,normal});
            sites.tri(start,start+1,start+2);
        }
        const auto elevation=subject.elevation(center);
        const double aft=sat(.565-dot(center-foot,front)*.505);
        const double u=layer==Layer::Garment?aft:layer==Layer::Feature?1.-elevation:elevation;
        const double edge=f.front(layer)-(.012+.968*u);
        if(edge<0.)continue;
        const double dyeEdge=f.dye-(.02+.96*aft);
        auto next=surface;
        if(edge<.017||std::abs(dyeEdge)<.022)next.tone=shade(dye::Flare,.76);
        else if(dyeEdge<0.)next.tone=shade(dye::Chalk,.68);
        else if(f.light<1.)next.tone=shade(int(surface.tone),.67+((surface.tone-int(surface.tone))-.67)*f.light);
        part.tris[shown++]=next;
    }
    part.tris.resize(shown);
    pattern.print(sites,860);
    pattern.stream();
    for(size_t j=0;j<glow.indices.size();j+=3){
        auto at=[&](int k){return glow.vertices[glow.indices[j+k]].position;};
        part.tris.push_back({at(0),at(2),at(1),shade(dye::Flare,.68)});
    }
}
} // namespace ain::play::boarReturn
