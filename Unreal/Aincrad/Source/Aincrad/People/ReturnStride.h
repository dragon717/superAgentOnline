#pragma once
#include "People/TownStyle.h"

namespace ain::people::rebuild {
// A metre of travel advances the same fraction of a stride in a slow
// editorial take and on the map. Keep the original upper-body action;
// derive support and clearance from the two measured leg lengths.
struct Stride {
    static constexpr double contact=.329;
    V root,front,right;
    double scale,coverage,period,phase;
    Stride(V at,double yaw,double distance,double stature,double drape):root(at),front(heading(yaw)),right(cross(front,Z)),
        scale(stature),coverage(drape),period(stature*(2.218-.315*drape)),phase(std::fmod(distance/period+.123,1.)){}
    void fit(BodyPose& p)const{
        struct Leg { V foot,forward;double thigh,shin; } legs[2];
        const double half=.5*contact;
        const V relative=p.hip-root;
        const V axis=root+right*dot(relative,right)*.56+front*(dot(relative,front)*.096);
        const double bob=std::cos(4.*pi*(phase-half));
        double height=root.z+scale*(.846+.017*coverage-.042*bob);
        for(int j:{0,1}){
            auto& leg=legs[j];
            const double u=std::fmod(phase+(j?.5:0.),1.);
            const double release=sat((u-contact)/(1.-contact));
            const double arc=std::sin(pi*release);
            // Roll onto the heel, through a flat stance and off the toe.
            // Translate the ankle around the supporting edge so the shoe
            // does not slide as the heel rises. In flight the toe sweeps
            // back and the shin folds before the next heel strike.
            const double pitch=(1.-.42*coverage)*(u<=contact?
                .174*(1.-smooth(u/.097))-.485*smooth((u-.192)/(contact-.192)):
                -.485-.25*std::sin(pi*smooth(release/.69))+.659*smooth((release-.39)/.61));
            leg.forward=front*std::cos(pitch)+Z*std::sin(pitch);
            const double edge=pitch<0.?.189:-.079;
            const double low=.087*std::cos(pitch)-edge*std::sin(pitch);
            const double roll=(1.-std::cos(pitch))*edge-.087*std::sin(pitch);
            const double lift=arc*arc*(.188+.081*std::cos(pi*release))*(1.-.54*coverage);
            leg.foot=root+right*((j?1.:-1.)*(.094+.018*arc)*scale)+
                     front*((half-u+smooth(release))*period+roll*p.scale)+Z*(p.scale*low+lift*scale+.00045);
            leg.thigh=length(p.knee[j]-p.thigh[j]);
            leg.shin=length(p.ankle[j]-p.knee[j]);
            const V hip=axis+(p.thigh[j]-p.hip);
            const V delta=flat(hip-leg.foot);
            const double reach=(leg.thigh+leg.shin)*.991;
            const double ceiling=leg.foot.z-hip.z+root.z+std::sqrt(std::max(.0,reach*reach-dot(delta,delta)));
            height=std::min(height,ceiling);
        }
        const V shift=axis+Z*(height-root.z)-p.hip;
        for(auto* q:{&p.hip,&p.waist,&p.ribs,&p.neck,&p.head,&p.eyes,&p.crown})*q=*q+shift;
        for(int j:{0,1}){
            for(auto* q:{&p.thigh[j],&p.shoulder[j],&p.elbow[j],&p.wrist[j]})*q=*q+shift;
            const auto& leg=legs[j];
            const V hip=p.thigh[j],dir=unit(leg.foot-hip);
            const double span=length(leg.foot-hip);
            const double h=(leg.thigh*leg.thigh-leg.shin*leg.shin+span*span)/(2.*span);
            const V aim=front+right*(j?.105:-.105);
            const V pole=unit(aim-dir*dot(dir,aim));
            p.knee[j]=hip+dir*h+pole*std::sqrt(std::max(0.,leg.thigh*leg.thigh-h*h));
            p.ankle[j]=leg.foot;p.toe[j]=leg.foot+leg.forward*(.145*p.scale);
        }
        // Counter-swing follows the two actual thigh angles. Keep the
        // sampled shoulder rhythm but fold the forearm in the running
        // plane instead of sweeping the palm through the hip pocket.
        for(int j:{0,1}){
            const V outer=right*(j?1.:-1.);
            const V shoulder=p.shoulder[j],upper=p.elbow[j]-shoulder,lower=p.wrist[j]-p.elbow[j];
            const V left=unit(p.knee[1-j]-p.thigh[1-j]),own=unit(p.knee[j]-p.thigh[j]);
            const V feet=p.ankle[1-j]-p.ankle[j];
            const double drive=std::clamp(dot(left-own,front)*.68+dot(feet,front)*1.06/scale,-1.,1.);
            const V upperPitch=unit(front*(drive*1.06-.43)+outer*.27-Z*.82);
            const V lowerPitch=unit(front*.96-outer*(.072+.105*drive)+Z*(.24+1.13*drive));
            const V arm=unit(unit(upper)*.27+upperPitch*.73);
            const V fore=unit(unit(lower)*.27+lowerPitch*.73);
            p.elbow[j]=shoulder+arm*length(upper);
            p.wrist[j]=p.elbow[j]+fore*length(lower);
            p.fingers[j]=unit(fore*.85+p.fingers[j]*.15);
            p.palm[j]=unit(-outer+p.fingers[j]*dot(outer,p.fingers[j]));
        }
    }
};
} // namespace ain::people::rebuild
