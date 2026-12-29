#pragma once
#include "Interface.h"
#include "Regions.h"
#include "Spatial/Geography.h"
#include "Tide/Estuary.h"

namespace ain::play::waypoint {
// The camera remains attached to the same player. Only the foot translation
// changes. The validated departure is also the checkpoint while airborne.
struct Flight {
    Player departure{};
    V goal{};
    double clock=0.,duration=0.,height=0.,settle=0.,launch=0.;
    int destination=-1,source=-1;
    bool active=false;
    static bool clear(const World& world,const Session& s,V p,const tide::State* encounter){
        auto validFoot=[&](V at){
            if(!s.permitted(at-origin))return false;
            if(encounter && length(flat(at-tide::site))<120. && !encounter->clear(at-tide::site))return false;
            if(at.z<40. && world.buoyantFoot && world.buoyantFoot(at)>=at.z-.015)return false;
            if(length(flat(at-origin-s.sim.boar.p))<1.7 && s.sim.boar.active())return false;
            for(const auto& tree:s.sim.trees){
                if(!tree.severed && std::abs(at.z-origin.z-tree.rootPos.z)<bodyHeight &&
                   length(flat(at-origin-tree.rootPos))<bodyRadius+flora::trunkBaseRadius(tree.genome))return false;
            }
            for(const auto& site:sites)if(length(flat(at-site.statue()))<1.68)return false;
            return true;
        };
        if(!validFoot(p))return false;
        for(int d=0;d<8;d++){
            auto v=p+heading(d*pi/4.)*.32;
            if(!groundFoot(world,v) || std::abs(v.z-p.z)>.234 || !validFoot(v))return false;
        }
        return true;
    }
    static bool locate(const World& world,const Session& s,V hint,V& result,const tide::State* encounter,V avoid={}){
        for(double r:{0.,.36,.82,1.38,2.15,3.,4.5})for(int k=0;k<(r?16:1);k++){
            auto candidate=hint+heading(k*pi/8.)*r;
            if(length(candidate-avoid)<1.5)continue;
            for(double dz:{0.,.2,-.2,.4,-.4,.65,-.65,.95,-.95,1.3,-1.3,1.7,-1.7}){
                V p=candidate+Z*dz;
                if(groundFoot(world,p) && clear(world,s,p,encounter)){result=p;return true;}
            }
        }
        return false;
    }
    bool begin(Session& s,Interface& ui,World& world,Regions* regions,int requested,const tide::State* encounter=nullptr){
        if(active || !s.canPlay() || (!valid(requested) && requested!=Interface::rescueRequest))return false;
        const bool escape=requested==Interface::rescueRequest;
        World preview;
        auto trySite=[&](int i){
            const V hint=sites[i].landing;
            if(regions && !regions->sampleCollision(preview,hint))return false;
            if(!locate(regions?preview:world,s,hint,goal,encounter,escape?s.player.foot:V{}))return false;
            destination=i;
            return true;
        };
        if(escape){
            // A slow encounter should lead to a quieter nearby shrine. Do not
            // pick the same battle ground or a few centimetres of the same wall.
            std::array<std::pair<double,int>,Count> ranked;
            for(int i=0;i<Count;i++){
                V site=sites[i].landing;
                double score=length(site-s.player.foot);
                if(length(flat(site-tide::site))<170.)score+=30000.;
                if((s.player.foot.z>levelRise-1)!=(i==Stair))score+=20000.;
                ranked[i]={score,i};
            }
            std::sort(ranked.begin(),ranked.end());
            bool found=false;
            for(auto item:ranked)if(trySite(item.second)){found=true;break;}
            if(!found)return false;
        }else if(!trySite(requested))return false;
        departure=s.player;
        source=nearest(departure.foot);
        if(length(departure.foot-sites[source].landing)>25.)source=-1;
        double distance=length(goal-departure.foot);
        duration=std::clamp(1.45+std::log1p(distance*.03)*.91,1.45,7.45);
        if(ui.reduced())duration*=1.22;
        // Give the departure statue a visible opening beat. A mid-field
        // rescue with no shrine nearby can start moving immediately.
        launch=source>=0?.56:0.;
        duration+=launch;
        height=std::clamp(.5+distance*.14,.55,68.);
        clock=settle=0.;active=true;
        if(s.kept.fruit.hand>=0){
            s.kept.fruit.hand=-1;s.kept.fruit.stowed=true;s.kept.fruit.v={};
            ++s.kept.revision;
        }
        s.rest();
        s.mapOpen=s.gmOpen=s.mapLast=false;s.page=Page::Hidden;
        s.sim.waterContacts={};s.nearbySwell={};s.shelter.ready=false;
        s.unsupported=false;s.fallSpeed=0.;s.bodyLift=0.;s.feetDistance=0;
        ui.chart.end(true);ui.chart.directory=ui.chart.denied=false;
        ui.flying=true;ui.flightRequest=-1;ui.initialized=false;
        ui.trouble.dismiss(ui.trouble.prior);
        s.emit(Sound::Enter,s.head(),.42);
        return true;
    }
    V path(double fraction)const{
        // Ease the departure and approach separately. The initial lift and
        // final descent have negligible horizontal velocity at both ends.
        const bool descend=departure.foot.z>levelRise-1.;
        const bool climb=goal.z>levelRise-1.;
        if(climb!=descend){
            // Cross the upper slab at the stair opening, not along a chord
            // through the ceiling. The final short leg stays above the slab.
            const V portal{0,stairEnd-3.,levelRise+2.5};
            const double t=descend?1.-sat(fraction):sat(fraction);
            const V top=descend?departure.foot:goal;
            const V bottom=descend?goal:departure.foot;
            if(t>=.86){
                const double u=smooth((t-.86)/.14);
                return portal*(1.-u)+top*u;
            }
            const double u=smooth((t-.12)/.56);
            V point=bottom*(1.-u)+V{portal.x,portal.y,82.}*u;
            point.z+=std::max(0.,82.-bottom.z)*smooth(t/.30)*(1.-u);
            point.z+=(portal.z-82.)*smooth((t-.68)/.18);
            return point;
        }
        const double t=sat(fraction),u=smooth((t-.15)/.70);
        V p=departure.foot*(1.-u)+goal*u;
        const double lift=smooth(t/.28)*smooth((1.-t)/.28);
        double apex=std::max(departure.foot.z,goal.z)+height;
        if(!climb)apex=std::min(apex,levelRise-8.);
        p.z+=(apex-p.z)*lift;
        if(!climb && t>.15 && t<.85){
            const double ground=land::field(p.x,p.y);
            p.z+=std::max(0.,ground+3.-p.z)*smooth((t-.15)/.05)*smooth((.85-t)/.05);
        }
        return p;
    }
    bool unfold(int place)const{
        if(!valid(place))return false;
        if(!active)return place==destination && settle>0.;
        if(place==source && (source==destination || clock<launch+.42))return true;
        // The arriving wings begin to lift on final descent and finish
        // at eye level, so the opening remains visible to the traveller.
        return place==destination && duration-clock<=.22;
    }
    void translate(Session& s,V at)const{
        s.player.foot=at;
        s.player.eyeZ=at.z+departure.eyeZ-departure.foot.z;
    }
    void finish(Session& s,Interface& ui,bool arrived){
        translate(s,arrived?goal:departure.foot);
        s.unsupported=false;s.fallSpeed=0;s.shelter.ready=false;
        s.headOffset={};s.voluntaryTravel=0;s.hand={};s.waitOpen={true,true};s.waitingRelease=true;
        active=false;settle=arrived?1.18:0.;ui.flying=false;ui.initialized=false;ui.chart.denied=!arrived;
        if(!arrived){s.mapLast=true;s.mapOpen=true;}
        ui.chart.nearMe();
        s.emit(arrived?Sound::Reveal:Sound::Denied,s.head(),.48);
    }
    bool advance(Session& s,Interface& ui,World& world,Regions* regions,const Command& input,double dt,const tide::State* encounter=nullptr){
        if(!active)return false;
        if(!input.tracked || !std::isfinite(dot(input.headOffset,input.headOffset))){
            s.hasTracking=false;return true;
        }
        s.hasTracking=true;s.headOffset=input.headOffset;
        if(input.look && std::isfinite(input.yaw) && std::isfinite(input.pitch)){
            s.player.yaw=input.yaw;s.player.pitch=std::clamp(input.pitch,-1.546,1.546);
        }
        if(input.order==Order::Back || input.order==Order::Leave){
            finish(s,ui,false);
            if(input.order==Order::Leave)s.act(Order::Leave);
            return true;
        }
        dt=std::clamp(dt,0.,.083333);
        s.elapsed+=dt;s.offline(dt);s.voluntaryTravel=0;
        s.cooldown=std::max(0.,s.cooldown-dt);
        if(!s.stopped){
            int steps=std::max(1,int(std::ceil(dt*90.)));
            for(int j=0;j<steps;++j)s.stepWorld(dt/steps);
        }
        clock=std::min(duration,clock+dt);
        translate(s,path((clock-launch)/(duration-launch)));
        if(clock>=duration){
            World target;
            // Revalidate after any intervening damage before committing a
            // new collision centre or releasing the user's movement controls.
            const bool landed=(!regions || regions->sampleCollision(target,goal)) &&
                locate(regions?target:world,s,goal,goal,encounter) &&
                (!regions || regions->collision(world,goal));
            if(!landed && regions)regions->collision(world,departure.foot);
            finish(s,ui,landed);
        }
        return true;
    }
};
}
