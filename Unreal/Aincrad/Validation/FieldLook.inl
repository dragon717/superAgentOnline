// Mac Development. The capture passes ordinary input through the player,
// streams Floor 1, and observes the actual post-tonemap viewport.
struct FFieldLook {
    int frame=-1;
    double last=0;
    TArray<double> timing[4];
    TOptional<FEngineShowFlags> normalFlags;
    FVector2D initialBankAim=FVector2D::ZeroVector;
    FString mode,showFolder;
    bool good=true;
    double deathStamp=-1.,returnStamp=-1.;
    int startFrame()const{
        return mode==TEXT("cleavestone")?72:mode==TEXT("cleavewood")?55:mode==TEXT("cleavepot")?57:48;
    }
    void Begin(){
        FParse::Value(FCommandLine::Get(),TEXT("FieldRun="),mode);
        if(mode.IsEmpty())mode=TEXT("menu");
    }
    void Capture(const FString& name,FFieldRuntime& L){
        const FString root=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/World"));
        IFileManager::Get().MakeDirectory(*root,true);
        FScreenshotRequest::RequestScreenshot(root/(name+TEXT(".png")),false,false);
        const auto& p=L.Game.player;
        UE_LOG(LogTemp,Display,TEXT("FIELD_FRAME name=%s xyz=%.3f,%.3f,%.3f clock=%.2f tab=%d count=%d"),
            *name,p.foot.x,p.foot.y,p.foot.z,L.Creek->Model?L.Creek->Model->s.time():0.,L.UI.gmTab,L.UI.count);
    }
    void Complete(){
        UE_LOG(LogTemp,Display,TEXT("FIELD_DONE mode=%s ok=%d"),*mode,int(good));
        FPlatformMisc::RequestExit(false);
    }
    void Step(FFieldRuntime& L,float& dt){
        auto& s=L.Game;auto& ui=L.UI;auto& c=L.Input;
        c={};c.source=field::InputType::Replay;
        if(FScreenshotRequest::IsScreenshotRequested()){dt=0.;return;}
        dt=1.f/12.f;++frame;
        auto tap=[&](int id){
            bool ok=false;
            for(int k=0;k<ui.count;k++){
                const auto& p=ui.panels[k];if(p.id!=id)continue;
                const auto ray=ain::unit(ui.position(id,p.x,p.y)-s.head());
                const auto selected=ui.selectRay(s.head(),ray);
                ok=selected==id && ui.accept(c,selected,field::InputType::Desktop,s.elapsed);
                break;
            }
            good&=ok;
            UE_LOG(LogTemp,Display,TEXT("FIELD_TAP id=%d ok=%d"),id,int(ok));
        };
        if(frame==0){
            if(mode==TEXT("worldread")){
                const auto& witness=s.sim.residents[0];
                good&=witness.dead() && s.kept.task==field::Errand::Inspect &&
                      ain::length(witness.foot-ain::people::town::home(s,0))<.001;
                UE_LOG(LogTemp,Display,TEXT("MATTER_WITNESS dead=%d inspecting=%d ok=%d"),
                    int(witness.dead()),int(s.kept.task==field::Errand::Inspect),int(good));
            }
            c.order=field::Order::Enter;
        }
        if(frame>=30 && frame<startFrame() && mode==TEXT("cleavepot")){
            c.look=true;c.yaw=0.;
            if(frame<51)c.strafe=1.;else c.drive=1.;
        }
        if(frame>=30 && frame<startFrame() && (mode==TEXT("cleavewood") || mode==TEXT("cleavestone"))){
            // Walk around the tray at spawn, then approach from the side.
            const bool rock=mode==TEXT("cleavestone");
            c.look=true;c.yaw=0.;
            if(frame<36)c.strafe=1.;
            else if(frame<41)c.drive=1.;
            else{
                const auto delta=(rock?ain::V{2.13,12.4,0}:ain::V{4.89,4.75,0})-s.feet();
                c.yaw=std::atan2(delta.x,delta.y);
                if(ain::length(delta)>3.25)c.drive=.9;
            }
        }
        if(frame<startFrame())return;
        const int n=frame-startFrame();
        // Exercise the live first-floor camera and ordinary command edges.
        // Unlike the offline reel this also runs streaming, HUD and depth.
        if(mode==TEXT("singularity") || mode==TEXT("cleave") || mode==TEXT("cleaveworld") ||
           mode==TEXT("cleavewood") || mode==TEXT("cleavestone") || mode==TEXT("wellshort") || mode==TEXT("wellside") ||
           mode==TEXT("returning") || mode==TEXT("residentcut") || mode==TEXT("cleavepot")){
            const bool returning=mode==TEXT("returning");
            const bool residentCut=mode==TEXT("residentcut");
            const bool closeWood=mode==TEXT("cleavewood"),closeStone=mode==TEXT("cleavestone");
            const bool closePot=mode==TEXT("cleavepot"),streamed=mode==TEXT("cleaveworld");
            const bool cut=mode==TEXT("cleave") || streamed || closeWood || closeStone || closePot;
            const bool brief=mode==TEXT("wellshort"),side=mode==TEXT("wellside");
            const bool film=FParse::Param(FCommandLine::Get(),TEXT("FieldFilm"));
            dt=1.f/30.f;
            c.source=field::InputType::Desktop;c.look=true;
            c.yaw=streamed?1.028:.17;c.pitch=streamed?.081:cut?.048:-.012;
            if(closeWood || closeStone || closePot){
                const auto target=closeStone?ain::V{2.13,12.4,.813}:closePot?ain::V{5.96,4.75,1.33}:ain::V{4.89,4.75,.584};
                const auto delta=target-s.head();
                c.yaw=std::atan2(delta.x,delta.y);
                c.pitch=std::atan2(delta.z,ain::length(field::flat(delta)));
                if(n>=16 && n<65 && ain::length(field::flat(delta))>1.43)c.drive=closeStone?1.:.36;
            }
            if(side)c.yaw-=.32*field::smooth((n-19.)/56.);
            if(brief)c.yaw=.792;
            if(returning){
                c.yaw+=.49*field::smooth((n-231.)/41.);
                c.pitch-=.083*field::smooth((n-231.)/41.);
            }
            c.strafe=side && n>=19 && n<75?.75:!cut && !brief && n>=52 && n<67?.66:0.;
            if(returning || residentCut)c.strafe=0.;
            if(residentCut){
                const auto& body=s.sim.residents[7];
                const auto station=ain::people::town::home(s,7);
                const auto follow=body.dead()?field::smooth((s.sim.now-body.lastHit-.36)/.8):0.;
                const auto point=ain::people::town::mark(s,7)*(1.-follow)+station*follow;
                const auto delta=point+field::Z*1.02-s.head();
                c.yaw=std::atan2(delta.x,delta.y);
                c.pitch=std::atan2(delta.z,ain::length(field::flat(delta)));
            }
            const auto basis=field::axes(c.yaw,c.pitch);
            for(int j:{0,1}){
                auto& hand=c.palms[j];hand.valid=true;
                hand.grasp={s.head()+basis.world({j?.203:-.203,.436,-.187}),basis};
                hand.tip=hand.grasp.p+basis.y*.086;
            }
            if(n==1){c.choose=cut || residentCut?8:5;c.book=field::Tool::Spell;}
            c.press=n==8;c.release=n==(cut?10:brief?14:returning?204:99);
            if(residentCut){c.press=n<=104 && n%24==8;c.release=n<=106 && n%24==10;}
            const int finalFrame=cut?70:brief?106:returning?369:residentCut?299:191;
            auto take=[&](){Capture(FString::Printf(TEXT("%s-%03d"),*mode,n),L);};
            if(film && n<=finalFrame)take();
            const auto shot=[&](int k){
                if(n!=k)return;
                if(!film)take();
                UE_LOG(LogTemp,Display,TEXT("SPELL_FRAME n=%d now=%.4f hold=%.4f pause=%.4f wells=%d blocks=%d sections=%d"),
                    n,s.sim.now,s.attack.charge,s.cutPause,int(s.sim.wells.size()),int(s.sim.blocks.size()),int(s.sim.breakage.sections.size()));
                const auto& courier=s.sim.residents[7];
                const auto mark=ain::people::town::mark(s,7);
                UE_LOG(LogTemp,Display,TEXT("FIELD_RESIDENT n=%d A02=%.2f,%.2f,%.2f hp=%.1f air=%d"),
                    n,mark.x,mark.y,mark.z,courier.health,int(courier.airborne));
            };
            shot(6);shot(9);shot(12);shot(16);shot(26);shot(47);
            if(cut){
                shot(14);shot(19);shot(23);shot(32);shot(38);shot(59);shot(70);
                if(n==11)good&=s.cutPause>0. && s.sim.cleave.hit && !s.stopped;
                if(streamed && n==11)good&=!s.sim.breakage.sections.empty();
                if(closePot && n==11)good&=std::count_if(s.sim.blocks.begin(),s.sim.blocks.end(),
                    [](const auto& b){return b.material==field::Material::Clay && b.solid;})==2;
                if(n==finalFrame+1){good&=s.cutPause<=0. && !s.stopped;Complete();}
            }else if(returning || residentCut){
                const auto& body=s.sim.residents[7];
                if(n==6)good&=L.People && L.People->Figures[8].Visible;
                if(n==177 || n==(returning?312:252))good&=body.dead() && L.People && !L.People->Figures[8].Visible;
                if(body.dead() && deathStamp<0.)deathStamp=body.lastHit;
                if(!body.dead() && deathStamp>=0. && returnStamp<0.){
                    returnStamp=s.sim.now;
                    UE_LOG(LogTemp,Display,TEXT("RESIDENT_RETURN A02 death=%.4f returned=%.4f seconds=%.4f n=%d"),
                           deathStamp,returnStamp,returnStamp-deathStamp,n);
                }
                if(returning)for(int k:{67,122,177,201,223,260,298,312,324,334,356,369})shot(k);
                else for(int k:{39,62,86,103,105,112,119,128,177,252,258,261,273,299})shot(k);
                if(n==finalFrame+1){
                    good&=deathStamp>=0. && returnStamp-deathStamp>=4.999 && returnStamp-deathStamp<5.034 &&
                          !body.displaced && body.health==100. && L.People && L.People->Figures[8].Visible;
                    Complete();
                }
            }else if(brief){
                shot(31);shot(35);shot(75);shot(106);
                if(n==16)good&=!s.attack.casting && s.sim.wells.size()==1;
                if(n==finalFrame+1){good&=s.sim.wells.empty() && !s.attack.casting;Complete();}
            }else{
                for(int k:{68,98,100,106,114,116,120,129,148,191})shot(k);
                if(n==47)good&=s.attack.casting && s.attack.index==5;
                if(n==98 && !side)good&=s.sim.residents[7].airborne && s.sim.residents[7].health<100.;
                if(n==106)good&=!s.sim.wells.empty() && s.sim.wells.back().radius()>0.;
                if(n==finalFrame+1){good&=s.sim.wells.empty() && !s.attack.casting;Complete();}
            }
            return;
        }
#include "PortraitLook.inl"
#include "AFRenderProof.inl"
#include "AFShow.inl"
#include "GMProof.inl"
#include "EnvBenchmark.inl"
#include "CreekCosts.inl"
#include "ImpactProof.inl"
#include "EnvironmentLook.inl"
        if(n==0)Capture(TEXT("home"),L);
        if(mode==TEXT("menu")){
            if(n==2){ui.gmTab=3;c.order=field::Order::GM;}
            if(n==6)tap(79);
            if(n==9)Capture(TEXT("materials"),L);
            if(n==11)tap(107);
            if(n==14)tap(80);
            if(n==18)Capture(TEXT("lighting"),L);
            if(n==21){
                for(int k=0;k<ui.count;k++)if(ui.panels[k].id==122){
                    const auto& row=ui.panels[k];
                    const auto q=ui.position(122,row.x+.4*row.rail.half,row.y+row.rail.y);
                    const auto dir=ain::unit(q-s.head());
                    bool changed=ui.pointerSlider(c,s.head(),dir,true,true);
                    ui.pointerSlider(c,s.head(),dir,false,false);
                    good&=changed && std::abs(ui.settings.occlusion-.7)<.015 && std::abs(ui.settings.roughness-.55)<.005;
                    UE_LOG(LogTemp,Display,TEXT("FIELD_DRAG occlusion=%.3f rough=%.3f ok=%d"),ui.settings.occlusion,ui.settings.roughness,int(good));
                }
            }
            if(n==25)Capture(TEXT("occlusion"),L);
            if(n==27)tap(81);
            if(n==30)Capture(TEXT("travel"),L);
            if(n==33)tap(82);
            if(n==81)Capture(TEXT("arrived"),L);
            if(n==84){c.order=field::Order::GM;ui.gmTab=field::giantTab;}
            if(n==88)Capture(TEXT("giants"),L);
            if(n==91)tap(80);
            if(n==94)tap(102);
            if(n==97)good&=ui.settings.occlusion==1. && std::abs(ui.settings.roughness-.55)<.005;
            if(n==99)tap(79);
            if(n==103)tap(102);
            if(n==106)tap(81);
            if(n==110)tap(84);
            if(n==114)Capture(TEXT("bell"),L);
            if(n==115)good&=L.Creek->Model && L.Creek->Model->s.lastBell>0.;
            if(n==124){c.order=field::Order::GM;ui.gmTab=field::giantTab;}
            if(n==128)tap(83);
            if(n==130)good&=L.Creek->Model && L.Creek->Model->s.time()<.3;
            if(n==134){c.order=field::Order::GM;ui.gmTab=field::giantTab;}
            if(n==138)tap(82);
            if(n==178)Capture(TEXT("back"),L);
            if(n==180){
                good&=!ui.returnReady && ain::length(s.feet())<.01 && ui.settings.roughness==.5;
                Complete();
            }
            return;
        }
        if(n==1)ui.crossing=field::Interface::Crossing::Travel;
        if(n<4)return;
        if(!L.Creek->Model || !ui.atCreek){good=false;Complete();return;}
        if(mode==TEXT("walk")){
            for(int k : {20,48,69,81,90,97,108,119,129,140,169,210,276,303}){
                if(n==k)Capture(FString::Printf(TEXT("creek-%03d"),n),L);
            }
            if(n==304)Complete();
            return;
        }
        if(n<107)return;
        dt=0.f;
        const int i=n-107;
        if(mode==TEXT("sites")){
            struct Site {double x,y,z,yaw,pitch;};
            const Site choices[]={
                {-54,25,6.048,2.004,.094},{-63,24,6.190,1.935,.084},{33,-22,11.476,-.983,.007},
                {-1,42,7.459,3.118,.102},{-7,35,7.61,2.944,.115},{-41,22,4.366,2.063,.158},
                {23,-21,11.008,-.831,.024},{8,35,6.473,-2.917,.146},{-12,43,7.765,2.869,.089},
                {-17,-24,8.675,.616,.104},{-35,-21,6.741,1.03,.122},{-17,35,7.582,2.689,.107},
                {25,-32,12.823,-.663,-.026},{-49,-25,6.014,1.099,.104}};
            const int which=i/14;
            if(which>=int(UE_ARRAY_COUNT(choices))){Complete();return;}
            const auto& q=choices[which];
            if(i%14==0){
                auto p=tide::site+ain::V{q.x,q.y,q.z};
                if(!L.Floor->Stream.collision(L.Base,p) || !ain::groundFoot(L.Base,p)){good=false;return;}
                s.player={p,q.yaw,q.pitch,p.z+ain::eyeHeight};
            }
            L.Floor->Next=0.;
            if(i%14==13)Capture(FString::Printf(TEXT("site-%02d"),which),L);
            return;
        }
        if(mode==TEXT("pairs")){
            const int item=i/12;
            if(item>=2+2*field::worldCount){Complete();return;}
            if(i%12==0){
                ui.settings={};
                if(item>=2)field::rangeFor(4+(item-2)/10,((item-2)/2)%5).set(ui.settings,double(item%2));
                ++ui.settingsRevision;
            }
            if(i%12==11)Capture(FString::Printf(TEXT("pair-%02d"),item),L);
            return;
        }
        good=false;Complete();
    }
};
