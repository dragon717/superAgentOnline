#pragma once
#include "Estuary.h"
#include "Spatial/Geography.h"
#include "CreekMix.h"
#include "Play/FieldSound.h"
#include "Play/Interface.h"
#include "Play/Regions.h"

namespace ain::tide {
// Shared by the live head, mouse and controller. The player remains owned by
// Session. Local positions in the encounter are relative to Starfall Creek.
constexpr V creekOffset{site.x-play::origin.x,site.y-play::origin.y,-play::origin.z};
struct Visit {
    using Action=play::Interface::Crossing;
    Player departure{};
    CreekMix mixer;
    bool returning=false,bridgeStart=false;
    double carry=0.;
    bool bell=false,throwing=false;
    bool close(const play::Session& game,double limit=108.)const{
        return gap(game.player.foot,site)<limit && std::abs(game.player.foot.z)<60.;
    }
    bool travel(play::Session& game,play::Interface& ui,World& world,play::Regions* stream,Action action=Action::Travel,const State* battle=nullptr){
        if(!game.canPlay())return false;
        const bool home=returning && action==Action::Travel;
        const bool bridge=bridgeStart && !returning;
        const bool low=action!=Action::HighBank;
        const V bank=low?approach:overlook;
        Player target=home?departure:game.player;
        if(bridge){
            const double y=land::bridgeCenterY+8.4;
            target.foot={land::bridgeCenterX+.52,y,land::bridgeDeckZ(y)+.04};
        }else if(!home){
            target.foot=site+bank;target.foot.z=bed(bank);
            target.yaw=low?-.73:-.738;
#if !AINCRAD_VISIONOS
            target.pitch=low?.292:.104;
#endif
        }
        const auto restore=[&](){
            if(stream)stream->collision(world,game.player.foot);
            ui.travelFailed=true;
            return false;
        };
        if(stream && !stream->collision(world,target.foot))return restore();
        const V goal=target.foot;
        auto locate=[&](){
            // Resolve against actual streamed floor faces and head clearance.
            // The continuous terrain function is just the initial height hint.
            for(double r:{0.,.30,.65,1.05,1.4,1.9}){
                for(int i=0;i<(r==0.?1:16);i++)for(double dz:{0.,.18,-.18,.36,-.36,.54,-.54,1.,-1.}){
                    V p=goal+up*dz+bearing(i*pi/8.)*r;
                    if(!groundFoot(world,p) || !game.permitted(p-play::origin))continue;
                    if(!home && !bridge && length(p-site-(low?bellSite:highBell)-up*bed(low?bellSite:highBell))>4.76)continue;
                    if(!home && battle && !battle->clear(p-site))continue;
                    target.foot=p;target.eyeZ=p.z+eyeHeight;return true;
                }
            }
            return false;
        };
        if(!locate())return restore();
        if(bridge){
            const double y=land::bridgeCenterY+.5;
            const V aim=V{land::bridgeCenterX+.58,y,land::bridgeDeckZ(y)+.045}-(target.foot+up*eyeHeight);
            target.yaw=std::atan2(aim.x,aim.y);
            target.pitch=std::atan2(aim.z,length(xy(aim)));
            bridgeStart=false;
        }
        if(!returning)departure=game.player;
        returning=!home;
        game.nearbySwell={};game.sim.waterContacts={};
        game.rest();game.unsupported=false;game.fallSpeed=0.;game.player=target;
        game.page=play::Page::Hidden;game.mapOpen=game.gmOpen=game.mapLast=false;
        game.feetDistance=0;game.headOffset={};
        ui.windows={};ui.initialized=false;ui.travelFailed=false;
        ui.returnReady=returning;ui.atCreek=close(game);ui.onLowBank=!home&&low;
        carry=0.;bell=throwing=false;
        game.emit(play::Sound::Reveal,game.head(),.45);
        return true;
    }
    static play::Sound cue(Kind k){
        using S=play::Sound;
        switch(k){
            case Kind::Step:case Kind::Stone:return S::Stone;
            case Kind::Splash:return S::Splash;
            case Kind::Settle:return S::Rumble;
            case Kind::Lock:return S::Charge;
            case Kind::Stamp:return S::Thunder;
            case Kind::Horn:case Kind::Toss:case Kind::Roll:return S::Swipe;
            case Kind::Crack:return S::Timber;
            case Kind::Impact:return S::Hit;
            case Kind::Hit:return S::Hurt;
            case Kind::Ring:return S::Unlock;
            case Kind::Chime:return S::Touch;
            case Kind::Retreat:case Kind::Finish:return S::Wind;
        }
        return S::Stone;
    }
    void onEvent(play::Session& game,const play::Command& input,const State& s,const Event& e,bool stamp){
        const auto where=e.at+creekOffset;
        const double dist=length(where-game.head());
        if(e.kind==Kind::Crack && e.other>=0 && e.other<int(s.objects.size())){
            const auto& prop=s.objects[e.other];
            auto& state=game.sim.breakage;
            const auto id=breakage::markerBase+uint32_t(e.other);
            if(state.damage(id,1.,true)){
                auto& h=state.loss->at(id);h.at=game.sim.now;
                h.azimuth=float(std::atan2(prop.fall.x,prop.fall.y));
            }
            game.scatter(where+up*(.55*prop.height),prop.fall,std::min(2.2,.42*prop.height),
                prop.kind==PropKind::Post?breakage::Kind::Wood:prop.kind==PropKind::Bell?breakage::Kind::Metal:breakage::Kind::Stone,
                breakage::markerBase+uint32_t(e.other),true);
        }
        if(e.actor>=0 && e.actor<2){
            const auto& who=s.beasts[e.actor];
            const bool stomp=e.kind==Kind::Stamp;
            if(stomp || e.kind==Kind::Splash || e.kind==Kind::Step){
                const auto foot=V{where.x,where.y,s.stand(e.at)+creekOffset.z};
                game.impactWorld(foot,who.axis,stomp?10.7:who.footRadius()*1.19,stomp?6.2:1.83,true);
            }else if(e.kind==Kind::Impact)game.impactWorld(where,who.axis,5.3,3.6,true);
        }
        const double gain=mixer.level(e,dist,stamp && e.actor==0);
        if(e.kind==Kind::Hit && e.other==2){
            const auto toward=unit(xy(s.beasts[e.actor].p-s.player.p));
            const auto& shield=input.shield;
            const bool blocking=shield.active?
                dot(shield.face.r.y,toward)>.40 && dot(xy(shield.face.p-game.feet()),toward)>.10:
                (input.guard && dot(play::heading(game.player.yaw),toward)>.47);
            const double raw=std::max(0.,game.sim.health-s.player.energy);
            game.sim.health=std::max(0.,game.sim.health-raw*(blocking?.34:1.));
            game.emit(blocking?play::Sound::Block:play::Sound::Hurt,game.feet()+up*1.2,blocking?.43:.50);
            if(game.sim.health<=0.){
                game.emit(play::Sound::Defeat,game.head(),.45);game.cancel();game.page=play::Page::Actions;
                game.mapOpen=game.gmOpen=false;
            }
        }else{
            if(gain>.0001)game.emit(cue(e.kind),where,gain,play::audio::creekFoley);
            if(e.kind==Kind::Stamp && bed(e.at)>=water(e.at) && game.sim.craters.size()<destruct::kMaxCraters)
                destruct::addSoilCrater(game.sim.craters,where,4.41,.36,.16,game.sim.now,0x74000000u+uint32_t(s.tick));
        }
    }
    static void reset(play::Session& game,Encounter& encounter){
        auto& marks=game.sim.craters;
        marks.erase(std::remove_if(marks.begin(),marks.end(),[](const auto& c){
            return (c.seed>>24)==0x74 && gap(c.center,creekOffset)<85. && c.scorch==.16;
        }),marks.end());
        game.sim.breakage.restoreCreek();game.nearbySwell={};game.clearSpellMotion();
        // The encounter and the player must start one new rewind history.
        // A snapshot from an earlier visit can contain a different bridge.
        game.history.clear();game.historyClock=game.rewindClock=0.;
        auto& bolts=game.sim.bolts;
        bolts.erase(std::remove_if(bolts.begin(),bolts.end(),[](const auto& b){
            return gap(b.end,creekOffset)<170.;
        }),bolts.end());
        auto& ripples=game.sim.waterMotion;
        ripples.active.erase(std::remove_if(ripples.active.begin(),ripples.active.end(),[](const auto& w){
            return gap(w.at,creekOffset)<170.;
        }),ripples.active.end());
        ++ripples.sequence;
        for(auto& h:game.sim.waterContacts)if(gap(h.point,creekOffset)<170.)h={};
        game.markers.clear();
        encounter.reset();
    }
    template<class Notify>
    void step(Encounter& model,play::Session& game,const play::Command& input,const Player& previous,
              double elapsed,Notify notify){
        if(!game.canPlay() || !input.tracked || !close(game)){
            bell=throwing=false;return;
        }
        if(elapsed<-.0001){
            bell=throwing=false;carry=0.;mixer={};
            int n=std::min(600,int(std::llround(-elapsed/dt)));
            while(n-->0 && model.reverse()){}
            return;
        }
        if(game.stopped || elapsed<=0.)return;
        auto& s=model.s;
        s.brokenSpans=game.sim.breakage.spans;
        if(!s.tick && game.sim.breakage.loss){
            for(size_t i=0;i<s.objects.size();++i){
                const auto id=breakage::markerBase+uint32_t(i);
                auto& prop=s.objects[i];
                if(prop.intact() && game.sim.breakage.broken(id)){
                    prop.settled=true;prop.broke=0.;
                    prop.fall=play::heading(game.sim.breakage.loss->at(id).azimuth);
                    ++s.broken;++s.version;
                }
            }
        }
        if(!s.clear(game.player.foot-site) && s.clear(previous.foot-site) &&
            gap(game.player.foot,previous.foot)<2.){
            game.player.foot=previous.foot;game.player.eyeZ=previous.eyeZ;
        }
        if(input.interact && game.page==play::Page::Hidden && !game.toolsOpen())bell=true;
        carry+=std::min(.25,elapsed);
        while(carry>=dt-1.e-8 && game.canPlay()){
            Order o;
            o.yaw=game.player.yaw;o.pitch=game.player.pitch;
            o.foot=game.player.foot-site;o.eye=game.head()-creekOffset;
            o.health=game.sim.health;o.ring=bell;o.cast=throwing;
            bell=throwing=false;
            model.advance(o);carry-=dt;
            for(const auto& impulse:game.sim.breakage.blows)
                model.strike(impulse.at-creekOffset,impulse.dir,impulse.radius,impulse.power);
            game.sim.breakage.blows.clear();
            for(const auto& beast:s.beasts)if(!beast.carrier() && beast.mode==Mode::Attack && s.tick%5==0){
                auto at=beast.horn(s.time(),0)+creekOffset;
                game.impactWorld(at,beast.axis,3.0,3.95,true);
            }
            const bool stamp=mixer.begin(s,model.events);
            for(const auto& e:model.events){
                onEvent(game,input,s,e,stamp);notify(e);
            }
        }
    }
};
} // namespace ain::tide
