#pragma once
#include "Trim.h"
namespace ain::tide::rig {
// A rigid component is eligible only when the three authored vertices share
// exactly one orthonormal bone. Multi-weight seams and emissive eyes stay in
// the deforming mesh. Every source triangle belongs to exactly one batch.
struct Batch {
    int bone=-1;
    std::vector<uint32_t> originals,indices;
};
inline int rigidBone(const Point& p){
    const int id=p.ids[0];
    return p.w[0]==255 && (p.ink>>24)==0 && !ribbon(p) && (id==0 || id==1)?id:-1;
}
inline std::array<Batch,3> splitRigid(const Mesh& source){
    std::array<Batch,3> out;
    out[1].bone=0;out[2].bone=1;
    std::vector<int32_t> dynamic(source.v.size(),-1),rigid(source.v.size(),-1);
    for(size_t i=0;i+2<source.indices.size();i+=3){
        const auto* tri=source.indices.data()+i;
        int id=rigidBone(source.v[tri[0]]);
        if(id>=0 && (rigidBone(source.v[tri[1]])!=id || rigidBone(source.v[tri[2]])!=id))id=-1;
        auto& batch=out[id+1];
        auto& lookup=id<0?dynamic:rigid;
        for(int k=0;k<3;k++){
            auto& local=lookup[tri[k]];
            if(local<0){
                local=int32_t(batch.originals.size());batch.originals.push_back(tri[k]);
            }
            batch.indices.push_back(uint32_t(local));
        }
    }
    return out;
}
}
