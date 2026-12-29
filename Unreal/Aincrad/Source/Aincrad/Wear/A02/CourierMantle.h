#pragma once
// A02 only. Metres in the unscaled chest frame. The consumer applies pose.scale once.
#include <algorithm>
#include <cmath>
namespace ain::a02 {
struct Point { double x,y,z; };
struct Paper { double x,y; };
struct MantleCut {
    double claspV=.25,hem=.010,binding=.004,thickness=.0024,allowance=.008;
    double backLength=.235,frontLength=.167,sideLength=.117;
    double neckHalf=.075,neckFront=.078,neckBack=.074;
    double spanHalf=.252,frontDepth=.187,backDepth=.181;
    double broochDiameter=.028,frontOpening=.037;
    static constexpr double quarter=1.57079632679489661923;
    static double ease(double v){v=std::clamp(v,0.,1.);return v*v*(3.-2.*v);}
    static bool rear(int panel){return panel%2==1;}
    static double hand(int panel){return panel>=2?1.:-1.;}
    bool valid()const{
        return claspV>=.15&&claspV<=.4&&frontLength>.12&&frontLength<.24&&backLength>.15&&backLength<.355&&
            sideLength>=.078&&sideLength<.18&&hem>0&&hem<=.02&&binding>0&&binding<hem&&
            thickness>.0005&&thickness<.007&&allowance>thickness&&allowance<.021&&
            neckHalf>=.058&&neckHalf<.09&&neckFront>.053&&neckFront<.10&&neckBack>.051&&neckBack<.091&&
            spanHalf>.22&&spanHalf<.31&&frontDepth>.15&&frontDepth<.24&&backDepth>.135&&backDepth<.24&&
            broochDiameter>.015&&broochDiameter<.05&&frontOpening>=.015&&frontOpening<=.06;
    }
    // 0/2 front, 1/3 back. u starts on the centre edge and ends on the common shoulder seam.
    Point sample(int panel,double u,double v)const{
        const bool back=rear(panel);const double sign=hand(panel);
        const double a=quarter*u,x=std::sin(a),y=u>=1?0.:std::cos(a),lateral=x*x;
        const double reach=v*(1.39-.39*v),radius=neckHalf+(spanHalf-neckHalf)*reach;
        const double dy=back?neckBack:neckFront,hy=back?backDepth:frontDepth;
        const double depth=dy+(hy-dy)*v*(1.69-.69*v);
        const double gap=back?0.:(v<claspV?.030*ease(1-v/claspV):frontOpening*ease((v-claspV)/(1.-claspV)));
        const double sideZ=.056-sideLength*(.15*v+.85*ease((v-.39)/.61));
        const double centerZ=back?.059-backLength*v:.048-frontLength*v;
        double z=centerZ+(sideZ-centerZ)*lateral;
        const double grain=std::sin(3.141592653589793*u);
        z+=(back?.005:.004)*std::sin(4*quarter*u)*grain*v*v;
        const double gathers=.0036*grain*std::sin(10*a-.35*v)*v;
        // Ease over the shoulder cap and blend out at the original neckline and hem.
        const double saddle=ease((v-.31)/.49)*std::min(1.,(1.-v)/.20);
        const double extra=.026*saddle*lateral;
        z+=.036*saddle*lateral;
        return {sign*(x*(radius+gathers+extra)+y*y*gap),(back?-1.:1.)*(depth+gathers)*y,z};
    }
    Point clasp()const{return sample(0,0,claspV);}
    double mobility(int panel,double u,double v)const{
        if(v<=1.e-8||(!rear(panel)&&u<=1.e-8&&std::abs(v-claspV)<1.e-8))return 0.;
        double stand=.16+.84*ease(v/.24);
        double facing=rear(panel)?1.:.34+.66*ease(std::hypot(u,1.55*(v-claspV))/.32);
        return stand*facing;
    }
    Paper flat(int panel,double u,double v)const;
};
}
#include "CourierPaper.inl"
