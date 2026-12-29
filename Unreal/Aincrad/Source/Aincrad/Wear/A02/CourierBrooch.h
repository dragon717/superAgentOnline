#pragma once
#include "CourierCollar.h"
namespace ain::a02 {
// A02. The ornament sits on the roll. A concealed placket reaches the solver's lower clasp.
// All returns below are chest-local metres, before the single pose scale.
struct Brooch {
    MantleCut cut;
    double rise=.053;
    explicit Brooch(const MantleCut& c={}):cut(c){}
    Point center(Point contact)const{return {contact.x,contact.y-.004,contact.z+rise};}
    Point roll(int panel,double u,double v,Point contact)const{
        const bool back=cut.rear(panel);
        const double angle=u*cut.quarter,x=std::sin(angle),y=u>=1.?0.:std::cos(angle);
        const double front=back?0.:y*y*y,tip=back?0.:1.-cut.ease(u/.46);
        const double fall=.5-.5*std::cos(3.141592653589793*v);
        const double loop=std::sin(3.141592653589793*v);
        const double tuck=std::sin(6.283185307179586*v+.64*x)*loop;
        Point b=center(contact);
        const double neck=.107+.003*(back?y:0.)-.027*front;
        const double base=.058-.014*front;
        double z=neck+(base-neck)*fall+.010*loop-.004*tuck;
        const double r=.077+.043*fall+.008*loop-.0047*tuck;
        const double depth=(back?.081:.080)+.024*fall+.007*loop-.003*tuck;
        double dx=x*r;
        double dy=(back?-1.:1.)*y*depth;
        // Both front returns taper into the mount, with a continuous ivory inset.
        dx+=front*(.001+.001*loop);
        dy+=(b.y-.009+.006*fall-dy)*tip;
        z+=(b.z+.004-.019*fall-z)*tip;
        return {cut.hand(panel)*dx,dy,z};
    }
    Point lining(int panel,double u,double v)const{
        auto a=Collar(cut).inner(panel,u,v);
        if(!cut.rear(panel)){
            double f=1-cut.ease(u/.93);
            a.z+=.034*f;
            a.y-=.004*f;
        }
        return a;
    }
    // Top is sewn to the lower return. The last edge moves with the deformed cape.
    double seatV(int panel,double u)const{
        if(cut.rear(panel))return .134;
        return .134+(cut.claspV-.134)*(1.-cut.ease(u/.46));
    }
    Point seat(int panel,double u,double v,Point contact,Point edge)const{
        auto a=roll(panel,u,1.,contact);
        const double turn=std::sin(v*3.141592653589793);
        const double x=std::sin(u*cut.quarter),y=std::cos(u*cut.quarter)*(cut.rear(panel)?-1.:1.);
        return {a.x+(edge.x-a.x)*v+cut.hand(panel)*x*.003*turn,
                a.y+(edge.y-a.y)*v+y*(.0032*turn+.0015*v),
                a.z+(edge.z-a.z)*v-.004*turn};
    }
    Mark ornament(int panel,int repeat,double t)const{
        // Two split-leaf scrolls at the front, three across the longer back turn.
        const double start=cut.rear(panel)?.01:.19, cycles=cut.rear(panel)?3.:2.;
        const double turn=6.283185307179586*std::clamp(t,0.,1.);
        double u=.5-.457*std::cos(turn);
        double v=.465+.232*std::sin(turn)+.123*std::sin(2.*turn);
        return {panel,start+(1.-start)*(repeat+u)/cycles,v,.00245,.0013+.0008*std::sin(turn*.5)};
    }
    int ornaments(int panel)const{return cut.rear(panel)?3:2;}
    Point strap(Point contact,int panel,double t)const{
        Point a=center(contact);
        double s=cut.hand(panel);
        return {a.x+s*(.005+.003*std::sin(3.141592653589793*t)),
                a.y-.004+t*(contact.y-a.y+.009)+.0025*std::sin(3.141592653589793*t),
                a.z-(rise-.001)*t};
    }
    Point frog(Point contact,int panel,double t)const{
        Point a=center(contact);double s=cut.hand(panel);
        double phi=6.283185307179586*t;
        return {a.x+s*(.009+.014*(1-std::cos(phi))),
                a.y-.003-.001*(1-std::cos(phi))+.001*std::sin(phi),
                a.z+.003*(1-std::cos(phi))+.006*std::sin(phi)};
    }
};
}
