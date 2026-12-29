#include "Tide/FirstFloor.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace ain;
namespace {
struct Result {
    int sources=0,played=0,wet=0,locked=0,warnings=0,impacts=0,hits=0;
    uint64_t tick=0;
    double peak=0.;
};
Result exercise(int hz,bool high,bool ring){
    play::Session game;
    game.mode=play::Entry::Field;game.page=play::Page::Hidden;
    const auto p=high?tide::overlook:tide::approach;
    game.player.foot=tide::site+p;
    game.player.foot.z=high?11.0079:4.079;
    game.player.eyeZ=game.player.foot.z+eyeHeight;
    game.player.yaw=high?-.738:-.73;game.player.pitch=high?.104:.292;
    tide::Visit visit;
    tide::Encounter model;
    Result result;
    for(int i=0;i<hz*24;++i){
        play::Command c;
        c.interact=ring && i==3*hz;
        game.elapsed=double(i+1)/hz;
        visit.step(model,game,c,game.player,1./hz,[&](const tide::Event& e){
            ++result.sources;
            result.locked+=e.kind==tide::Kind::Lock;
            result.impacts+=e.kind==tide::Kind::Impact;
        });
        for(const auto& event:game.events){
            ++result.played;
            result.wet+=event.cue==play::Sound::Splash;
            result.warnings+=event.cue==play::Sound::Charge;
            result.hits+=event.cue==play::Sound::Hit;
            assert(std::isfinite(event.level) && event.level>0. && event.level<=.66);
            result.peak=std::max(result.peak,event.level);
            if(event.cue==play::Sound::Splash || event.cue==play::Sound::Rumble ||
               event.cue==play::Sound::Swipe || event.cue==play::Sound::Wind){
                assert(event.id==play::audio::creekFoley);
                assert(play::audio::legacyIndex(event)==-1);
            }
        }
        game.events.clear();
    }
    result.tick=model.s.tick;
    assert(result.tick==1440 && result.locked==result.warnings && result.locked>0);
    assert(result.played<result.sources && result.wet>0 && result.wet<40);
    assert(result.impacts==result.hits && result.hits>0);
    // A time reversal or tracking interruption must never replay a saved sound queue.
    const auto noop=[](const tide::Event&){assert(false);};
    visit.step(model,game,{},game.player,-.5,noop);
    assert(model.s.tick==1410 && game.events.empty());
    play::Command dropped;dropped.tracked=false;dropped.interact=true;
    visit.step(model,game,dropped,game.player,.2,noop);
    assert(model.s.tick==1410 && game.events.empty());
    return result;
}
}
int main(){
    for(int pass=0;pass<3;pass++){
        auto a=exercise(60,pass!=0,pass==2);
        for(int hz:{24,30,72,90,120}){
            auto b=exercise(hz,pass!=0,pass==2);
            assert(a.sources==b.sources && a.played==b.played && a.locked==b.locked && a.wet==b.wet && a.impacts==b.impacts);
        }
        std::printf("PASS bank=%s ring=%d events=%d played=%d wet=%d locks=%d kept=%d hits=%d peak=%.3f\n",
            pass?"high":"low",pass==2,a.sources,a.played,a.wet,a.locked,a.warnings,a.hits,a.peak);
    }
    play::Event ordinary;ordinary.cue=play::Sound::Splash;
    assert(play::audio::legacyIndex(ordinary)>=0);
    assert(tide::CreekMix::attenuation(0.)>tide::CreekMix::attenuation(15.));
    assert(tide::CreekMix::attenuation(100.)==0.);
}
