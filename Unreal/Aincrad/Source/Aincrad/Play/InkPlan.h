#pragma once
#include "Interface.h"

namespace ain::play {
// Pixel bounds within one atlas. A published patch replaces the entire
// previous patch for that cell, so a skipped presentation can't lose edits.
struct InkArea {
    int x=0,y=0,w=0,h=0,cell=-1,slot=-1;
    bool glyphOnly=false;
    bool whole()const{return cell<0;}
};
struct InkPlan {
    static constexpr int firstSlot=Interface::maxPanes,capacity=firstSlot+4;
    struct Hash {
        uint64_t v=1469598103934665603ull;
        void add(int64_t n){v=(v^uint64_t(n))*1099511628211ull;}
        void number(double x){add(std::llround(x*100000.));}
        void phase(double p){add(p<=0.?0:p>=1.?1026:1+int(p*1024.));}
    };
    uint64_t layout=0,parts[capacity]{};
    bool valid=false;
    int full=0,patches=0,maskUploads=0;
    uint64_t pixels=0,maskPixels=0;
    void invalidate(){valid=false;}
    template<class Paint>
    void update(const Interface& ui,const Session& s,int width,int height,bool native,Paint paint){
        if(!ui.count){invalidate();return;}
        Hash base;
        base.add(width);base.add(height);base.add(native);
        base.add(ui.windows.map.open);base.add(ui.windows.gm.open);base.add(ui.windows.stacked && ui.windows.any());
        base.add(int(ui.page));base.add(int(s.mode));base.add(ui.count);
        if(ui.page==Page::Spells || ui.page==Page::Arts){
            base.add(int(s.equipped));base.add(ui.page==Page::Spells?s.magic:s.technique);
        }
        const auto& glass=s.kept.glass;
        base.add(int(glass.mode));
        if(!native && glass.mode==GlassMode::Tint){base.number(glass.hue);base.number(glass.strength);}
        for(int k=0;k<ui.count;k++){
            const auto& b=ui.panels[k];base.add(b.id);
            // The resting UVs can move when the dominant hand changes
            // even though all button IDs remain identical.
            base.number(b.x);base.number(b.y);base.number(b.w);base.number(b.h);
            if(!native)base.phase(ui.display(b).opacity);
        }
        const bool redraw=!valid || layout!=base.v;
        layout=base.v;valid=true;
        auto send=[&](const InkArea& area){
            pixels+=uint64_t(area.w)*area.h;
            if(area.whole())++full;else ++patches;
            if(native && !area.glyphOnly){++maskUploads;maskPixels+=uint64_t(area.w)*area.h;}
            paint(area);
        };
        if(redraw)send({0,0,width,height});
        auto cell=[&](int k,Hash value,double x,double y,double w,double h,int slot=-1,bool glyphOnly=false){
            const bool changed=parts[k]!=value.v;
            parts[k]=value.v;
            if(redraw || !changed)return;
            x=ui.inkX(k>=firstSlot?7:ui.panels[k].id,x);
            w*=1600./ui.windows.width();
            int l=std::max(0,int(std::floor((x-w*.5)*width/1600.)));
            int t=std::max(0,int(std::floor((y-h*.5)*height/900.)));
            int r=std::min(width,int(std::ceil((x+w*.5)*width/1600.)));
            int b=std::min(height,int(std::ceil((y+h*.5)*height/900.)));
            if(r>l && b>t)send({l,t,r-l,b-t,k,slot,glyphOnly});
        };
        for(int k=0;k<ui.count;k++){
            const Pane& p=ui.panels[k];int id=p.id;
            Hash key;
            if(!native){key.phase(p.hot);key.number(p.press);}
            if(id>=10 && id<=12)key.phase(ui.tabPhase[id-10]);
            const bool skill=(id>=20 && id<30) || (id>=40 && id<49);
            if(skill)key.phase(ui.detail(p));
            if(id==32)key.add(ui.chart.revision);
            if(id==ArmWindows::gmBar){
                const auto& metric=ui.timing.shown;
                key.add(metric.fps);key.add(metric.cpu);key.add(metric.gpu);
            }
            if(id==waypoint::Alert)key.add(ui.trouble.reason);
            if(id==waypoint::Directory || id==waypoint::People)key.add(int(ui.chart.drawer));
            if(waypoint::marker(id)){
                const int index=LiveMap::Fruit+id-waypoint::Marker;
                const auto& m=ui.chart;
                const double metres=length(flat(m.points[index].world-m.player));
                key.add(m.selected==index);
                key.add(metres>=1000.?2:metres>=10.?1:0);
                key.add(std::llround(metres>=1000.?metres*.01:metres>=10.?metres:metres*10.));
            }
            if(id==36){
                key.add(int(ui.chart.drawer));key.add(ui.chart.denied);
                const auto& m=ui.chart;
                key.add(m.selected);key.add(m.level);key.add(m.following);
                if(m.selected>0){
                    const double metres=length(flat(m.points[m.selected].world-m.player));
                    key.add(metres>=1000.?2:metres>=10.?1:0);
                    key.add(std::llround(metres>=1000.?metres*.01:metres>=10.?metres:metres*10.));
                }
            }
            if(id==33 || id==34 || id==35){
                key.add(ui.chart.following);key.add(ui.chart.selected);key.add(ui.chart.span==LiveMap::farSpan);
            }
            if(id==39){key.number(ui.chart.zoom());key.add(p.rail.active);}
            if(id==168||id==169)key.add(ui.gmTab);
            if(ui.gmTab==Interface::lessonTab&&((id>=179&&id<=204)||id==121)){
                const auto& lesson=ui.lessonDesk;
                key.add(lesson.topic);key.add(lesson.directory);
                if(id==179||id==121||id==185){key.add(lesson.level);key.add(lesson.reference);}
                if(id==183||id==186)key.add(lesson.paused);
                if(id==179)key.add(lesson.frame);
            }
            if(ui.gmTab==Interface::sculptTab && (worldRail(id) || (id>=170&&id<=178))){
                key.add(ui.area);key.add(ui.formPage);key.add(ui.residents.target);
                key.add(ui.residents.current().revision);
            }
            if(id==132 || (id>=133 && id<=147) || (ui.gmTab==Interface::faceTab && worldRail(id))){
                key.add(ui.gmTab);key.add(ui.residents.target);key.add(ui.residents.group);
                key.add(ui.residents.current().revision);key.add(ui.residents.current().manual);
                if(id==135)key.add(ui.faceDistance);
            }
            if(id==148 || id==166 || id==159 || id==160 || id==163 ||
                (ui.gmTab==environmentTab && (worldRail(id) || id==126 || id==53))){
                key.add(ui.gmTab);key.add(ui.environmentPage);
                if(id==166 || id==126){key.add(ui.timing.shown.interval);key.add(ui.travelFailed);}
                if(id==159 || id==160){key.add(ui.atCreek);key.add(ui.onLowBank);}
            }
            if(id==49 || id==53 || (id>=79 && id<=81) || id==126)key.add(ui.gmTab);
            if(id==82 || id==126){
                key.add(ui.atCreek);key.add(ui.returnReady);key.add(ui.travelFailed);
                key.add(ui.loadedGiants);key.add(ui.crossingResult);key.add(ui.nearBell);
            }
#if !SAO_SPATIAL_UI
            if(worldRail(id)){key.add(ui.gmTab);key.number(ui.gmLevel(id));key.add(p.rail.active);}
#endif
            if(id==52){key.add(ui.fruitStored);key.add(ui.fruitHeld);}
            if(id==50 || id==51 || id==55){
                key.add(ui.inspectItems());
                if(id!=50){
                    key.add(int(s.contactReport.stage));key.add(s.contactReport.side);key.add(s.contactReport.touching);
                    key.add(s.contactReport.gripping);key.add(s.contactReport.obstructed);key.add(s.kept.fruit.stowed);
                    key.add(s.kept.fruit.hand);key.add(int(s.fruitSupport()));key.add(s.kept.fruit.settled);
                    if(id==51 && !s.kept.fruit.stowed)key.add(std::llround(length(flat(s.kept.fruit.pose.p-s.feet()))*10));
                }
            }
            if(id==4){key.number(s.sim.health);key.add(ui.atCreek);}
            if(id==5 || id==89 || skill){
                key.add(int(s.equipped));key.add(s.magic);key.add(s.technique);
            }
            if(id==8)key.add(s.kept.chest.opened<0);
            if(id==14)key.add(ui.revive);
            if(id>=65 && id<=72 && ui.swatch==id)key.phase(ui.swatchMark);
#if SAO_SPATIAL_UI
            if(id==7){
                for(int i=0;i<3;i++){
                    Hash face;
                    face.add(ui.pocketCounts[i]);face.add(ui.pocketObject==i);face.add(ui.pocketCarried==i);
                    if(ui.pocketHover==i)face.phase(ui.pocketFocus);
                    if(ui.pocketMark==i){face.phase(ui.pocketGrip);face.add(ui.canStow);}
                    if(!i){
                        auto& a=s.kept.fruit;face.add(a.bites);
                        for(int j=0;j<a.bites && j<int(a.cuts.size());j++){
                            face.number(a.cuts[j].x);face.number(a.cuts[j].y);face.number(a.cuts[j].z);
                        }
                    }
                    cell(firstSlot+i,face,752.+162.*i,444,158,166,i);
                }
                Hash hint;hint.add(ui.pocketPull>=0);hint.add(ui.pocketCarried>=0);hint.add(ui.canStow);
                cell(firstSlot+3,hint,914,553,354,48,3);
                continue;
            }
            if(id==88){key.add(ui.gripGuide.key());key.add(s.dominant);}
            if(id==89){key.add(s.characterLevel);key.add(ui.withShield);}
            if(id==94)key.add(ui.groundSword);
            if(id==97)key.add(ui.groundStaff);
            if(id==95)key.add(ui.lockedTarget);
            if(id==98)key.add(ui.inspection);
            if(id>=103 && id<=105)key.add(ui.gmTab);
            if(id==116)key.add(ui.settings.bones);
            if(id==117)key.add(ui.settings.diagnostics);
            if(id==118)key.add(ui.settings.guide);
            if(id==119)key.add(ui.settings.direct);
            if(id==85){key.add(ui.reduced());key.add(ui.systemReduce);}
            if(Interface::slider(id)){
                key.add(ui.gmTab);key.number(ui.level(id));
                if(!native){key.number(p.rail.flat);key.number(p.rail.radius);}
            }
#else
            if(id==7){key.add(s.kept.ore);key.add(s.kept.coins);key.add(s.kept.fruit.bites);}
            if(id==74){key.number(glass.amount());key.add(p.rail.active);}
            if(id==53)key.add(ui.recipeMessage);
#endif
            // A skill's selected border changes with equipment. Use the whole
            // capsule for the desktop and quick bar. A settled book reuses
            // the static border and text when only the glyph changes.
            if(native && skill && ui.page!=Page::Hidden)
                cell(k,key,p.x-86.,p.y,58.,56.,-1,true);
            else if(native && id>=10 && id<=12)
                cell(k,key,p.x,p.y,64.,64.,-1,true);
            else cell(k,key,p.x,p.y,p.w+6.,p.h+6.,-1,native && id>=65 && id<=72);
        }
    }
};
} // namespace ain::play
