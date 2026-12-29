#pragma once
#include "af/Expression.h"
#include "af/Figure.h"
#include <ostream>
namespace af::review {
// Interleaved positions (world millimetres), normals, UV, sRGB material and
// an optional expression displacement. Used only on the local loopback host.
inline bool writeRoom(std::ostream& f,const MeshBuffer& m,const Figure& body){
    if(m.owner!=AssetKind::Character||!body.valid())return false;
    struct Vertex { V3 p,n;float u,v;uint8_t r,g,b,mat;V3 expression; };
    static_assert(sizeof(Vertex)==48);
    const uint32_t header[]={0x31524641,uint32_t(m.size()),uint32_t(m.indices.size()),48};
    std::vector<Vertex> vertices(m.size());
    for(size_t i=0;i<m.size();++i){
        V3 p=body.worldCm(m.pos(i)),n=m.normal(i);
        const auto& c=m.finish[i];
        auto d=Expression::response(m.pos(i),m.material[i]);
        if(dot(d,d)<=1.e-10f)d={};
        vertices[i]={{-10*p.x,-10*p.y,10*p.z},{-n.x,-n.y,n.z},m.u[i],m.v[i],c.r,c.g,c.b,m.material[i],{-10*d.x,-10*d.y,10*d.z}};
    }
    f.write(reinterpret_cast<const char*>(header),sizeof header);
    f.write(reinterpret_cast<const char*>(vertices.data()),std::streamsize(vertices.size()*sizeof(Vertex)));
    f.write(reinterpret_cast<const char*>(m.indices.data()),std::streamsize(m.indices.size()*4));
    return bool(f);
}
}
