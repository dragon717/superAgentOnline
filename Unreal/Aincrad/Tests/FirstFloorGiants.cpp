#include "Tide/FirstFloor.h"
#include "Tide/TideRig.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace ain;
int main(){
    std::ifstream f("LocalProof/Stream/Field.regions",std::ios::binary|std::ios::ate);
    play::Regions grid;
    assert(grid.open(f.tellg(),[&](uint64_t at,void* dst,size_t n){return bool(f.seekg(at).read(static_cast<char*>(dst),n));}));
    World w;
    for(int variant=0;variant<5;++variant){
        play::Session game;game.mode=play::Entry::Field;game.page=play::Page::Hidden;
        game.kept.coins=54;game.kept.ore=7;game.sim.health=81.;
        play::Interface ui; ui.settings.rim=.37;ui.settings.occlusion=.72;
        tide::Visit visit;
        auto home=game.player;
        assert(grid.collision(w,home.foot));
        const auto bank=variant==0||variant==2?play::Interface::Crossing::LowBank:play::Interface::Crossing::HighBank;
        assert(visit.travel(game,ui,w,&grid,bank));
        auto where=game.player.foot;
        if(variant==0){
            ++game.kept.ore;
            std::vector<uint8_t> checkpoint;
            assert(game.save(checkpoint,&visit.departure));
            play::Session restored;
            assert(restored.load(checkpoint));
            assert(length(restored.player.foot-home.foot)<.001 && restored.kept.ore==8);
            assert(length(game.player.foot-where)<.001);
            --game.kept.ore;
        }
        assert(canStand(w,game.player,where) && visit.returning && visit.close(game));
        std::cout<<"Arrival "<<where.x<<","<<where.y<<","<<where.z<<" | terrain faces "<<w.faces.size()<<std::endl;
        tide::Encounter model;
        auto& s=model.s;auto& a=s.beasts[0];auto& b=s.beasts[1];
        int steps=0,wet=0,locks=0,hits=0,bells=0,lures=0,kicks=0;
        double slip=0,locked=0,lead=10.,lastLock[2]={-99.,-99.};
        auto record=[&](const tide::Event& e){
            using K=tide::Kind;
            if(e.kind==K::Lock){++locks;lastLock[e.actor]=e.time;}
            if(e.kind==K::Stamp || e.kind==K::Horn)lead=std::min(lead,e.time-lastLock[e.actor]);
            steps+=e.kind==K::Step; wet+=e.kind==K::Splash; hits+=e.kind==K::Impact;
            bells+=e.kind==K::Ring;lures+=e.kind==K::Chime;kicks+=e.kind==K::Hit;
        };
        for(int i=0;i<1800;++i){
            const auto previous=game.player;
            play::Command cmd;
            cmd.interact=(variant==1 || variant==3 || variant==4) && i==180;
            if(variant==2 && i==300){visit.throwing=true;cmd.look=true;cmd.yaw=1.11;cmd.pitch=-.12;}
            // Repeat the same bell input. Only the retreat changes.
            if(variant==4 && i>220 && i<=508){cmd.look=true;cmd.yaw=0.;cmd.drive=-1.;}
            auto prior=s.beasts;
            assert(grid.collision(w,game.player.foot));
            double now=game.sim.now;
            game.advance(w,cmd,tide::dt);
            visit.step(model,game,cmd,previous,game.sim.now-now,record);
            for(const auto& beast:s.beasts){
                if(beast.committed)locked=std::max(locked,length(beast.axis-beast.lock));
                auto pose=tide::rig::Pose(beast,s.time());
                for(int leg=0;leg<4;leg++){
                    auto& foot=beast.feet[leg];auto& before=prior[beast.id].feet[leg];
                    if(before.span==0 && foot.span==0)slip=std::max(slip,tide::gap(foot.sole,before.sole));
                    assert(length(tide::rig::point(pose.maps[11+4*leg],tide::rig::leg[beast.id][leg][3])-foot.sole)<1.e-6);
                }
            }
            if(i==420){
                auto tick=s.tick;
                game.stopped=true;visit.step(model,game,{},game.player,.2,record);game.stopped=false;
                auto dropped=cmd;dropped.tracked=false;visit.step(model,game,dropped,game.player,.2,record);
                assert(tick==s.tick);
            }
        }
        std::cout<<"Run "<<variant<<" "<<label(s.outcome)<<" "<<s.ending<<" s | attacks "<<a.blows<<"/"<<b.blows
            <<" hit "<<hits<<" bell "<<bells<<" lure "<<lures<<" locks "<<locks<<" lead "<<lead
            <<" yaw change "<<locked<<" slip "<<slip<<" steps "<<steps<<" splashes "<<wet
            <<" broken "<<s.broken<<" playerHits "<<kicks<<" hp "<<game.sim.health<<std::endl;
        assert(steps+wet>8 && lead>1 && locks>0 && locked<1.e-6 && slip<.001);
        if(variant==0)assert(s.outcome==tide::Outcome::Repelled && a.landed>0 && b.landed>0 && s.broken>0 && wet>0);
        if(variant==1)assert(s.outcome==tide::Outcome::Crossing && bells==1);
        if(variant==2)assert(lures==1);
        if(variant==3)assert(bells==1 && kicks>0 && game.sim.health<81.);
        if(variant==4)assert(bells==1 && kicks==0 && game.sim.health==81.);
        const auto tick=s.tick;
        if(game.defeated()){
            assert(kicks>0);
            visit.step(model,game,{},game.player,-.5,record);
            assert(s.tick==tick);
            game.recoverTrial();assert(game.canPlay());
        }
        visit.step(model,game,{},game.player,-.5,record);
        assert(s.tick+30==tick);
        tide::Visit::reset(game,model);
        assert(!s.tick && !s.broken && !model.reverse());
        const auto hp=game.sim.health;
        assert(visit.travel(game,ui,w,&grid));
        assert(!visit.returning && !visit.close(game));
        assert(length(home.foot-game.player.foot)<.005 && ui.settings.rim==.37 && ui.settings.occlusion==.72);
        assert(game.kept.coins==54 && game.kept.ore==7 && hp==game.sim.health);
    }
    std::cout<<"PASS Floor 1 streaming, travel, stance, attack, two outcomes, loss of input, reversal, local reset and return"<<std::endl;
}
