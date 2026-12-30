#pragma once
#include "NeDO.h"
#include "../Spatial/Space.h"

namespace ain::nedo {
// The rendered follicles follow short rods in the local frame of the hide.
// This compact state belongs to the animal, including its rewind snapshots.
// The mesh worker receives an immutable copy, never a private animation clock.
struct Undercoat {
    enum Region { Rump, Withers, Cheek, HindLeft, HindRight, ForeLeft, ForeRight, Tail, Count };
    static constexpr int nodes=4;
    struct Rod {
        History<V> history[nodes]{};
        V offset[nodes-1]{},speed[nodes-1]{};
        void step(V restAxis,V relative,V kick,double wet){
            // Work in millimetres relative to the root. A slow step under
            // its own weight bends less than a reversal of the whole animal.
            constexpr double dt=1./60.;
            const double segment=length(restAxis)/(nodes-1);
            const V tangent=unit(restAxis);
            const V load=relative*(2.43/(1.+wet))+V{0,0,-.95-1.2*wet};
            V trial[nodes]{};double lengths[nodes]{};
            for(int j=1;j<nodes;++j){
                const double t=double(j)/(nodes-1);
                const double yield=t*t*std::min(1.,segment/25.);
                const V force=load*(1000.*dt*dt)+kick;
                const V deviation=offset[j-1]*(.80+.06*t)+speed[j-1]*(.73-.16*wet)+force*yield;
                trial[j]=restAxis*t+limit(deviation,.445*segment*t);
                lengths[j]=segment;
            }
            relaxRod(history,trial,lengths);
            V p{};
            for(int j=1;j<nodes;++j){
                p=p+unit(trial[j]-p)*segment;
                const auto delta=p-tangent*(segment*j);
                speed[j-1]=limit(delta-offset[j-1],segment*.21);
                offset[j-1]=delta;
            }
        }
        V bend()const{return offset[nodes-2];}
    };
    Rod guides[Count]{};
    V velocity{},travel{},wind{};
    double clock=0.,yaw=0.,turn=0.;
    unsigned steps=0;
    static constexpr V lay[Count]={
        {0,-59,-42},{0,-79,63},{0,-38,-12},
        {-7,-32,-54},{7,-32,-54},{-7,-38,-58},{7,-38,-58},{0,-21,-129}
    };
    // Give different lengths the same root direction and proportional travel.
    V swing(int zone)const{return guides[zone].bend()/length(lay[zone]);}
    void advance(V displacement,double rotation,V air,double wet,double elapsed){
        if(elapsed<=0.)return;
        if(elapsed>.25||length(displacement)>.40+elapsed*12.||std::abs(rotation)>1.6){
            *this={};return;
        }
        constexpr double dt=1./60.;
        const double interval=elapsed;
        while(elapsed>1.e-10){
            const double h=std::min(elapsed,dt-clock);
            travel=travel+displacement*(h/interval);
            yaw+=rotation*(h/interval);wind=wind+air*h;
            elapsed-=h;clock+=h;
            if(clock<dt-1.e-10)continue;
            const V current=travel/dt;
            const double spin=yaw/dt;
            for(int j=0;j<Count;++j){
                const bool front=j==Withers||j==ForeLeft||j==ForeRight;
                const double station=j==Cheek?.824:j==Tail?-.81:front?.331:-.44;
                const double side=j>=HindLeft&&j<=ForeRight?((j-HindLeft)%2?.141:-.141):0.;
                const V lever{station,-side,0};
                const V flow=limit(wind/dt-current-lever*spin,8.);
                const V reversal=steps?limit((velocity-current+lever*(turn-spin))*(1000.*dt),12.):V{};
                guides[j].step(lay[j],flow,reversal,std::clamp(wet,0.,1.));
            }
            velocity=current;turn=spin;travel={};wind={};clock=yaw=0.;++steps;
        }
    }
};
} // namespace ain::nedo
