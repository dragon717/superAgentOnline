// The rendering anchor is a translation only. Sculpt metres, collision metres
// and the real first-floor origin are all preserved.
#include "Tide/Surface.inl"
struct FFieldVisit {
    tide::Visit Trip;
    TUniquePtr<tide::Encounter> Model;
    FTideSurface Giants[2];
    UProceduralMeshComponent* Signals=nullptr;
    tide::Clay Trace;
    uint64 LastFrame=~0ull,LastDraw=0;
    bool Visible=false,Failed=false;
    bool Open(AActor* stage,UMaterialInterface* props){
        if(Model)return true;
        if(Failed)return false;
        auto* skin=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Runtime/FieldLight/M_Tide.M_Tide"));
        if(!skin){Failed=true;return false;}
        const FVector origin=FieldCM(tide::creekOffset);
        for(int i=0;i<2;i++){
            auto* component=FieldMesh(stage,skin);
            component->SetWorldLocation(origin);
            component->SetVisibility(false);
            if(!Giants[i].start(i,component)){
                Failed=true;UE_LOG(LogTemp,Error,TEXT("SAO_TIDE bad model or mismatched finish %d"),i);return false;
            }
        }
        Signals=FieldMesh(stage,props);
        Signals->SetWorldLocation(origin);Signals->SetVisibility(false);
        Model=MakeUnique<tide::Encounter>();
        return true;
    }
    void Show(bool show,FWorldLighting& light){
        if(Visible==show)return;
        Visible=show;
        if(Signals)Signals->SetVisibility(show);
        for(auto& animal:Giants)animal.show(show);
        if(!show){
            LastFrame=~0ull;LastDraw=0;
            for(int i=2;i<10;i++)light.Foot(i,{},0.);
        }
    }
    field::Regions* Pages(FFieldRuntime& L){
#if AINCRAD_VISIONOS
        return &L.Vision.Stream;
#else
        return L.Floor?&L.Floor->Stream:nullptr;
#endif
    }
    bool TravelFrame(FFieldRuntime& L,double dt){
        auto& flight=L.Flight;auto& ui=L.UI;auto& s=L.Game;
        const auto* encounter=Model?&Model->s:nullptr;
        if(!flight.active){
            if(s.mode!=field::Entry::Field)flight.settle=0.;
            else if(L.Input.tracked)flight.settle=std::max(0.,flight.settle-dt);
            const int request=ui.flightRequest;ui.flightRequest=-1;
            if(request==-1)return false;
            if(!L.Input.tracked || !flight.begin(s,ui,L.Base,Pages(L),request,encounter)){
                ui.chart.denied=true;
                s.emit(field::Sound::Denied,s.head(),.25);
                return false;
            }
            L.PendingTap=0;L.MouseAttack={};L.AttackButton[0]=L.AttackButton[1]={};
            ui.crossing=field::Interface::Crossing::None;
#if SAO_SPATIAL_UI
            ui.endMove();ui.cancelFeedback();
#else
            ui.pointerOnRail=false;ui.pointerTrack=-1;
#endif
#if AINCRAD_VISIONOS
            L.Vision.Controls.cancel();L.Vision.Kit.clearInput();L.Vision.Bag.clear();
            L.Neutral=true;L.Vision.Rescue.reset();L.Vision.RescueKey=-1;
#endif
            UE_LOG(LogTemp,Display,TEXT("SAO_FLIGHT depart=%d target=%d seconds=%.2f"),flight.source,flight.destination,flight.duration);
        }
        flight.advance(s,ui,L.Base,Pages(L),L.Input,dt,encounter);
        if(!Trip.close(s,170.))Show(false,*L.Lighting);
        if(!flight.active){
            if(!ui.chart.denied){
                Trip.returning=false;Trip.carry=0.;Trip.bell=Trip.throwing=false;
                ui.returnReady=false;
            }
            L.bWaitingSave=true;
#if AINCRAD_VISIONOS
            L.Vision.NextLoad=0;L.Vision.HaveFloor=true;L.Vision.HaveSafeFoot=false;
            L.HasPose=false;L.Neutral=true;L.Vision.RestoreFacing=true;
            L.Vision.Controls.orbit.initialized=false;
#else
            if(L.Floor)L.Floor->Next=0.;
#endif
            UE_LOG(LogTemp,Display,TEXT("SAO_FLIGHT landed=%d target=%d"),int(!ui.chart.denied),flight.destination);
        }
        return true;
    }
    void Tick(FFieldRuntime& L,AActor* stage,UMaterialInterface* mat,const ain::Player& previous,double before){
        using Action=tide::Visit::Action;
        auto& S=L.Game;auto& UI=L.UI;
        const auto cmd=UI.crossing;UI.crossing=Action::None;
        if(!S.hasTracking || !L.Input.tracked){
            Trip.bell=Trip.throwing=false;return;
        }
        const bool move=cmd==Action::Travel || cmd==Action::LowBank || cmd==Action::HighBank;
        if(move && S.canPlay()){
#if !AINCRAD_VISIONOS
            const bool firstVisit=!Model && L.Floor && !Trip.close(S,170.);
#endif
            if(!(Trip.returning&&cmd==Action::Travel) && !Open(stage,mat)){UI.travelFailed=true;return;}
#if !AINCRAD_VISIONOS
            if(firstVisit){
                // Register the posed meshes at their real site for one render
                // frame before moving the camera. No simulation, audio or save
                // changes yet. The next tracked frame consumes the same request.
                Show(true,*L.Lighting);
                for(auto& beast:Model->s.beasts)Giants[beast.id].draw(beast,0.,{},S.sim.weather.rain());
                Trace.faces.clear();tide::effects(Trace,Model->s);SubmitSignals(Signals,Trace);
                UI.crossing=cmd;
                return;
            }
#endif
            if(!Trip.travel(S,UI,L.Base,Pages(L),cmd,Model?&Model->s:nullptr)){
                if(!Trip.close(S,170.))Show(false,*L.Lighting);
                return;
            }
            L.MouseAttack={};L.AttackButton[0]=L.AttackButton[1]={};
            L.Input={};L.PendingTap=0;L.bWaitingSave=true;
#if AINCRAD_VISIONOS
            L.Vision.NextLoad=0;L.Vision.HaveFloor=true;
            L.Vision.Kit.clearInput();L.Vision.Controls.cancel();
            L.Vision.RestoreFacing=true;L.HasPose=false;L.Neutral=true;
#else
            if(L.Floor)L.Floor->Next=0.;
#endif
#if SAO_SPATIAL_UI
            UI.endMove();UI.cancelFeedback();
#else
            UI.pointerOnRail=false;
#endif
            UE_LOG(LogTemp,Display,TEXT("SAO_TIDE travel creek=%d foot=%.3f,%.3f,%.3f faces=%d"),int(Trip.returning),
                S.player.foot.x,S.player.foot.y,S.player.foot.z,int(L.Base.faces.size()));
        }
        UI.atCreek=Trip.close(S);UI.returnReady=Trip.returning;
        UI.onLowBank=UI.atCreek && tide::gap(S.player.foot,tide::site+tide::approach)<
            tide::gap(S.player.foot,tide::site+tide::overlook);
        const bool inRange=Trip.close(S,170.) && S.mode==field::Entry::Field;
        if(!inRange || !Open(stage,mat)){
            Show(false,*L.Lighting);UI.loadedGiants=false;UI.nearBell=false;
            S.markers.clear();S.sim.breakage.blows.clear();S.nearbySwell.active.clear();
            Trip.bell=Trip.throwing=false;
            if(Failed)UI.travelFailed=true;
            return;
        }
        UI.loadedGiants=true;
        auto& s=Model->s;
        if(cmd==Action::Restart && S.canPlay() && UI.atCreek){
            tide::Visit::reset(S,*Model);
            Trip.carry=0.;Trip.bell=Trip.throwing=false;Trip.mixer={};LastFrame=~0ull;
        }
        if(cmd==Action::Ring || cmd==Action::Throw || cmd==Action::Restart){
            Trip.bell=cmd==Action::Ring;Trip.throwing=cmd==Action::Throw;
            S.gmOpen=false;S.page=field::Page::Hidden;
        }
        if(!move && cmd!=Action::Restart){
            Trip.step(*Model,S,L.Input,previous,S.sim.now-before,[](const tide::Event& e){
#if !UE_BUILD_SHIPPING
                if(e.kind!=tide::Kind::Splash && e.kind!=tide::Kind::Step)
                    UE_LOG(LogTemp,Display,TEXT("SAO_TIDE time=%.3f event=%s actor=%d target=%d"),e.time,UTF8_TO_TCHAR(tide::label(e.kind)),e.actor,e.other);
#endif
            });
        }
        S.nearbySwell.active=s.swell.active;
        for(auto& wave:S.nearbySwell.active){
            wave.at=wave.at+tide::creekOffset;
            wave.born+=S.sim.now-s.time();
        }
        S.markers.resize(s.objects.size());
        for(size_t i=0;i<s.objects.size();i++){
            const auto& o=s.objects[i];
            const double span=o.kind==tide::PropKind::Bell?1.38:o.radius;
            const auto centre=o.p+tide::creekOffset;
            S.markers[i]=o.intact()?ain::breakage::box(centre-ain::V{span,span,0.},centre+ain::V{span,span,o.height},
                ain::breakage::Kind::Stone):ain::breakage::Piece{};
        }
        UI.nearBell=s.nearBell() && s.time()-s.lastBell>3.8;
        UI.crossingResult=int(s.outcome);
        Show(true,*L.Lighting);
        if(LastFrame==s.tick)return;
        LastFrame=s.tick;
        const int rate=std::clamp(int(UI.settings.poseRate),15,60);
        const bool redraw=!LastDraw || LastDraw>LastFrame || LastFrame*rate/60!=LastDraw*rate/60;
        if(redraw)LastDraw=LastFrame;
        for(auto& b:s.beasts){
            const auto wind=field::environment::sample(UI.settings,S.sim,tide::creekOffset+b.p);
            const auto breeze=wind.direction*field::environment::force(wind,UI.settings,tide::creekOffset+b.p,1.)+
                field::airflow::local(S.sim,tide::creekOffset+b.p+tide::up*b.height());
            if(redraw)Giants[b.id].draw(b,s.time(),breeze,S.sim.weather.rain());
            for(int j=0;j<4;++j){
                const auto& foot=b.feet[j];
                const double height=std::max(0.,foot.sole.z-s.stand(foot.sole));
                const double radius=b.footRadius()*tide::sat(1.-height/1.1);
                L.Lighting->Foot(2+4*b.id+j,foot.sole+tide::creekOffset,radius);
            }
        }
        Trace.faces.clear();tide::effects(Trace,s);
        for(auto& b:s.beasts)Giants[b.id].letters(Trace,b,s.time(),S.head());
        SubmitSignals(Signals,Trace);
    }
};
