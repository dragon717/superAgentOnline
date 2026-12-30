#pragma once
#include "Trim.h"
#include "People/Reconstruction.h"
#include <cstdio>

namespace ain::tide::arrival {
using af::reconstruction::Layer;
using af::reconstruction::Frame;
struct Mark { Layer layer;double order; };
// The two palettes are the original AF material slots in bake_tide.py.
// Plate and horn colours refer to the source bind mesh before lighting.
inline Layer group(const rig::Point& point){
    if(rig::ribbon(point))return Layer::Garment;
    if(point.ids[0]==5||point.ink>>24)return Layer::Feature;
    switch(point.ink&0xffffff){
    case 0x938d81:case 0x726d63:case 0x4b5560:case 0x343e48:
    case 0x564e43:case 0x414b53:case 0x473d36:case 0x212e3a:
        return Layer::Form;
    case 0xe4d5b5:case 0xd9d3bd:case 0xb6c6c8:case 0x888573:case 0x586473:
    case 0x473723:case 0x17434d:case 0x1e1b17:case 0x0a212a:
        return Layer::Feature;
    default:return Layer::Garment;
    }
}
struct Sequence {
    double low=0.,top=0.,back=0.,front=0.;
    std::vector<rig::Point> seeds;
    void bind(const rig::Mesh& m){
        seeds.clear();
        if(m.v.empty())return;
        low=top=m.v.front().p[2];front=back=m.v.front().p[0];
        for(const auto& p:m.v){
            low=std::min(low,double(p.p[2]));top=std::max(top,double(p.p[2]));
            back=std::min(back,double(p.p[0]));front=std::max(front,double(p.p[0]));
        }
        // Retain only the sparse sites used by the typographic effect.
        // The full rigid batches can leave CPU memory after upload.
        seeds.reserve(1160);
        for(unsigned i=0;i<1160;i++)seeds.push_back(m.v[af::reconstruction::hash(i+773)%m.v.size()]);
    }
    Mark mark(const rig::Point& p)const{
        const auto layer=group(p);
        const double h=sat((p.p[2]-low)/std::max(.001,top-low));
        const double direction=sat((front-p.p[0])/std::max(.001,front-back));
        // Build armour from the supporting surface upwards. In particular
        // the carrier's saddle must be present before arches and pennants.
        const double stage=layer==Layer::Form?h:layer==Layer::Feature?direction:.93*h+.07*direction;
        return {layer,.028+.944*stage};
    }
    static Frame at(const Beast& b,double time){
        const double duration=b.carrier()?4.42:3.88;
        if(b.mode==Mode::Attack||b.mode==Mode::Brace||b.flinch>0.||b.health<(b.carrier()?105.:95.))
            return Frame::sample(duration,{duration});
        return Frame::sample(time,{duration});
    }
    void glyphs(people::Mesh& result,const Beast& b,const rig::Pose& pose,const Frame& cue,V camera)const{
        using namespace people::rebuild;
        result.clear();
        if(!cue.building()||cue.code<.001||seeds.empty())return;
        char values[72];
        std::snprintf(values,sizeof(values),"AF[%02d]%.2f.%.2f.%.2f",b.id+1,top-low,front-back,b.height());
        const Subject target{b.p,camera,top-low,432u+517u*unsigned(b.id),values};
        Pattern pen(target,cue,result);
        for(size_t i=0;i<seeds.size();++i){
            const auto& v=seeds[i];
            const auto k=unsigned(i)*11+target.seed;
            V p,n;v.evaluate(pose,p,n);
            const auto q=mark(v);
            const double close=ramp(cue.t,.0,.057+.043*scatter(k));
            const double arrival=cue.front(q.layer);
            const double strength=cue.code*(1.-ramp(arrival,q.order-.10,q.order+.047));
            if(strength<.01)continue;
            const V d=play::radial(scatter(k+5)*2.*pi+2.64*close);
            const double h=(.013+.008*scatter(k+2))*target.height*strength;
            const V at=p+n*(.004*target.height)+
                (d*.24+up*(scatter(k+1)*.35-.074))*(target.height*(1.-close));
            pen.symbol(at,values[k%std::strlen(values)],h,thread);
        }
        pen.stream();
    }
};
} // namespace ain::tide::arrival
