#include "CourierBrooch.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>

// Emit design-space stitch coordinates for the 13 x 13 solver. No dependence on render density.
int main(int argc,char** argv){
    ain::a02::MantleCut cut;
    if(argc>1)cut.backLength=std::strtod(argv[1],nullptr);
    if(!cut.valid()||std::abs(cut.backLength-.235)>.02001)return 64;
    ain::a02::Trim trim(cut);ain::a02::Brooch brooch(cut);
    for(int panel=0;panel<4;++panel)for(int row=0;row<=12;++row)for(int col=0;col<=12;++col){
        const double u=col/12.,v=row/12.;
        auto point=cut.sample(panel,u,v);auto paper=cut.flat(panel,u,v);
        if(col==12){
            for(auto q:{cut.sample(panel^1,u,v),cut.sample(panel,u,v)}){
                if(std::hypot(point.x-q.x,point.y-q.y,point.z-q.z)>1e-8)return 2;
            }
            auto a=brooch.lining(panel,u,v),b=brooch.lining(panel^1,u,v);
            if(std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)>1e-8)return 3;
            a=brooch.roll(panel,u,v,cut.clasp());b=brooch.roll(panel^1,u,v,cut.clasp());
            if(std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)>1e-8)return 4;
        }
        if(!col&&!cut.rear(panel)&&((std::abs(point.x)<1.e-7)!=(row==3)))return 5;
        if(!col&&cut.rear(panel)&&std::abs(point.x)>1e-8)return 6;
        for(int k=0;k<3;++k){
            auto m=trim.edge(panel,u,k);
            if(m.u<0.||m.u>1.||m.v<0.||m.v>1.||!std::isfinite(m.u+m.v+m.lift+m.width))return 7;
        }
        std::printf("%.12f %.12f %.12f %.12f %.12f %.12f\n",point.x,point.y,point.z,paper.x,paper.y,cut.mobility(panel,u,v));
    }
}
