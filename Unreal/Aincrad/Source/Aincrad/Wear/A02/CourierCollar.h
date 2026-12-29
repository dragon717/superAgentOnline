#pragma once
#include "CourierTrim.h"
namespace ain::a02 {
// Collar pieces follow p.chest. The front point meets the clasp and the lower
// return lies on the pinned shoulder yoke. Axes, scale and panel order match MantleCut.
struct Collar {
    MantleCut cut;
    explicit Collar(const MantleCut& c={}):cut(c){}
    Point inner(int panel,double u,double v)const{
        const auto back=cut.rear(panel);
        const double side=cut.hand(panel),a=u*cut.quarter;
        const double x=std::sin(a),y=u>=1.?0.:std::cos(a),lift=std::sin(3.141592653589793*v);
        const double edge=back?0.:std::pow(y,2.3);
        const double crossover=back?0.:.010*std::pow(y,4.);
        const double top=.119+.006*(back?y:0.)-.088*edge;
        const double bottom=.036-.025*edge;
        const double width=.063+.007*v+.003*lift;
        const double depth=(back?.056:.065)+.009*v+.0036*lift;
        return {side*(x*width-crossover),
                (back?-1.:1.)*depth*y+edge*(.029+.009*v+side*.0019),
                top+(bottom-top)*v+.0014*lift*std::sin(9*a)};
    }
    Point fold(int panel,double u,double v)const{
        const bool back=cut.rear(panel);const double side=cut.hand(panel),a=cut.quarter*u;
        const double x=std::sin(a),y=u>=1.?0.:std::cos(a);
        const double free=back?0.:std::pow(y,4.);
        const double tip=back?0.:1.-cut.ease(u/.235);
        const double arch=std::sin(3.141592653589793*v),lip=std::sin(6.283185307179586*v);
        auto mount=cut.clasp();
        const double top=.103+(back?.005*y:0.)-.070*free-.025*tip;
        const double bottom=.050-.034*free-.017*tip;
        const double reach=.078+.041*v+.010*arch-.0018*lip+.0024*std::sin(6*a)*arch;
        const double depth=(back?.081:.080)+.014*v+.010*arch-.0012*lip;
        const double slope=(back?-1.:1.)*depth*y+(back?0.:.019*free);
        const double dx=x*reach+(back?0.:.009*(1.-u)*std::sin(2*a));
        const double z=top+(bottom-top)*v+.003*std::sin(4*a)*arch;
        return {side*(dx+.002*tip),slope+(mount.y+.002-slope)*tip,z};
    }
};
}
