#include "Play/Wayflight.h"
#include <fstream>
#include <iostream>
#include <cassert>
using namespace ain;
using namespace ain::play;
namespace wp=ain::play::waypoint;
int main(){
    std::ifstream file("LocalProof/Stream/Field.regions",std::ios::binary|std::ios::ate);
    Regions pages;
    bool ioFailure=false;
    assert(pages.open(file.tellg(),[&](uint64_t off,void* dst,size_t n){
        return !ioFailure && bool(file.seekg(off).read(static_cast<char*>(dst),n));
    }));
    Session s;s.mode=Entry::Field;s.page=Page::Hidden;s.catalogue=pages.objects();
    Interface ui;
    World world;
    assert(pages.collision(world,s.player.foot));
    s.kept.coins=868;s.kept.ore=7;s.sim.health=64;s.kept.fruit.stowed=true;s.kept.fruit.bites=1;
    auto* identity=&s.player;
    auto* catalogue=s.catalogue.get();
    auto frame=[&](){s.elapsed+=.35;ui.draw(s);};
    auto tap=[&](int id){
        for(int j=0;j<ui.count;j++)if(ui.panels[j].id==id){
            auto& p=ui.panels[j];
            auto at=ui.position(id,p.x,p.y,.004);
            for(double eye:{-.032,.032}){
                const auto from=s.head()+X*eye;
                assert(ui.selectRay(from,unit(at-from))==id);
            }
            assert(ui.selectTip(at)==id);
            Command cmd;
            assert(ui.accept(cmd,id,InputType::Finger,s.elapsed));
            assert(cmd.order==Order::None);frame();return;
        }
        std::cerr<<"missing button "<<id<<"\n";std::abort();
    };
    wp::Flight f;
    Command c;c.look=true;c.yaw=.61;c.pitch=-.2;
    for(int i=0;i<wp::Count;++i){
        s.act(Order::Map);frame();frame();
        tap(wp::Directory);
        assert(ui.chart.directory && !ui.ready(32) && !ui.ready(39));
        tap(wp::First+i);
        assert(ui.flightRequest==i);
        auto prior=s.player.foot;
        if(!f.begin(s,ui,world,&pages,i)){std::cerr<<"landing failed at "<<i<<"\n";return 3;}
        assert(length(s.player.foot-prior)<1e-7);
        assert(!f.begin(s,ui,world,&pages,i));
        int n=0;
        while(f.active){
            c.tracked=n!=9;
            auto last=s.player.foot;
            assert(f.advance(s,ui,world,&pages,c,1./60.));
            if(!c.tracked)assert(length(s.player.foot-last)==0.);
            assert(&s.player==identity && catalogue==s.catalogue.get() && s.kept.coins==868 &&
                   s.kept.ore==7 && s.kept.fruit.bites==1 && s.sim.health==64);
            assert(std::abs(s.player.yaw-.61)<1.e-8 && std::abs(s.player.pitch+.2)<1.e-8);
            assert(std::isfinite(length(s.player.foot)) && ++n<540);
        }
        assert(n>30 && !ui.flying && !ui.chart.denied && !s.mapOpen);
        assert(canStand(world,s.player,s.player.foot) && s.permitted(s.feet()));
        assert(length(s.player.foot-wp::sites[i].landing)<5.);
        assert(length(s.player.foot-wp::sites[i].statue())>1.68);
        std::cout<<"land "<<i<<" frames="<<n<<" foot="<<s.player.foot.x<<","<<s.player.foot.y<<","<<s.player.foot.z<<std::endl;
    }
    const auto safe=s.player.foot;
    ioFailure=true;assert(!f.begin(s,ui,world,&pages,wp::Square) && length(s.player.foot-safe)==0.);
    ioFailure=false;assert(f.begin(s,ui,world,&pages,wp::Square));
    for(int i=0;i<25;i++)assert(f.advance(s,ui,world,&pages,c,.016));
    c.order=Order::Back;
    assert(f.advance(s,ui,world,&pages,c,.016) && !f.active && length(s.player.foot-safe)==0.);
    c.order=Order::None;s.mapOpen=false;
    assert(f.begin(s,ui,world,&pages,Interface::rescueRequest));
    while(f.active)f.advance(s,ui,world,&pages,c,1./30.);
    assert(length(s.player.foot-safe)>1.4 && canStand(world,s.player,s.player.foot));
    wp::Trouble check;
    for(int i=0;i<450;++i)check.tick(i/90.,true,.04,.03);
    assert(!check.reason);
    for(int i=0;i<100;++i)check.tick(5.+i/60.,true,.02,0.);
    assert(check.reason==wp::Trouble::Blocked);
    check={};
    for(int i=0;i<100;++i)check.tick(i/19.,true,0,0);
    assert(check.reason==wp::Trouble::Slow);
    check={};check.tick(0,true,0,0);check.tick(1.5,true,0,0);
    assert(check.reason==wp::Trouble::Stalled);
    check.tick(2.,false,0,0);assert(!check.reason);
    std::cout<<"PASS safe flights, identity, no duplicates, collision I/O failure, cancellation, lost tracking and stall alerts\n";
}
