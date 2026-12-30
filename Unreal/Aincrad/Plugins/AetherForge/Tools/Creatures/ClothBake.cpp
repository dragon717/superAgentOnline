// Batch adapter for the AF workroom. Feed the same posed support charts
// that go to the skin through the game's native fixed-step NeDO solver.
#include "Wear/Panel.h"
#include <cstdint>
#include <cstdio>

int main(){
    using namespace ain;
    static_assert(sizeof(V)==24);
    uint32_t charts=0;
    if(std::fread(&charts,sizeof(charts),1,stdin)!=1||!charts||charts>64)return 1;
    for(unsigned k=0;k<charts;++k){
        uint32_t spec[4];double options[2];
        if(std::fread(spec,sizeof(spec),1,stdin)!=1||std::fread(options,sizeof(options),1,stdin)!=1)return 2;
        const int w=int(spec[0]),h=int(spec[1]),frames=int(spec[2]);
        if(w<4||w>48||h<3||h>48||frames<3||frames>960||!(options[0]>0.&&options[0]<.20)||
           !(options[1]>.0&&options[1]<.1))return 3;
        const auto cut=(spec[3]&4)?wear::PanelFit::wrap(w,h,options[0]):
            wear::PanelFit{w,h,options[0],bool(spec[3]&1),bool(spec[3]&2)};
        std::vector<V> support(w*h),result(w*h);
        wear::Panel cloth;
        for(int frame=0;frame<frames;++frame){
            V wind;
            if(std::fread(&wind,sizeof(V),1,stdin)!=1||
               std::fread(support.data(),sizeof(V),support.size(),stdin)!=support.size())return 4;
            cloth.solve(cut,[&](double u,double v){
                const int i=int(std::lround(u*(cut.cylinder?w:w-1)));
                const int j=int(std::lround(v*(h-1)));
                return support[i+j*w];
            },frame*options[1],wind,0.);
            for(size_t i=0;i<support.size();++i){
                const V offset=cloth.field[i].displacement;
                if(!(length(offset)<=cut.play+1.e-9))return 5;
                if(!cloth.pattern.vertices[i].mobile&&length(offset)>1.e-9)return 6;
                result[i]=offset;
            }
            if(std::fwrite(result.data(),sizeof(V),result.size(),stdout)!=result.size())return 7;
        }
        if(!cloth.neural.accepted||!(cloth.neural.energySaved>0.))return 8;
        const uint32_t counts[2]={cloth.steps,cloth.neural.accepted};
        if(std::fwrite(counts,sizeof(counts),1,stdout)!=1)return 9;
    }
    return std::fflush(stdout)==0?0:10;
}
