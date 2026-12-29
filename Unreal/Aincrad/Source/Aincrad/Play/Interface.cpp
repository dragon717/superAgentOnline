#include "Interface.h"
#include "ResidentMarks.h"
#if SAO_SPATIAL_UI
#include "CurvedGlass.h"
#include "RailHit.h"
#endif
namespace ain::play {
bool Interface::projectRay(Layer layer,V start,V dir,V& hit)const{
    if(!initialized || (layer!=ArmWindows::Book && !windows.get(layer).open))return false;
    const auto& mount=frame(layer);
    V a=mount.local(start),d=mount.r.local(dir);
    const double radius=radiusFor(layer);
    if(d.y<.016)return false;
    if(!radius){
        const double t=-a.y/d.y;
        if(t<0. || t>3.67)return false;
        hit=a+d*t;
    }else if(!arc::intersect(a,d,radius,hit))return false;
    return true;
}
Interface::Layer Interface::touchLayer(V tip)const{
    for(auto layer:{ArmWindows::Map,ArmWindows::GM}){
        if(!windows.get(layer).open)continue;
        const auto q=unwrap(layer,tip);
        const double x=800.+q.x*ArmWindows::density,y=450.-q.z*ArmWindows::density;
        if(std::abs(q.y)>.18 || std::abs(x-ArmWindows::mid(layer))>ArmWindows::extent(layer,x>ArmWindows::mid(layer))+12.)continue;
        if(locate(layer,x,y)>=0)return layer;
    }
    return ArmWindows::Book;
}
bool Interface::mapPoint(V point,V& uv)const{
    if(!ready(32))return false;
    const auto q=unwrap(ArmWindows::Map,point);
    uv={800.+q.x*ArmWindows::density-LiveMap::cx,450.-q.z*ArmWindows::density-LiveMap::cy,0};
    return std::isfinite(dot(q,q)) && std::abs(q.y)<.12;
}
bool Interface::mapRay(V from,V ray,V& uv)const{
    V hit;
    return projectRay(ArmWindows::Map,from,ray,hit) && mapPoint(windows.map.pose.at(hit),uv);
}
bool Interface::mapGrab(int side,V uv,uint64_t touch){
    if(!ready(32) || !std::isfinite(dot(uv,uv)) || chart.panning || std::abs(uv.x)>LiveMap::halfW || std::abs(uv.y)>LiveMap::halfH)return false;
#if SAO_SPATIAL_UI
    if(mover>=0)return false;
    mover=side;movingTouch=touch;
#else
    (void)side;(void)touch;
#endif
    chart.begin(uv);return true;
}
void Interface::mapRelease(bool cancel){
    chart.end(cancel);
#if SAO_SPATIAL_UI
    endMove();
#endif
}
bool Interface::portraitButton(int id){
    if(id==132 || id==168){
        if(gmTab!=faceTab&&gmTab!=sculptTab)residents.choose(nearbyResident);
        gmTab=id==132?faceTab:sculptTab;return true;
    }
    if(gmTab!=faceTab&&gmTab!=sculptTab)return false;
    if(id==133||id==134)return residents.choose((residents.target+(id==133?7:1))%portrait::count);
    if(id==135)return residents.choose(nearbyResident);
    if(gmTab==sculptTab){
        auto& actor=residents.current();
#if !SAO_SPATIAL_UI
        if(id==205||id==206){recipeRequest=id-204;return true;}
#endif
        if(id>=170&&id<=174){area=id-170;formPage=0;}
        else if(id==175||id==176)formPage=(formPage+formPages()+(id==175?-1:1))%formPages();
        else if(id>=106&&id<=115)actor.adjustForm(residents.target,formIndex((id-106)/2),id%2?1:-1);
        else if(id==177||id==178)actor.resetForm(id==177?area:-1);
        else return false;
        return true;
    }
    if(id==146 || id==147){residents.group=id-140;return true;}
    if(id>=136&&id<=141){residents.group=id-136;return true;}
    auto& face=residents.current();
    if(id>=106&&id<=115)face.step(residents.index((id-106)/2),id%2?1:-1);
    else if(residents.group>=6 && id==142)face.hairstyle(face.style<1 || face.style+1>=portrait::Styles?1:face.style+1);
    else if(residents.group>=6 && id==143)face.set(portrait::Dynamics,100-face.value[portrait::Dynamics]);
    else if(residents.group>=6 && id==144)face.hairstyle(portrait::Original);
    else if(residents.group>=4 && id==142)face.finish(!face.value[portrait::Pigment]?portrait::Color:
        !face.value[portrait::StudioLight]?portrait::Portrait:portrait::Clay);
    else if(id==142)face.pose(face.mood<1 || face.mood+1>=portrait::Presets?1:face.mood+1);
    else if(id==143)face.pose(portrait::Neutral);
    else if(id==144)face.pose(-1);
    else if(id==145)face.restore();
    else return false;
    return true;
}
bool Interface::environmentButton(int id){
    if(id==148){gmTab=environmentTab;environmentPage=-1;return true;}
    if(gmTab!=environmentTab && gmTab!=giantTab)return false;
    if(id==159 || id==160){
        crossing=id==159?Crossing::LowBank:Crossing::HighBank;
        return true;
    }
    if(gmTab!=environmentTab)return false;
    if(id>=149 && id<=158){environmentPage=id-149;return true;}
    if(id==163){environmentPage=-1;return true;}
    if(id==164 || id==165){
        environmentPage=(environmentPage+environmentPages+(id==164?-1:1))%environmentPages;
        return true;
    }
    if(id==167){
        lighterEnvironment(settings);
        ++settingsRevision;return true;
    }
    if(id==161 || id==162){
        resetClimate(settings,id==162);++settingsRevision;
        return true;
    }
    return false;
}
bool Interface::adjustWorld(int id){
    if(!windows.gm.open || !enabledButton(id))return false;
#if SAO_SPATIAL_UI
    if(sliding)return false;
#else
    if(pointerOnRail)return false;
#endif
    if(id==169){
        if(gmTab==lessonTab)lessonDesk.press(182);
        if(reduced())lessonDesk.paused=true;
        gmTab=lessonTab;return true;
    }
    if(gmTab==lessonTab&&lessonDesk.press(id)){
        if(reduced()&&id!=183)lessonDesk.paused=true;
        return true;
    }
    if(environmentButton(id) || portraitButton(id))return true;
    if(id>=79 && id<=81){gmTab=surfaceTab+id-79;return true;}
    if(gmTab==giantTab){
        if(id==82)crossing=Crossing::Travel;
        else if(id==83)crossing=Crossing::Restart;
        else if(id==84)crossing=Crossing::Ring;
        else if(id==99)crossing=Crossing::Throw;
        else return false;
        return true;
    }
    if(!worldTab(gmTab) && !environmentOpen())return false;
    if(id==102){
        const SpatialSettings defaults;
        for(int row=0;row<worldRowCount(gmTab);++row){
            auto m=range(121+row).member;
            settings.*m=defaults.*m;
        }
    }else if(id>=106 && id<=115){
        auto r=range(121+(id-106)/2);
        settings.*r.member=r.value(settings.*r.member+(id%2?r.nudge:-r.nudge));
    }else return false;
    ++settingsRevision;return true;
}
#if SAO_SPATIAL_UI
bool Interface::adjust(int id){
    if(adjustWorld(id))return true;
    if(!enabledButton(id) || sliding)return false;
    if(page==Page::Appearance && (id==77 || id==78)){
        auto r=range(76);
        settings.sensitivity=r.value(settings.sensitivity+(id==77?-r.nudge:r.nudge));
        settings.clamp();++settingsRevision;return true;
    }
    if(!windows.gm.open || !ready(id))return false;
    auto& p=settings;
    if(id==85 && systemReduce)return false;
    if(id==49)gmTab=3;
    else if(id==50)p.contacts=!p.contacts;
    else if(id==85)p.reduceMotion=!p.reduceMotion;
    else if(id>=103 && id<=105)gmTab=id-103;
    else if(id==102){
        const SpatialSettings defaults;
        if(gmTab==0){
            p.blur=defaults.blur;p.blurMix=defaults.blurMix;p.refraction=defaults.refraction;
            p.thickness=defaults.thickness;p.response=defaults.response;p.reduceMotion=false;
        }else if(gmTab==1){
            p.sensitivity=defaults.sensitivity;p.reach=defaults.reach;p.bones=debugDefault;p.diagnostics=false;p.guide=p.direct=true;
        }else if(gmTab==2)p.duration=defaults.duration;
        else p.contacts=false;
    }else if(id>=106 && id<=115){
        const int row=(id-106)/2;
        const double sign=(id%2)?1.:-1.;
        const auto r=rangeFor(gmTab,row);
        p.*r.member=r.value(p.*r.member+sign*r.nudge);
    }else if(id==116)p.bones=!p.bones;
    else if(id==117)p.diagnostics=!p.diagnostics;
    else if(id==118)p.guide=!p.guide;
    else if(id==119)p.direct=!p.direct;
    else return false;
    p.clamp();
    dragDepth=std::max(.30-reach(),dragDepth);
    ++settingsRevision;
    return true;
}
bool Interface::blocksRay(V from,V direction)const{
    for(auto layer:{ArmWindows::Book,ArmWindows::Map,ArmWindows::GM}){
        V q;
        if(!projectRay(layer,from,direction,q))continue;
        const V hit=arc::unwrap(q,radiusFor(layer));
        for(int k=0;k<count;k++){
            if(ArmWindows::layer(panels[k].id)!=layer)continue;
            auto tile=display(panels[k]);
            if(tile.opacity<.115 || tile.id==88 || tile.id==55)continue;
            tile.opacity=1.;
            if(tile.hit(800.+hit.x*tile.density(),450.-hit.z*tile.density()))return true;
        }
    }
    return false;
}
bool Interface::beginSlider(int hand,uint64_t touch,int track){
    if(mover>=0 || !slider(track) || !enabledControl(track))return false;
    const Pane* rail=panel(track);
    if(!rail)return false;
    capturedReach=settings.reach;
    startX=rail->x+(level(track)-.5)*2.*lengthToEnd(*rail);
    sliding=true;activeTrack=track;mover=hand;movingTouch=touch;haveSliderHand=false;
    return true;
}
bool Interface::slide(Command& c,V point){
    if(!sliding || (c.order!=Order::None && c.order!=Order::TintValue))return false;
    const auto* rail=panel(activeTrack);
    if(!rail)return false;
    const V local=unwrap(ArmWindows::layer(activeTrack),point);
    if(!std::isfinite(dot(local,local)) || std::abs(local.y)>.107)return false;
    return slideX(c,800.+local.x*rail->density());
}
bool Interface::slideX(Command& c,double x){
    const auto* rail=panel(activeTrack);
    if(!sliding || !rail || !std::isfinite(x) ||
       (c.order!=Order::None && c.order!=Order::TintValue))return false;
    const double t=sat(.5+(x-rail->x)/(2.*lengthToEnd(*rail)));
    startX=x;
    if(activeTrack==39)chart.setZoom(t);
    else if(activeTrack==74){c.parameter=t;c.order=Order::TintValue;}
    else if(gmTab==lessonTab&&activeTrack==121)lessonDesk.rail(t);
    else if(gmTab==sculptTab&&worldRail(activeTrack))residents.current().sculpt(residents.target,formIndex(activeTrack-121),t);
    else if(gmTab==faceTab && worldRail(activeTrack))residents.current().rail(residents.index(activeTrack-121),t);
    else if(range(activeTrack).set(settings,t)){
        dragDepth=std::max(.30-settings.reach,dragDepth);
        ++settingsRevision;
    }
    return true;
}
bool Interface::slideDevice(Command& c,V point){
    if(!sliding || !std::isfinite(dot(point,point)))return false;
    if(!haveSliderHand){sliderHand=point;haveSliderHand=true;return true;}
    const double dx=dot(point-sliderHand,frameFor(activeTrack).r.x);
    sliderHand=point;
    const Pane* rail=panel(activeTrack);
    if(!rail || std::abs(dx)>.25)return false;
    startX=std::clamp(startX+dx*rail->density(),rail->x-lengthToEnd(*rail),rail->x+lengthToEnd(*rail));
    return slideX(c,startX);
}
bool Interface::slideRay(Command& c,V from,V direction){
    const auto* rail=panel(activeTrack);
    if(!sliding || !rail)return false;
    const auto& host=frameFor(activeTrack);
    const V rayStart=host.local(from),dir=host.r.local(direction);
    V pixel;
    if(glass::railHit(*rail,display(*rail),settings,rayStart,dir,pixel))return slideX(c,pixel.x);
    // Keep capture beyond either end, including a fast drag off the glass.
    V q;
    if(!arc::intersect(rayStart,dir,rail->cylinder,q))return false;
    return slide(c,host.at(q));
}
bool Interface::beginMove(int hand,V point,uint64_t touch,int handle){
    if(!enabledControl(handle) || !std::isfinite(dot(point,point)))return false;
    if(mover>=0){
        // A direct finger can touch the handle just before the system
        // recognises a pinch. Transfer this same grab without a second press.
        if(!touch || movingTouch || mover!=hand || !ArmWindows::handle(handle) ||
            windows.moving!=ArmWindows::layer(handle))return false;
        windows.last=point;
    }else if(handle!=90 && !windows.begin(handle,point))return false;
    mover=hand;previousHand=point;movingTouch=touch;return true;
}
void Interface::moveTo(V point){
    if(windows.moving!=ArmWindows::Book){
        if(!windows.drag(point))endMove();
        return;
    }
    V step=plane.r.local(point-previousHand);
    if(sliding || mover<0 || !(length(step)<.24)){endMove();return;}
    previousHand=point;
    dragYaw=std::clamp(dragYaw+step.x/(reach()+dragDepth),-1.16,1.16);
    dragHeight=std::clamp(dragHeight+step.z,-.29,.14);
    dragDepth=arc::distance(reach()+dragDepth+step.y)-reach();
}
void Interface::anchor(const Session& s,bool opening){
    atTime=s.elapsed;
    if(opening){
        openingLean=s.headOffset;anchorYaw=s.player.yaw;
        dragYaw=dragHeight=dragDepth=0;
    }
    const double yaw=anchorYaw+dragYaw;
    plane={s.head()-s.headOffset+openingLean+heading(yaw)*(reach()+dragDepth)+Z*(dragHeight-.062),axes(yaw)};
}
void Interface::placeSeed(const Session& s){
    double yaw=(windows.any()?windows.baseYaw:haveBearing?bodyBearing:s.player.yaw)+(s.dominant==right?-1.:1.)*.30;
    const Pose pocket{s.head()-s.headOffset+heading(yaw)*reach()-Z*.061,axes(yaw)};
    if(page==Page::Hidden && !closing){plane=pocket;return;}
    V closed=pocket.at(arc::point(0.,(450.-814.)/ppm,arc::menuRadius));
    V offset=arc::unwrap(plane.local(closed),arc::menuRadius);
    seedPixel={800.+offset.x*ppm,450.-offset.z*ppm,offset.y};
}
Pane Interface::display(const Pane& tile)const{
    Pane p=tile;
    if(!isBook() || ArmWindows::layer(p.id)!=ArmWindows::Book)return p;
    const bool tab=p.id==5 || (p.id>=10 && p.id<=13);
    const double row=sat((p.y-199.)/510.);
    const double offset=tab?.075:.36+.24*row+.08*sat((p.x-637.)/440.);
    double t=tabbing?(tab?1.:sat((openPhase-.25*row)/.75)):sat((openPhase-offset)/(tab?.54:.32));
    if(!tab)t=std::min(t,sat((tabLimit-.25*row)/.75));
    double amount=smooth(t);
    const double ascent=tabbing?1.:smooth(openPhase/.34);
    V seed=seedPixel+(V{572.,211.,0.}-seedPixel)*ascent;
    if(p.id==5){
        p.x=seed.x;p.y=seed.y;p.lift=-seed.z;
        p.opacity=ascent;
        return p;
    }
    // Keep the upper face of the glass a few millimetres above the rim.
    if(p.id==90){
        p.opacity*=tabbing?1.:smooth((openPhase-.66)/.34);
        p.w*=.23+.77*p.opacity;
        return p;
    }
    const V source=tab?seed:V{572.,page==Page::Spells?313.5:page==Page::Arts?404.5:
                                  page==Page::Satchel?495.5:211.,0.};
    const double settle=1.+.034*std::sin(2.*pi*(t-.53))*smooth((t-.48)/.22)*(1.-smooth((t-.78)/.22));
    p.x=source.x+(p.x-source.x)*amount;
    p.y=source.y+(p.y-source.y)*amount;
    // Move the rail as one column. Stagger only its opacity so the
    // swords and flap cannot pass through one another on reversal.
    p.w*=settle*(tab?amount:.13+.87*amount);
    p.h*=settle*(tab?amount:.32+.68*amount);
    p.radius=std::min({p.radius,p.w*.5,p.h*.5});
    const double reveal=.47+.14*row;
    p.opacity*=tab?smooth((amount-reveal)/(1.-reveal)):amount;
    return p;
}
#endif
void Interface::draw(const Session& s){
    const bool quiet=reduced();
    const bool changed=!initialized || page!=s.page;
    const bool danger=s.sim.boar.phase==Phase::Tell || s.sim.boar.phase==Phase::Rush;
    const double tabDelta=std::max(0.,s.elapsed-tabTime);
    tabTime=s.elapsed;
    warning=danger;fruitStored=s.kept.fruit.stowed;fruitHeld=s.kept.fruit.hand>=0;
    ornament=quiet?0.:sat(ornament+(danger?-tabDelta/.08:tabDelta/.145));
#if !SAO_SPATIAL_UI
    // Map and GM share the hidden book page and can exchange foreground
    // without a page transition. Never carry the old rail into that layer.
    if(changed || s.mode!=Entry::Field || !s.hasTracking || windows.front!=ArmWindows::requested(s)){
        pointerOnRail=false;pointerTrack=-1;
    }
#endif
#if SAO_SPATIAL_UI
    combat=s.canPlay() && s.sim.boar.active();
    const bool field=s.mode==Entry::Field;
    if(s.page==Page::Appearance){
        const double target=s.kept.glass.amount();
        if(page!=s.page){thumb=target;stretch=spring=0.;}
        const double delta=std::clamp(s.elapsed-atTime,0.,.09);
        if(delta>.00001){
            const double pull=std::clamp((target-thumb)*.25/delta,-1.,1.);
            const int n=std::max(1,int(std::ceil(delta*120.)));
            for(int j=0;j<n;j++){
                spring+=((pull-stretch)*690.-spring*32.)*(delta/n);
                stretch=std::clamp(stretch+spring*(delta/n),-1.,1.);
            }
            if(std::abs(stretch)<.001 && std::abs(spring)<.023)stretch=spring=0.;
        }
        if(quiet)stretch=spring=0.;
        thumb=target;
    }else if(!closing){stretch=spring=0.;}
    const bool reopening=closing && s.page!=Page::Hidden;
    // A foreground book may temporarily occlude a tool, without changing
    // the selected tool. Only a real ownership change cancels a capture.
    if(page!=s.page || !s.canPlay() || windows.front!=ArmWindows::requested(s))endMove();
    if(!quiet && initialized && isBook() && field && s.page==Page::Hidden){
        if(!closing){
            if(tabbing)tabLimit=openPhase;
            closing=true;closeFrom=tabbing?1.:openPhase;closeTime=s.elapsed;tabbing=false;
            highlight=down=-1;
        }
        openPhase=std::max(0.,closeFrom-(s.elapsed-closeTime)/.26);
        if(openPhase>0){
            anchor(s,false);placeSeed(s);return;
        }
    }
    closing=false;
    const bool opening=!initialized || page==Page::Hidden || page==Page::Start || page==Page::Hold ||
                       (s.defeated()&&!revive) || reopening;
    if(field && s.page!=Page::Hidden){
        anchor(s,opening && !reopening);
        if(page!=s.page || opening){
            tabbing=!opening && !s.defeated();
            phaseTime=s.elapsed-(reopening?openPhase*.32:0.);
            if(!reopening)tabLimit=1.;
        }
        if(!reopening)tabLimit=quiet?1.:sat(tabLimit+tabDelta/.235);
        openPhase=(s.defeated() || quiet)?1.:sat((s.elapsed-phaseTime)/(tabbing?.235:.32));
    }else openPhase=0.;
#endif
    if(!initialized||page!=s.page){
#if SAO_SPATIAL_UI
        // Capture once per opening. Switching tabs while leaning keeps the same glass.
        if(s.mode!=Entry::Field || s.page==Page::Hidden)
            plane={s.head()+heading(s.player.yaw)*reach()-Z*.062,axes(s.player.yaw)};
#else
        plane={s.head()+heading(s.player.yaw)*.70-Z*.062,axes(s.player.yaw)};
#endif
#if SAO_SPATIAL_UI
        if(page==Page::Hidden || s.page==Page::Hidden || s.page==Page::Hold || s.page==Page::Start)
            cancelFeedback();
#endif
        initialized=true;page=s.page;opened=s.elapsed;
        highlight=down=-1;contact=false;
    }
    const bool wasMap=windows.map.open;
#if SAO_SPATIAL_UI
    windows.sync(s,reach());
#else
    // A desktop player may open the GM while looking up from the creek.
    // Seat the curved sheet once, then preserve any manual placement.
    const bool placeGM=!windows.gm.placed;
    windows.sync(s,.58);
    if(windows.gm.open){
        const double framing=std::clamp((82.-settings.desktopFov)/22.,0.,1.);
        windows.setDefault(ArmWindows::GM,.58+.20*framing);
        // Move the controls off the selected face on the first transition.
        // A hand-placed sheet or a window stacked with the map keeps its pose.
        const bool portraitView=gmTab==faceTab||gmTab==sculptTab;
        if((placeGM || faceDocked!=portraitView) && !windows.stacked && !windows.gm.handPlaced){
            const double pitch=std::clamp(s.player.pitch,-.72,.72);
            double offset=0.;
            if(portraitView){
                double side=-1.;
                for(int k=0;k<portrait::count;++k)if(portrait::roster[k]==residents.target){
                    auto subject=people::town::mark(s,k)-s.feet();
                    if(dot(subject,heading(s.player.yaw+pi*.5))<-.02)side=1.;
                }
                const double margin=settings.desktopFov*pi/360.-.182/windows.radius-.038;
                offset=side*std::clamp(margin,0.,.414);
            }
            windows.place(ArmWindows::GM,s.player.yaw+offset);
            windows.gm.height=windows.radius*std::tan(pitch)*std::cos(offset)+.014;
            faceDocked=portraitView;
        }
        windows.position(ArmWindows::GM);
    }
#endif
    if(page!=Page::Hidden)windows.reserveBook(plane);
    if(changed || !windows.map.open || !s.hasTracking)chart.end(true);
    if(windows.map.open){
        if(!wasMap || locateApple)chart.fold();
        chart.sample(s,!wasMap || locateApple);
        if(locateApple){chart.focus(LiveMap::Fruit);locateApple=false;}
    }
    if(changed)lastFocus=-1;
    int focus=highlight;
#if SAO_SPATIAL_UI
    if(heldControl>=0)focus=heldControl;
    feedbackMoving=false;
#endif
    if(focus>=0){lastFocus=focus;focusAt=s.elapsed;}
    else if(s.elapsed-focusAt<.038)focus=lastFocus;
    else lastFocus=-1;
    for(int j=0;j<int(warmth.size());j++){
        auto& v=warmth[j];
        if(!v && focus!=j)continue;
        v=quiet?double(focus==j):sat(v+(focus==j?tabDelta/.145:-tabDelta/.115));
#if SAO_SPATIAL_UI
        feedbackMoving|=v>0. && v<1.;
#endif
    }
    const auto& glass=s.kept.glass;
    const int key=int(std::round(glass.hue*8.));
    const int selected=page==Page::Appearance && glass.mode==GlassMode::Tint && key>=0 && key<8 &&
        std::abs(glass.hue-key/8.)<.01?65+key:-1;
    if(changed || quiet || danger || selected<0)swatchMark=1.;
    else if(swatch!=selected)swatchMark=0.;
    else swatchMark=sat(swatchMark+tabDelta/.19);
    swatch=selected;
#if SAO_SPATIAL_UI
    if(previousHold!=heldControl){
        if(previousHold>=0){
            releasedControl=previousHold;releasedAt=s.elapsed;
            releaseDepth=holdFrom+(1.-holdFrom)*smooth((s.elapsed-heldAt)/.072);
        }
        if(heldControl>=0){
            const Pane* old=panel(heldControl);
            holdFrom=old?old->press:0.;heldAt=s.elapsed;
        }
        previousHold=heldControl;
    }
    if(s.elapsed-releasedAt>.155)releasedControl=-1;
    feedbackMoving|=releasedControl>=0 || (heldControl>=0 && s.elapsed-heldAt<=.072);
#endif
    for(int j=0;j<3;j++){
        auto& t=tabPhase[j];
        if(quiet || s.mode!=Entry::Field || page==Page::Hidden || page==Page::Hold || page==Page::Start)t=0;
        else if(danger)t=sat(t-tabDelta/.08);
        else{
            const double enter=j==0?.248:.165,leave=j==0?.175:.125;
            t=sat(t+(focus==10+j?tabDelta/enter:-tabDelta/leave));
        }
    }
    revive=s.defeated();
    const double dt=s.elapsed-opened;
    count=0;
    auto add=[&](int id,double x,double y,double w,double h,double radius,double opacity=1.){
        const double active=id!=32 && control(id)?smooth(warmth[id]):0.;
        double press=down==id?smooth(1-std::abs(s.elapsed-pressed-.087)/.17):0.;
#if SAO_SPATIAL_UI
        // Atlas UVs and the hit shape never grow into the adjacent button.
        // Motion is normal to the glass, including the small return overshoot.
        const double age=s.elapsed-pressed;
        press=down==id?(age<.06?smooth(age/.06):1.-smooth((age-.06)/.10)-
            .21*std::sin(pi*sat((age-.16)/.08))):0.;
        if(id==heldControl)press=holdFrom+(1.-holdFrom)*smooth((s.elapsed-heldAt)/.072);
        else if(id==releasedControl && releaseDepth>0.){
            const double up=s.elapsed-releasedAt;
            press=releaseDepth*(1.-smooth(up/.09)-.16*std::sin(pi*sat((up-.09)/.065)));
        }
        if(s.mode==Entry::Field && ArmWindows::layer(id)==ArmWindows::Book)radius=id==7?36.:.5*std::min(w,h);
#endif
        Pane& pane=panels[count++];
        pane={x,y,w,h,radius,id,opacity,active,quiet?0.:press};
        if(ArmWindows::layer(id)!=ArmWindows::Book){
            pane.cylinder=windows.radius;
            pane.radius=radius;
            if(ArmWindows::toolbar(id))pane.lift=.009;
        }
#if SAO_SPATIAL_UI
        if(slider(id)){
            auto& rail=pane.rail;
            rail.half=lengthToEnd(pane);
            rail.x=(level(id)*2.-1.)*rail.half;
            rail.y=railOffset(id);
            rail.active=sliding && activeTrack==id;
            const double stretchAmount=id==74?std::abs(stretch):0.;
            rail.radius=(id==74?12.:10.5)*(rail.active?1.10:1.)/(1.+.12*stretchAmount);
            rail.flat=(rail.active?7.5:6.)+5.*stretchAmount;
        }
#else
        if(id==74 || id==39 || worldRail(id)){
            auto& rail=pane.rail;
            rail.half=w*.5-32.;rail.y=12.;
            rail.x=((worldRail(id)?gmLevel(id):id==39?chart.zoom():s.kept.glass.amount())*2.-1.)*rail.half;
            rail.active=pointerOnRail && pointerTrack==id;
            rail.flat=pointerOnRail?7.5:5.5;rail.radius=pointerOnRail?11.:10.;
        }
#endif
    };
    if(page==Page::Start || page==Page::Hold || (s.mode==Entry::Starting&&s.elapsed-s.entered<.38)){
#if SAO_SPATIAL_UI
        if(s.arrival.enabled){
            // The same three glass controls stay anchored in the real room.
            const bool leaving=s.mode==Entry::Starting;
            const double alpha=leaving?1.-smooth((s.elapsed-s.entered)/.27):smooth(dt/.30);
            if(alpha>.015){
                add(2,800,502,555,94,47,alpha);
                add(3,800,609,299,82,41,alpha);
                if(!leaving)add(19,800,696,263,58,29,alpha);
            }
            return;
        }
#endif
        double f=page==Page::Start?smooth(dt/.51):page==Page::Hold?1.:1.-smooth((s.elapsed-s.entered)/.38);
        double y=402.+(1.-f)*6;
        add(1,800,y-111*f,99,99,49.5,f);
        add(2,800,y+7,178+428*f,115,57.5,f);
        add(3,800,y+8+117*f,104+205*f,84,42,f);
#if SAO_SPATIAL_UI
        if(page==Page::Start)add(19,800,y+9+205*f,248,47,23.5,f);
#endif
        return;
    }
#if SAO_SPATIAL_UI
    if(s.arrival.enabled && s.mode==Entry::Starting && !s.arrival.ready){
        add(87,800,579,396,62,31);
        return;
    }
#endif
    if(s.mode!=Entry::Field || flying)return;
    if(trouble.reason && s.page==Page::Hidden && !windows.any()){
        add(waypoint::Alert,755,212,340,68,34);
        add(waypoint::Dismiss,974,212,63,63,31);
    }
#if !SAO_SPATIAL_UI
    add(4,228,76,354,72,36);
    if(!windows.gm.open)add(5,800,820,258,70,35);
#else
    placeSeed(s);
    if(page==Page::Hidden){
        add(5,800,814,78,70,20);
        if(combat){
            const double inward=s.dominant==right?1.:-1.;
            add(40+s.technique,800+inward*148.,814,178,70,12);
            add(20+s.magic,800+inward*339.,814,178,70,12);
        }
        if(settings.guide && !windows.any() && !controllerMove && gripGuide.step() && s.kept.fruit.handoffWindow<=0 &&
            !(s.chestReady() && !s.kept.chest.claimed && length(s.chestHandle()-s.head())<=2.03))
            add(88,800+(s.dominant==right?1.:-1.)*reach()*.28*ppm,613,582,94,47);
    }else{
        add(90,852,145,204,42,20);
        add(5,572,211,74,68,18);
    }
#endif
    // One curved sheet, one row of edge controls. The two independent
    // windows retain their own position while only the front one is drawn.
    if(windows.any()){
        const bool map=windows.map.open;
        const double x=map?LiveMap::cx:898.;
        add(map?ArmWindows::mapGrip:ArmWindows::gmGrip,x,126,204,42,21);
        add(map?57:58,x,432,590,562,40);
        const double titleWidth=windows.stacked && !map?318.:482.;
        add(map?36:53,x-274.+titleWidth*.5,195,titleWidth,66,18);
        if(windows.stacked && !map)add(93,x+125,195,150,60,25);
        add(map?54:56,x+245,195,62,62,31);
        if(map){
            // The right-hand menu shares the window transform. It never
            // replaces the chart, its zoom rail or either navigation button.
            add(32,LiveMap::cx,LiveMap::cy,2.*LiveMap::halfW,2.*LiveMap::halfH,24);
            add(37,x-239,660,62,62,31);add(39,x,660,394,70,20);add(38,x+239,660,62,62,31);
            add(59,x,767,312,76,38);
            add(33,x-74,767,142,62,29);add(34,x+74,767,142,62,29);
            const double leftEdge=x+312.;
            const bool open=chart.drawer!=LiveMap::Drawer::Closed;
            const bool fly=!open && chart.destination()>=0;
            const double width=open?306.:150.,height=open?562.:fly?231.:164.;
            const double centre=leftEdge+width*.5;
            add(waypoint::Sidebar,centre,151.+height*.5,width,height,open?38.:75.);
            add(waypoint::People,centre-(open?74.:0.),open?193.:198.,136,62,30);
            add(waypoint::Directory,centre+(open?74.:0.),open?193:268,136,62,30);
            if(fly)add(waypoint::Fly,centre,338,136,62,30);
            if(chart.drawer==LiveMap::Drawer::Shrines){
                for(int i=0;i<waypoint::Count;i++)
                    add(waypoint::First+i,centre+(i%2?73.:-73.),266.+65.*(i/2),138,58,22);
            }else if(chart.drawer==LiveMap::Drawer::People){
                int row=0;
                auto entry=[&](int marker){
                    if(!chart.points[marker].present)return;
                    add(waypoint::Marker+marker-LiveMap::Fruit,centre+(row%2?73.:-73.),266.+65.*(row/2),138,58,22);
                    ++row;
                };
                for(int i=LiveMap::Scout;i<=LiveMap::Courier;i++)entry(i);
                for(int i:{LiveMap::Beast,LiveMap::Fruit,LiveMap::Cache})entry(i);
                add(35,centre,658,278,58,28);
            }
        }else{
#if SAO_SPATIAL_UI
            if(gmTab<surfaceTab)add(101,x-131,664,228,60,18);
#else
            if(gmTab<3)gmTab=3;
#endif
            // Cast slots follow the market layout. Controls follow the
            // stable A01…K04 identity and never the current distance order.
            const auto& roleAtSlot=portrait::roster;
            double best=1.e9;
            for(int k=0;k<portrait::count;++k){
                const double metres=length(flat(people::town::mark(s,k)-s.feet()));
                if(metres<best){best=metres;nearbyResident=roleAtSlot[k];}
                if(residents.target==roleAtSlot[k])faceDistance=int(metres*10.+.5);
            }
            if(gmTab==lessonTab){
                if(windows.front==ArmWindows::GM)lessonDesk.advance(tabDelta);
                if(lessonDesk.directory>=0){
                    add(182,x,257,522,46,17);
                    for(int j=0;j<5;++j)add(187+j,x+(j-2)*105.,312,101,50,16);
                    for(int j=0;j<10;++j)add(192+j,x+(j%2?133:-133),369.+55*(j/2),255,50,15);
                    add(202,x-132,663,252,54,17);add(203,x+132,663,252,54,17);
                }else{
                    add(180,x-228,255,64,46,20);add(182,x,255,372,46,16);add(181,x+228,255,64,46,20);
                    add(179,x,403,476,238,13);add(204,x,546,540,42,10);
                    add(121,x-75,600,374,59,15);
                    add(106,x+151,600,58,54,25);add(107,x+222,600,58,54,25);
                    if(lesson::animated(lessonDesk.topic)){
                        for(int i=0;i<4;++i)add(183+i,x+(i-1.5)*133.,666,126,54,16);
                    }else{
                        add(184,x-132,666,254,53,17);add(185,x+132,666,254,53,17);
                    }
                }
            }
            if(gmTab==faceTab||gmTab==sculptTab){
                add(133,x-227,261,62,52,21);add(134,x+227,261,62,52,21);
                add(135,x,261,372,52,17);
                if(gmTab==sculptTab){
                    for(int j=0;j<5;++j)add(170+j,x+(j-2)*105.,316,101,49,16);
                }else for(int j=0;j<portrait::groups;j++)add(j<6?136+j:140+j,x+(j-3.5)*65.,316,62,49,16);
                for(int j=0;j<portrait::pageRows;j++){
                    if(gmTab==sculptTab&&formIndex(j)<0)break;
                    const double y=372.+57.*j;
                    add(121+j,x-75,y,374,54,15);
                    add(106+j*2,x+151,y,58,54,25);add(107+j*2,x+222,y,58,54,25);
                }
                if(gmTab==sculptTab){
#if SAO_SPATIAL_UI
                    add(175,x-220,666,83,56,17);add(176,x-129,666,92,56,17);
                    add(177,x+3,666,150,56,17);add(178,x+174,666,165,56,17);
#else
                    add(175,x-238,666,49,56,17);add(176,x-172,666,77,56,17);
                    add(177,x-76,666,106,56,17);add(178,x+36,666,106,56,17);
                    add(205,x+136,666,80,56,17);add(206,x+221,666,80,56,17);
#endif
                }else{
                    add(142,x-173,666,180,56,17);add(143,x-23,666,105,56,17);
                    add(144,x+91,666,114,56,17);add(145,x+207,666,105,56,17);
                }
            }
            if(gmTab==environmentTab){
                if(!environmentOpen()){
                    for(int i=0;i<environmentPages;i++)add(149+i,x+(i%2?133:-133),258.+56.*(i/2),253,51,15);
                    add(159,x-133,544,253,54,16);add(160,x+133,544,253,54,16);
                    add(161,x-133,607,253,54,16);add(162,x+133,607,253,54,16);
                    if(travelFailed)add(166,x,665,533,51,14);
                    else {add(167,x-133,665,253,51,14);add(166,x+133,665,253,51,14);}
                }else{
                    add(164,x-228,259,64,52,20);
                    add(163,x,259,372,52,16);
                    add(165,x+228,259,64,52,20);
                    for(int i=0;i<worldRows;i++){
                        const double y=322.+i*64.;
#if AINCRAD_VISIONOS
                        // The headset owns its projection. No slider can override it.
                        if(environmentPage==9 && !i){add(166,x,y,520,59,16);continue;}
#endif
                        add(121+i,x-75,y,374,59,16);
                        add(106+2*i,x+151,y,60,59,29);add(107+2*i,x+222,y,60,59,29);
                    }
                    add(126,x-132,664,242,60,18);add(102,x+133,664,247,60,18);
                }
            }
            if(gmTab<faceTab && gmTab!=giantTab && gmTab!=environmentTab && (SAO_SPATIAL_UI || worldTab(gmTab)))
                add(102,x+117,664,244,60,18);
            if(worldTab(gmTab))add(126,x-133,664,232,60,18);
            const int rows=worldTab(gmTab)?worldRowCount(gmTab):gmTab==0?5:gmTab==1?2:gmTab==2?1:0;
            for(int i=0;i<rows;i++){
                const double y=266.+i*66.;
                add(121+i,x-75,y,374,60,16);
                add(106+2*i,x+151,y,60,60,30);add(107+2*i,x+222,y,60,60,30);
            }
#if SAO_SPATIAL_UI
            if(gmTab==0)add(85,x,596,522,60,18);
            else if(gmTab==1){
                for(int i=0;i<4;i++)add(116+i,x,398+66*i,522,60,18);
            }else if(gmTab==2){
                add(126,x,410,530,76,18);add(120,x,527,390,64,20);
            }
#endif
            if(gmTab==giantTab){
                add(126,x,286,532,96,20);
                add(82,x,369,520,62,18);
                add(159,x-133,438,253,59,18);add(160,x+133,438,253,59,18);
                if(atCreek && loadedGiants){
                    add(83,x,509,520,60,18);
                    if(nearBell)add(84,x,576,520,60,18);
                    if(!crossingResult)add(99,x,643,520,60,18);
                }
            }
            if(gmTab==3){
                add(50,x,282,532,76,20);
                add(51,x,436,535,218,24);
                add(52,x,589,488,66,22);
            }
            constexpr int tabs[]={103,104,105,49,79,80,148,81,132,168,169};
            constexpr int first=SAO_SPATIAL_UI?0:3,tabCount=sizeof(tabs)/sizeof(*tabs);
            constexpr double spacing=540./(tabCount-first);
            add(91,x,767,556,76,38);
            for(int i=first;i<tabCount;i++)add(tabs[i],x+(i-(tabCount-1+first)*.5)*spacing,767,spacing-3.,62,21);
        }
    }
    if(page==Page::Hidden){
        if(inspectItems() && !windows.any()){
            double x=800.;
#if SAO_SPATIAL_UI
            x+=(s.dominant==right?1.:-1.)*reach()*.225*ppm;
#endif
            add(55,x,303,458,82,41);
        }
        if(s.chestReady() && !s.kept.chest.claimed && s.kept.chest.closing<0 && length(s.chestHandle()-s.head())<=2.03)add(8,800,715,232,59,29.5);
        if(s.kept.fruit.handoffWindow>0)add(9,800,688,345,54,27);
        return;
    }
#if SAO_SPATIAL_UI
    const double f=1.;
    auto reveal=[](double){return 1.;};
#else
    const double f=quiet?1.:smooth(dt/.29);
    auto reveal=[&](double x){return quiet?1.:smooth(x*1.4);};
#endif
    for(int i=0;i<4;i++){
        double k=reveal((dt-.04*i)/.34);
        add(10+i,800-226*k,450+(i-1.5)*91*k,68+9*k,68+9*k,34+4.5*k,k);
    }
    if(page==Page::Actions){
#if SAO_SPATIAL_UI
        add(30,749,767,150,61,30.5);add(31,906,767,150,61,30.5);
        add(waypoint::Rescue,1056,767,136,61,30.5);
        add(95,900,690,448,59,12,f);
        add(89,900,215,458,68,14,f);
#else
        add(30,653,716,152,63,31.5,f);add(31,813,716,152,63,31.5,f);
        add(waypoint::Rescue,965,716,136,63,31.5,f);
#endif
        for(int i=0;i<5;i++){
            double k=reveal((dt-.036*i)/.295);
#if SAO_SPATIAL_UI
            add(14+i,875+25*k,460+(i-2.)*78,446,68,12,k);
#else
            add(14+i,579+228*k,450+(i-2.)*88*k,110+206*k,69,34.5,k);
#endif
        }
    }else if(page==Page::Spells || page==Page::Arts){
        bool swords=page==Page::Arts;
        int n=swords?9:10,base=swords?40:20;
        add(6,574+327*f,209,180+355*f,71,35.5,f);
        for(int i=0;i<n;i++){
            double k=reveal((dt-.032*(i%5)-.081*(i/5))/.33);
            add(base+i,574+(i/5==0?179.:438.)*k,453+((i%5)-2)*81*k,69+173*k,69,34.5,k);
        }
    }else if(page==Page::Appearance){
#if SAO_SPATIAL_UI
        add(60,884,202,506,62,31);
        add(76,820,279,366,65,32.5);
        add(77,1048,279,62,62,31);
        add(78,1124,279,62,62,31);
        add(96,714,355,178,58,29);
        add(98,903,355,178,58,29);
        add(100,1067,355,128,58,29);
        for(int i=0;i<3;i++)add(61+i,703+172*i,436,158,66,33);
        add(64,875,530,506,95,47.5);
        for(int i=0;i<8;i++)add(65+i,651+i*64,619,54,54,27);
        add(73,667,trackY,67,67,33.5);
        add(74,trackX,trackY,326,90,45);
        add(75,1081,trackY,67,67,33.5);
#else
        add(60,574+310*f,212,152+354*f,76,38,f);
        for(int i=0;i<3;i++)add(61+i,574+(129+172*i)*f,328,64+94*f,70,35,f);
        add(64,574+301*f,439,134+372*f,113,43,f);
        for(int i=0;i<8;i++)add(65+i,574+(77+i*64)*f,551,54,54,27,f);
        add(73,574+86*f,648,67,67,33.5,f);
        add(74,574+301*f,648,130+196*f,67,33.5,f);
        add(75,574+516*f,648,67,67,33.5,f);
#endif
        for(int i=0;i<count;i++)if(panels[i].id==61+int(s.kept.glass.mode))panels[i].hot=.78;
    }else if(page==Page::Satchel){
#if SAO_SPATIAL_UI
        add(89,900,215,458,68,14,f);
        add(7,914,442.5,536,285,34,f);
        // The shadow is a temporary recall affordance, not an inventory slot.
        if(groundSword>0)add(94,groundStaff>0?792:914,622,214,56,28,f);
        if(groundStaff>0)add(97,groundSword>0?1038:914,622,214,56,28,f);
#else
        add(7,578+288*f,423,148+284*f,209,44,f);
#endif
    }
}
int Interface::locate(double x,double y)const{
    return locate(ArmWindows::Book,x,y);
}
int Interface::locate(Layer layer,double x,double y)const{
    for(int i=count-1;i>=0;--i){
        const auto& panel=panels[i];
        if(ArmWindows::layer(panel.id)!=layer || !interactive(panel))continue;
        auto tile=display(panel);
#if SAO_SPATIAL_UI
        if(slider(tile.id) && std::abs(y-tile.y-railOffset(tile.id))>23.)continue;
#else
        if((tile.id==74 || tile.id==39) && std::abs(y-tile.y-tile.rail.y)>18.)continue;
#endif
        if((control(tile.id) || tile.id==7) && tile.hit(x,y))return tile.id;
    }
    return -1;
}
int Interface::selectRay(V start,V dir)const{
    double closest=3.68;
    int result=-1;
    for(auto layer:{ArmWindows::Book,ArmWindows::Map,ArmWindows::GM}){
        V hit;
        if(!projectRay(layer,start,dir,hit))continue;
        const auto& host=frame(layer);
        const double distance=length(host.at(hit)-start);
        if(distance>=closest)continue;
        const double r=radiusFor(layer);
        const auto q=r>0.?arc::unwrap(hit,r):hit;
        const double x=800.+q.x*ArmWindows::pixels(layer),y=450.-q.z*ArmWindows::pixels(layer);
        int target=locate(layer,x,y);
#if SAO_SPATIAL_UI
        if(layer!=ArmWindows::Book || page==Page::Appearance){
            if(slider(target))target=-1;
            for(int k=0;k<count;k++){
                const auto& ink=panels[k];
                if(ArmWindows::layer(ink.id)!=layer || !slider(ink.id) || !interactive(ink))continue;
                const auto p=display(ink);
                if(std::abs(x-p.x)>p.w*.5+68 || std::abs(y-p.y)>p.h*.5+68)continue;
                V pixel;
                if(glass::railHit(ink,p,settings,host.local(start),host.r.local(dir),pixel)){
                    target=std::abs(pixel.y-ink.y-ink.rail.y)<=23.?ink.id:-1;
                    break;
                }
            }
        }
#endif
        if(target>=0){closest=distance;result=target;}
    }
    return result;
}
#if !SAO_SPATIAL_UI
bool Interface::pointerSlider(Command& cmd,V start,V ray,bool press,bool held){
    if(!held && !press){pointerOnRail=false;return false;}
    const int id=pointerOnRail?pointerTrack:selectRay(start,ray);
    if((!pointerOnRail && !press) || (id!=39 && id!=74 && !worldRail(id)))return false;
    const auto layer=ArmWindows::layer(id);
    V hit;
    if(!projectRay(layer,start,ray,hit))return false;
    const double x=800.+(layer!=ArmWindows::Book?arc::unwrap(hit,windows.radius):hit).x*ArmWindows::pixels(layer);
    pointerTrack=id;
    if(!std::isfinite(x))return false;
    for(int i=0;i<count;i++){
        const auto& p=panels[i];
        if(p.id!=id || !interactive(p) || p.rail.half<=0.)continue;
        if(id==121&&gmTab==lessonTab){
            lessonDesk.rail(.5+(x-p.x)/(2.*p.rail.half));
            pointerOnRail=held;return true;
        }
        if(worldRail(id)&&gmTab==sculptTab){
            residents.current().sculpt(residents.target,formIndex(id-121),.5+(x-p.x)/(2.*p.rail.half));
            pointerOnRail=held;return true;
        }
        if(worldRail(id) && gmTab==faceTab){
            residents.current().rail(residents.index(id-121),.5+(x-p.x)/(2.*p.rail.half));
            pointerOnRail=held;return true;
        }
        if(worldRail(id) && (worldTab(gmTab) || environmentOpen())){
            if(range(id).set(settings,.5+(x-p.x)/(2.*p.rail.half)))++settingsRevision;
            pointerOnRail=held;return true;
        }
        if(id==39){chart.setZoom(.5+(x-p.x)/(2.*p.rail.half));pointerOnRail=held;return true;}
        cmd.parameter=sat(.5+(x-p.x)/(2.*p.rail.half));
        cmd.order=Order::TintValue;cmd.source=InputType::Desktop;pointerOnRail=held;
        return true;
    }
    pointerOnRail=false;return false;
}
#endif
int Interface::selectTip(V tip)const{
    if(!initialized)return -1;
    const auto layer=touchLayer(tip);
    const V q=unwrap(layer,tip);
    if(q.y<-.024 || q.y>.038)return -1;
    return locate(layer,800.+q.x*ArmWindows::pixels(layer),450.-q.z*ArmWindows::pixels(layer));
}
void Interface::changeFocus(int id,double now){
#if SAO_SPATIAL_UI
    if(now!=focusStamp || id<0 || highlight<0 || highlight!=lastFocus || id==lastFocus)highlight=control(id)?id:-1;
    focusStamp=now;
#else
    highlight=id;
#endif
    if(now-pressed>.24)down=-1;
}
bool Interface::accept(Command& cmd,int id,InputType type,double now){
    if(id<0 || (now-pressed<.18 && down==id))return false;
    bool visible=false;
    for(int k=0;k<count;k++)if(panels[k].id==id && interactive(panels[k]))visible=true;
    if(!visible)return false;
    if(id==3)cmd.order=page==Page::Hold?Order::Resume:Order::Enter;
    else if(id==5 && page!=Page::Actions)cmd.order=Order::Overview;
    else if(id==5||id==4||id==13)cmd.order=Order::Back;
    else if(id==10)cmd.order=Order::Spells;
    else if(id==11)cmd.order=Order::Arts;
    else if(id==12)cmd.order=Order::Satchel;
    else if(id==14)cmd.order=revive?Order::Resume:Order::Challenge;
    else if(id==15)cmd.order=Order::Palm;
    else if(id==16)cmd.order=Order::Swap;
    else if(id==17)cmd.order=Order::Appearance;
    else if(id==52 && (fruitStored || fruitHeld))cmd.order=Order::Satchel;
    else if(id==30 || id==52){locateApple=id==52;cmd.order=Order::Map;}
    else if(id==31){if(!windows.gm.open)gmTab=3;cmd.order=Order::GM;}
    else if(id==33){chart.fold();chart.nearMe();}
    else if(id==34){chart.fold();chart.overview();}
    else if(id==35)chart.next();
    else if(id==waypoint::People)chart.toggle(LiveMap::Drawer::People);
    else if(id==waypoint::Directory)chart.toggle(LiveMap::Drawer::Shrines);
    else if(waypoint::marker(id) && chart.drawer==LiveMap::Drawer::People){
        chart.focus(LiveMap::Fruit+id-waypoint::Marker);chart.fold();
    }
    else if(id==waypoint::Rescue || id==waypoint::Alert){flightRequest=rescueRequest;trouble.dismiss(trouble.prior);}
    else if(id==waypoint::Dismiss)trouble.dismiss(trouble.prior);
    else if(id==waypoint::Fly && chart.destination()>=0)flightRequest=chart.destination();
    else if(id>=waypoint::First && id<waypoint::Fly && chart.drawer==LiveMap::Drawer::Shrines)flightRequest=id-waypoint::First;
    else if(id==37 || id==38)chart.setZoom(chart.zoom()+(id==37?-.075:.075));
    else if(id==93)cmd.order=Order::Map;
    else if(id==54)cmd.order=Order::CloseMap;
    else if(id==56)cmd.order=Order::CloseGM;
#if !SAO_SPATIAL_UI
    else if(id==49)gmTab=3;
    else if(adjustWorld(id)){}
    else if(id==50)deskContacts=!deskContacts;
#endif
    else if(id==100){if(!windows.gm.open)gmTab=0;cmd.order=Order::GM;}
    else if(id==101)cmd.order=Order::Appearance;
    else if(id==18)cmd.order=Order::Leave;
    else if(id==61)cmd.order=Order::ClearGlass;
    else if(id==62)cmd.order=Order::AdaptiveGlass;
    else if(id==63)cmd.order=Order::TintGlass;
    else if(id>=65 && id<=72){cmd.order=Order::Hue;cmd.parameter=(id-65)/8.;}
    else if(id==73 || id==75){cmd.order=Order::TintStep;cmd.parameter=id==73?-.075:.075;}
    else if(id==8)cmd.order=Order::Open;
    else if(id>=20 && id<30){cmd.book=Tool::Spell;cmd.choose=id-20;}
    else if(id>=40 && id<49){cmd.book=Tool::Sword;cmd.choose=id-40;}
    else return false;
    cmd.source=type;pressed=now;down=id;return true;
}
} // namespace ain::play
