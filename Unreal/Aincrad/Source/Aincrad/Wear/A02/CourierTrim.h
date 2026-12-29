#pragma once
#include "CourierMantle.h"
namespace ain::a02 {
struct Mark {int panel;double u,v,lift,width;};
// All offsets and widths are in unscaled metres. The guide field drives trims, never the reverse.
struct Trim {
    MantleCut cut;
    explicit Trim(const MantleCut& c={}):cut(c){}
    static constexpr unsigned merlot=0x8E3527, antique=0xB68948, honey=0xD7AE69, ivory=0xE5CDB0;
    static double distance(Paper a,Paper b){return std::hypot(b.x-a.x,b.y-a.y);}
    // Place each trim in actual metric distance along the net, independent of display tessellation.
    double inset(int panel,double u,double mm,bool fromHem)const{
        double remaining=mm*.001;
        double origin=fromHem?1.:0.,dv=(fromHem?-1.:1.)/12.;
        Paper a=cut.flat(panel,u,origin);
        for(int j=0;j<12;++j){
            auto b=cut.flat(panel,u,origin+dv);
            double d=distance(a,b);
            if(d>=remaining)return std::clamp(origin+dv*remaining/std::max(1.e-10,d),0.,1.);
            remaining-=d;a=b;origin+=dv;
        }
        return fromHem?0.:1.;
    }
    Mark edge(int panel,double u,int band)const{
        const bool top=band==2;
        const double from=top?5.:band==1?15.:5.5;
        return {panel,u,inset(panel,u,from,!top),.5*cut.thickness+.0009,top?.0018:band==1?.0015:cut.binding};
    }
    int count(int panel)const{return cut.rear(panel)?5:4;}
    // Tangential wave with a curled tip. Every motif is drawn on its own panel before sewing.
    Mark scroll(int panel,int repeat,double t)const{
        t=std::clamp(t,0.,1.);double k=std::min(t/.56,1.),a=std::max(0.,(t-.56)/.44);
        const double rad=6.283185307179586;
        double along=.04+.48*k,from=28.-4.*std::sin(k*rad)+4*k;
        if(t>.56){
            const double arc=rad*1.38*a;
            double r=1.-.89*a;
            along=.52+.425*r*std::sin(arc);
            from=32.+10.4*(1.-r*std::cos(arc));
        }
        const double u=(repeat+along)/count(panel);
        return {panel,u,inset(panel,u,from,true),.5*cut.thickness+.0011,
                .0013+.0017*std::sin(t*3.141592653589793)};
    }
    Mark loop(int panel,double t)const{
        const double a=6.283185307179586*std::clamp(t,0.,1.);
        return {panel,.018+.135*(1.-std::cos(a))*.5,cut.claspV+.036*std::sin(a)-.012*(1.-std::cos(a)),.0048,.0032};
    }
    Mark tail(int panel,double t)const{
        const double ribbon=panel==0?.49:.404;
        double u=.012+.086*t+.035*std::sin(4.71238898038469*t);
        return {panel,u,cut.claspV+ribbon*t,.0058+.003*std::sin(3.141592653589793*t),.009-.004*t};
    }
    Mark clasp()const{return {0,0,cut.claspV,.006,cut.broochDiameter};}
};
}
