#pragma once
#include "GeoSynth.h"
namespace af {
// Reusable paired attachment. Body coordinates belong to the host, feather
// geometry is entirely local to the mirrored scapular sockets.
struct FeatherWing {
    V3 socket{90,36,768};
    float length=555,span=1,depth=1;
    int count=5;
    bool valid()const{
        return finite(socket) && socket.x>0 && length>0 && length<20000 &&
            span>=.5f && span<=2.f && depth>.2f && depth<=3.f && count>=3 && count<=8;
    }
    // The caller supplies a free contiguous pair of material ranges. Each
    // primary gets one rigid joint, while the scapula stays with the body.
    bool attach(GeoRecipe& g,uint8_t scapula,uint8_t first)const{
        if(!allowed(g.owner) || !valid() || int(first)+2*count>256)return false;
        const float size=length/555.f;
        for(int side=0;side<2;side++){
            const float sign=side?1.f:-1.f;
            auto at=[&](float x,float y,float z){
                return V3{sign*(socket.x+size*span*(x-90)),socket.y+size*depth*(y-36),socket.z+size*(z-768)};
            };
            g.spline(scapula,{{at(37,31,743),22*size,28*size},{at(83,47,763),29*size,36*size},
                {at(96,40,781),10*size,13*size}},{1,0,0},16,18);
            for(int i=count-1;i>=0;--i){
                const float u=i/float(count-1),tipX=201-70*u*u,tipZ=575-339*u;
                const float y=-3+63*u;
                const float width=36.f*5.f/count*std::sqrt(span);
                auto section=[&](float z,float x,float w,float d,float sweep){
                    auto p=at(x,y+sweep,z);
                    return Section{p.z,size*w,size*d*depth,p.y,p.x};
                };
                const float h=784-tipZ;
                g.loft(uint8_t(first+side*count+i),{
                    section(tipZ,tipX,1,1,13),
                    section(tipZ+.09f*h,tipX-5+21*u,width*.35f,6,12),
                    section(tipZ+.28f*h,tipX-26+44*u,width*.76f,10,9),
                    section(tipZ+.51f*h,tipX-55+53*u,width,13,4),
                    section(tipZ+.78f*h,114+3*u,width*.80f,12,2),
                    section(tipZ+.94f*h,99-4*u,width*.41f,9,4),
                    section(tipZ+h,94-7*u,3,4,6)},20,5);
            }
        }
        return true;
    }
};
}
