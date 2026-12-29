// Merged GM input contract. This uses actual panels, contact coordinates and
// repeated presses. No disk preferences or user saves are involved.
#include "Play/Interface.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
using namespace ain;
using namespace ain::play;
static auto snapshot(const SpatialSettings& settings){
    std::map<std::string,double> v;
    eachWorldSetting(settings,[&](const char* key,double q){assert(v.emplace(key,q).second);});
    assert(v.size()==size_t(worldCount+environmentCount));return v;
}
int main(){
    int phases=0,positions=0,edges=0;
    for(int hand:{left,right})for(double z:{1.32,1.79})for(double fov:{60.,88.,105.}){
        Session s;Interface ui;
        s.mode=Entry::Field;s.page=Page::Hidden;s.gmOpen=true;s.dominant=hand;
        s.player.eyeZ=origin.z+z;ui.settings.desktopFov=fov;
        ui.settings.blur=4.5;ui.settings.direct=false;ui.settings.reach=.42;
        ui.gmTab=3;
        auto repaint=[&]{s.elapsed+=.27;ui.draw(s);};repaint();repaint();
        auto pane=[&](int id)->Pane{
            for(int j=0;j<ui.count;j++)if(ui.panels[j].id==id)return ui.panels[j];
            std::fprintf(stderr,"missing id=%d tab=%d page=%d\n",id,ui.gmTab,ui.environmentPage);std::abort();
        };
        auto touch=[&](int id){
            auto p=pane(id);auto at=ui.position(id,p.x,p.y);
            assert(ui.selectTip(at)==id && ui.selectRay(s.head(),unit(at-s.head()))==id);
#if SAO_SPATIAL_UI
            assert(ui.adjust(id));
#else
            Command c;assert(ui.accept(c,id,InputType::Desktop,s.elapsed));
            assert(c.order==Order::None);
#endif
            repaint();++phases;
        };
        auto drag=[&](int id,double f,bool leave=false){
            auto p=pane(id);
            V point=ui.position(id,p.x+p.rail.half*(2.*f-1.),p.y+p.rail.y);
            Command c;
            assert(ui.selectTip(point)==id&&ui.selectRay(s.head(),unit(point-s.head()))==id);
#if SAO_SPATIAL_UI
            assert(ui.beginSlider(1-hand,47,id));
            assert(!ui.beginSlider(hand,81,id));
            assert(ui.slide(c,point));
            assert(!ui.adjust(148) && !ui.adjust(132));
            if(!leave)ui.endMove();
#else
            assert(ui.pointerSlider(c,s.head(),unit(point-s.head()),true,true));
            assert(!ui.adjustWorld(148) && !ui.adjustWorld(132));
            if(!leave)ui.pointerSlider(c,s.head(),{},false,false);
#endif
            assert(c.order==Order::None);repaint();++positions;
        };
        if(hand==left&&z==1.32&&fov==88.){
            const auto settings=snapshot(ui.settings);
            touch(169);assert(ui.gmTab==Interface::lessonTab);
            auto& lab=ui.lessonDesk;
            for(int k=1;k<=lesson::count;++k){
                touch(182);touch(187+(k-1)/20);touch(202+((k-1)/10)%2);touch(192+(k-1)%10);
                assert(lab.topic==k&&lab.directory==-1&&!lab.reference);
                const auto& spec=lab.item();
                drag(121,.0);assert(lab.level==spec.lo);
                touch(107);assert(lab.level==spec.lo+1);
                drag(121,1.);assert(lab.level==spec.hi);
                touch(106);assert(lab.level==spec.hi-1);
                touch(185);assert(lab.selected()==spec.reference);touch(185);
                if(lesson::animated(k)){
                    touch(183);assert(lab.paused);int t=lab.frame;repaint();assert(t==lab.frame);
                    touch(186);assert(lab.frame==(t+1)%360&&lab.paused);
                    touch(183);assert(!lab.paused);
                }
                touch(184);assert(lab.level==spec.initial&&!lab.reference);
                assert(ui.count<int(ui.panels.size()));
            }
            touch(181);assert(lab.topic==1);touch(180);assert(lab.topic==100);
            touch(169);assert(lab.directory==9);touch(182);assert(lab.directory<0);
            assert(snapshot(ui.settings)==settings);
            std::printf("PASS game GM 100 lessons with pointer, tip and ray input, independent from world settings\n");
        }
        touch(132);touch(146);touch(142);drag(121,.72);
        const int actor=ui.residents.target;const auto cut=ui.residents.current().value[portrait::Length];
        const auto pose=ui.residents.current().revision;
        assert(cut>110);
        touch(148);assert(ui.environmentPage==-1);
        for(int j=0;j<environmentPages;j++){
            touch(149+j);assert(ui.environmentPage==j);
            for(int k=0;k<5;k++){
#if AINCRAD_VISIONOS
                if(j==9 && k==0){assert(ui.panel(166)&&!ui.panel(121));continue;}
#endif
                for(double q:{.0,.37,1.}){
                    auto prior=snapshot(ui.settings);
                    drag(121+k,q);
                    const auto& r=environmentRow(j,k);
                    assert(std::abs(ui.gmLevel(121+k)-q)<.00001+.51*r.range.quantum/(r.range.hi-r.range.lo));
                    prior[r.key]=ui.settings.*(r.range.member);assert(snapshot(ui.settings)==prior);
                }
                const auto untouched=snapshot(ui.settings);
                touch(106+2*k);touch(107+2*k);assert(snapshot(ui.settings)==untouched);
            }
            auto before=snapshot(ui.settings);touch(102);
            const SpatialSettings defaults{};
            for(int k=0;k<5;k++){const auto& r=environmentRow(j,k);before[r.key]=defaults.*(r.range.member);}
            assert(before==snapshot(ui.settings));touch(165);touch(164);assert(ui.environmentPage==j);
            touch(163);assert(ui.environmentPage==-1);
        }
        touch(161);touch(162);touch(167);touch(161);
        assert(ui.settings.blur==4.5 && !ui.settings.direct && ui.settings.reach==.42);
        assert(s.dominant==hand&&ui.residents.actors[actor].revision==pose);
        touch(156);
        drag(121,.65,true);
        const auto remembered=snapshot(ui.settings);
        s.mapOpen=true;s.mapLast=true;repaint();
        assert(ui.windows.map.open&&!ui.windows.gm.open&&!ui.enabledButton(132));
#if SAO_SPATIAL_UI
        assert(!ui.sliding && ui.activeTrack==-1);
#else
        assert(!ui.pointerOnRail);
#endif
        s.dominant=1-hand;s.mapLast=false;repaint();
        assert(ui.windows.stacked && ui.windows.gm.open && ui.environmentPage==7);
        assert(snapshot(ui.settings)==remembered);
        touch(132);assert(ui.residents.actors[actor].value[portrait::Length]==cut);
        touch(148);touch(156);drag(122,.44,true);
        s.gmOpen=false;s.mapOpen=false;repaint();
#if SAO_SPATIAL_UI
        assert(!ui.sliding&&ui.mover==-1);
#else
        assert(!ui.pointerOnRail);
#endif
        s.gmOpen=true;repaint();assert(ui.windows.gm.open);
        touch(132);touch(146);assert(ui.residents.actors[actor].revision==pose);
        ++edges;
    }
    std::printf("PASS GM spatial=%d events=%d slider positions=%d map/actor transitions=%d\n",SAO_SPATIAL_UI,phases,positions,edges);
}
