#pragma once
#include "af/Figure.h"
#include "Sensation.h"
#include <fstream>
#include <string>

namespace af::review {
// The neutral mesh uses +X on the screen and faces -Y. Contact sites use
// the wearer's own right, not the side seen by the camera. Store one pair
// of zone and side bytes per vertex, in exactly the same order as the OBJ.
inline bool contactMap(const std::string& path,const MeshBuffer& m,const Figure& f){
    if(m.owner!=AssetKind::Character||!f.valid()||f.dressed)return false;
    std::vector<uint8_t> records(2*m.size(),255);
    for(size_t i=0;i<m.size();++i){
        uint8_t mat=m.material[i];
        if(mat!=0&&mat!=13&&mat!=14&&mat!=15&&mat!=43&&!(mat>=4&&mat<=7))continue;
        const auto p=f.worldCm(m.pos(i));
        auto site=ain::wear::ContactAtlas::locate(f,-10*p.x,-10*p.y,10*p.z);
        if(!site.valid())return false;
        records[2*i]=uint8_t(site.zone);records[2*i+1]=uint8_t(site.side);
    }
    std::ofstream out(path,std::ios::binary);
    const uint32_t header[]={0x31534641u,uint32_t(m.size())};
    out.write(reinterpret_cast<const char*>(header),sizeof(header));
    out.write(reinterpret_cast<const char*>(&f.subcutis),sizeof(float));
    out.write(reinterpret_cast<const char*>(records.data()),std::streamsize(records.size()));
    out.close();return bool(out);
}
}
