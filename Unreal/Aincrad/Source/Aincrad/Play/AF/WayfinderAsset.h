#pragma once
#include "WingMotion.h"
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>

namespace ain::afedit {
struct Wayfinder {
    struct Point {
        float p[3],normal[3];
        uint8_t r,g,b,light;
        uint32_t joint;
    };
    static_assert(sizeof(Point)==32);
    struct Level {
        uint32_t primaryCount=0;
        float socket[3]{};
        std::vector<Point> points;
        std::vector<uint32_t> indices;
    };
    std::array<Level,2> levels{};
    bool load(const uint8_t* data,size_t bytes){
        if(!data || bytes<4 || std::memcmp(data,"AFW2",4))return false;
        data+=4;bytes-=4;
        auto take=[&](void* target,size_t n){
            if(n>bytes)return false;
            std::memcpy(target,data,n);data+=n;bytes-=n;return true;
        };
        std::array<Level,2> result{};
        for(auto& lod:result){
            uint32_t nv=0,ni=0;
            if(!take(&nv,4) || !take(&ni,4) || !take(&lod.primaryCount,4) || !take(lod.socket,sizeof(lod.socket)) ||
                nv<64 || nv>500000 || ni<192 || ni%3 || ni>3000000 || lod.primaryCount<3 || lod.primaryCount>8 ||
                sizeof(Point)*nv+sizeof(uint32_t)*ni>bytes)return false;
            for(float v:lod.socket)if(!(std::abs(v)<40))return false;
            lod.points.resize(nv);lod.indices.resize(ni);
            if(!take(lod.points.data(),sizeof(Point)*nv) || !take(lod.indices.data(),4*ni))return false;
            for(const auto& p:lod.points){
                float norm=0;
                if(p.joint>2*lod.primaryCount)return false;
                for(int i=0;i<3;++i){
                    if(!(std::abs(p.p[i])<40))return false;
                    norm+=p.normal[i]*p.normal[i];
                }
                if(!(std::abs(norm-1.f)<.01f))return false;
            }
            unsigned used=0;
            for(size_t i=0;i<ni;i++){
                auto j=lod.indices[i];if(j>=nv)return false;
                auto bone=lod.points[j].joint;
                if(i%3 && lod.points[lod.indices[i-i%3]].joint!=bone)return false;
                used|=1u<<bone;
            }
            if(used!=(1u<<(1+2*lod.primaryCount))-1)return false;
        }
        if(bytes || result[0].primaryCount!=result[1].primaryCount)return false;
        levels=std::move(result);return true;
    }
};
}
