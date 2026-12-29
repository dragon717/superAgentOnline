#include "Play/Interface.h"
#include "Play/Environment.h"
#include "Tide/FirstFloor.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <cstdio>
using namespace ain;
using namespace ain::play;
int main(){
    SpatialSettings p;
    std::set<std::string> keys;
    eachWorldSetting(p,[&](const char* name,double& x){
        assert(keys.insert(name).second);
        x=std::numeric_limits<double>::quiet_NaN();
    });
    assert(keys.size()==size_t(worldCount+environmentCount));p.clamp();
    eachWorldSetting(p,[](const char*,double value){assert(std::isfinite(value));});
    assert(p.leafChroma==.77 && p.leafValue==.70 && p.transmission==.62 && p.rake==.50 && p.rim==.73);
    Session s;s.mode=Entry::Field;s.page=Page::Hidden;s.gmOpen=true;
    Interface ui;ui.gmTab=3;ui.draw(s);s.elapsed+=1.;ui.draw(s);
    auto hit=[&](int id){
        assert(ui.enabledButton(id));
        const Pane* b=nullptr;
        for(int i=0;i<ui.count;++i)if(ui.panels[i].id==id)b=&ui.panels[i];
        assert(b);
        const auto point=ui.position(id,b->x,b->y);
        assert(ui.selectRay(s.head(),unit(point-s.head()))==id);
        assert(ui.selectTip(point)==id);
#if SAO_SPATIAL_UI
        assert(ui.adjust(id));
#else
        Command c;assert(ui.accept(c,id,InputType::Desktop,s.elapsed));
        s.elapsed+=.27;
#endif
        ui.draw(s);
    };
    hit(148);assert(ui.gmTab==environmentTab);
    ui.settings.blur=4.5;ui.settings.direct=false;
    hit(162);assert(ui.settings.transmission==1. && ui.settings.rake==.18);
    hit(161);assert(ui.settings.transmission==.62 && ui.settings.rake==.50);
    assert(ui.settings.blur==4.5 && !ui.settings.direct);
    for(int pageIndex=0;pageIndex<environmentPages;pageIndex++){
        hit(149+pageIndex);assert(ui.environmentPage==pageIndex);
        for(int k=0;k<worldRows;k++){
            auto spec=environmentRow(pageIndex,k);
            const auto range=spec.range;
            const double fresh=ui.settings.*(range.member);
            assert(std::abs(range.value(fresh)-fresh)<1e-6);
            assert(!range.set(ui.settings,std::numeric_limits<double>::quiet_NaN()));
            range.set(ui.settings,-8.);assert(ui.settings.*(range.member)==range.lo);
            range.set(ui.settings,8.);assert(std::abs(ui.settings.*(range.member)-range.hi)<1e-6);
            ui.draw(s);hit(102);assert(ui.settings.*(range.member)==fresh);
        }
        hit(165);assert(ui.environmentPage==(pageIndex+1)%environmentPages);
        hit(164);assert(ui.environmentPage==pageIndex);hit(163);
    }
    hit(159);assert(ui.crossing==Interface::Crossing::LowBank);hit(160);
    assert(ui.crossing==Interface::Crossing::HighBank);
    const auto dry=environment::sample(p,s.sim);
    auto force=[&](auto wind,double open){return environment::force(wind,p,{123,234,0},open);};
    assert(force(dry,.1)<force(dry,.9));
    s.sim.now+=.5;assert(force(dry,.9)!=force(environment::sample(p,s.sim),.9));
    s.sim.now-=.5;assert(force(dry,.9)==force(environment::sample(p,s.sim),.9));
    p.windBearing=90.;const auto east=environment::sample(p,s.sim);
    assert(east.direction.x>.99999 && std::abs(east.direction.y)<1.e-6);
    p.windSpeed=0.;s.sim.weather.active=true;s.sim.weather.t=30;
    assert(force(environment::sample(p,s.sim),1.)==0);
    p.windSpeed=4.;assert(environment::sample(p,s.sim).speed>0.);
    auto far=environment::sample(p,s.sim,s.sim.weather.eye+V{0,100,0});
    assert(std::abs(far.speed-4.)<1.e-6 && far.direction.x>.999);
    const auto near=environment::sample(p,s.sim,s.sim.weather.eye+V{0,1,0});
    assert(std::abs(near.speed-far.speed)>.01);
    hit(167);
    assert(ui.settings.poseRate==30 && ui.settings.windReach==48 && ui.settings.reducedCloudSampling);
#if AINCRAD_VISIONOS
    assert(ui.settings.shadowReach==14. && ui.settings.groundReach==.62);
#else
    assert(ui.settings.shadowReach==65. && ui.settings.groundReach==.90);
#endif
    hit(161);assert(!ui.settings.reducedCloudSampling);
#if AINCRAD_VISIONOS
    assert(ui.settings.shadowReach==24.);
#endif
    p.balance=2.;assert(std::abs(environment::keyFactor(p)/p.keyGain-2.)<1.e-6);
    assert(std::abs(environment::skyFactor(p)/p.skyGain-.5)<1.e-6);
    std::printf("PASS %zu unique settings, 10 pages, presets, resets, physical destinations, wind exposure and reversal\n",keys.size());
}
