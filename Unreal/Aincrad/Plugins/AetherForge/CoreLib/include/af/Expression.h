#pragma once
#include "MeshBuffer.h"

namespace af {
// Stable, signed expression control about the neutral courier: mouth corners,
// upper cheeks and inner brows. The cornea and identity do not move with mood.
// Distances here and the rest positions are in head-local centimetres.
struct Expression {
    struct Span {uint32_t begin,count,source;};
    struct Channel {
        std::vector<float> base,weight;
        std::vector<Span> spans;
    };
    Channel channels[3];
    size_t bound=0,affected=0;
    static V3 response(V3 p,uint8_t mat){
        if((mat!=0&&mat!=13&&mat!=14&&mat!=21)||p.y>-4.f||p.z<20.75f||p.z>33.14f)return {};
        auto bump=[](float v){return std::exp(-v*v);};
        float x=std::abs(p.x);
        const float corner=bump((x-2.32f)/.91f)*bump((p.z-23.68f)/1.17f);
        const float cheek=bump((x-3.64f)/1.31f)*bump((p.z-26.4f)/1.37f);
        const float brow=bump((x-1.58f)/1.59f)*bump((p.z-30.94f)/.62f);
        const float weight=smooth((-p.y-4)/1.87f);
        return V3{std::copysign(.113f*corner,p.x),.047f*corner-.098f*cheek,
             .347f*corner+.094f*cheek-.149f*brow}*weight;
    }
    // Compile contiguous ranges per coordinate. Intervening stationary
    // points can be cheaper than many short scalar updates. Skip coordinates
    // whose entire +/-1 displacement rounds to the same float as rest.
    void bind(const MeshBuffer& mesh){
        affected=0;bound=mesh.size();
        for(auto& c:channels){c.base.clear();c.weight.clear();c.spans.clear();}
        for(uint32_t i=0;i<bound;++i){
            V3 p=mesh.pos(i),d=response(p,mesh.material[i]);
            if(dot(d,d)<=1.e-10f)continue;
            ++affected;
            for(int j=0;j<3;++j){
                if(p[j]+d[j]==p[j]&&p[j]-d[j]==p[j])continue;
                auto& c=channels[j];
                if(c.spans.empty()||i>c.spans.back().begin+c.spans.back().count+3)
                    c.spans.push_back({i,0,uint32_t(c.base.size())});
                auto& span=c.spans.back();
                for(uint32_t n=span.begin+span.count;n<i;++n){
                    c.base.push_back(mesh.pos(n)[j]);c.weight.push_back(0);++span.count;
                }
                c.base.push_back(p[j]);c.weight.push_back(d[j]);++span.count;
            }
        }
    }
    // The mesh must retain its topology and neutral basis. Rebind after a
    // rebuild, not after each expression. No per-frame exp, allocations or drift.
    bool evaluate(float mood,MeshBuffer& mesh)const{
        if(!std::isfinite(mood)||!bound||mesh.size()!=bound)return false;
        mood=std::clamp(mood,-1.f,1.f);
        float* out[]={mesh.x.data(),mesh.y.data(),mesh.z.data()};
        for(int j=0;j<3;++j){
            auto& c=channels[j];
            for(const Span& s:c.spans){
                const float* __restrict a=c.base.data()+s.source;
                const float* __restrict b=c.weight.data()+s.source;
                float* __restrict dst=out[j]+s.begin;
                for(uint32_t k=0;k<s.count;++k)dst[k]=a[k]+b[k]*mood;
            }
        }
        return true;
    }
};
}
