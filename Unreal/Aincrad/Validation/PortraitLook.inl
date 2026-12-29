// Entered only by the Mac Development -FieldProof -FieldRun=portrait path.
// Dispatch real ray hits against the current GM and capture the resident at spawn.
if(mode==TEXT("portrait")){
    if(n==1){ui.gmTab=3;c.order=field::Order::GM;}
    if(n==5)tap(132);
    if(n==9)Capture(TEXT("face-menu"),L);
    if(n==10)tap(138);
    if(n==13){
        bool changed=false;
        for(int k=0;k<ui.count;k++)if(ui.panels[k].id==121){
            const auto& rail=ui.panels[k];
            auto pt=ui.position(121,rail.x+.55*rail.rail.half,rail.y+rail.rail.y);
            auto dir=ain::unit(pt-s.head());
            changed=ui.pointerSlider(c,s.head(),dir,true,true);
            ui.pointerSlider(c,s.head(),dir,false,false);
        }
        good&=changed&&ui.residents.current().value[ain::portrait::PullLeft]==78;
        UE_LOG(LogTemp,Display,TEXT("FACE_DRAG id=%d left=%d ok=%d"),ui.residents.target,
            ui.residents.current().value[ain::portrait::PullLeft],int(good));
    }
    if(n==16)Capture(TEXT("face-corner"),L);
    if(n==18)tap(140);
    if(n==22)Capture(TEXT("face-shading"),L);
    if(n==23)tap(141);
    if(n==26)Capture(TEXT("face-lamps"),L);
    if(n==27)tap(145);
    if(n==28)tap(146);
    // Distinct presses must clear the existing 180 ms repeated-button guard.
    if(n==29||n==33)tap(142);
    if(n==35){
        good&=ui.residents.current().style==ain::portrait::Airy;
        Capture(TEXT("face-hair"),L);
    }
    if(n==36)tap(147);
    if(n==38)tap(143);
    if(n==40){
        good&=!ui.residents.current().value[ain::portrait::Dynamics];
        Capture(TEXT("face-flow"),L);
    }
    if(n==41)tap(144);
    if(n==43)tap(56);
    if(n>=44){
        constexpr double look=.708;
        const auto target=ain::people::town::mark(s,7);
        s.player.foot=field::origin+target-field::heading(look)*.61;
        s.player.yaw=look-.35;s.player.pitch=-.276;
    }
    auto& courier=ui.residents.actors[1];
    if(n==46){courier.finish(ain::portrait::Clay);courier.pose(ain::portrait::Neutral);}
    if(n==60)Capture(TEXT("face-clay"),L);
    if(n==61)courier.finish(ain::portrait::Portrait);
    if(n==74)Capture(TEXT("face-color"),L);
    if(n==75)courier.pose(ain::portrait::Wink);
    if(n==88)Capture(TEXT("face-wink"),L);
    if(n==89){
        courier.pose(ain::portrait::Neutral);courier.hairstyle(ain::portrait::Airy);
        courier.set(ain::portrait::Length,121);
    }
    if(n==103 && L.People.IsValid()){
        const auto& f=L.People->Figures[8];
        good&=f.Visible && !f.State.hairFrame.curves.empty();
        UE_LOG(LogTemp,Display,TEXT("RESIDENT_GUIDES courier=%d ok=%d"),int(f.State.hairFrame.curves.size()),int(good));
        Capture(TEXT("face-airy"),L);
    }
    if(n==104)courier.hairstyle(ain::portrait::Soft);
    if(n==118)Capture(TEXT("face-soft"),L);
    if(n==119)courier.restore();
    if(n==126||n==134||n==142){
        if(!L.People.IsValid()){good=false;Complete();return;}
        const auto& actor=L.People->Figures[8];
        const auto& state=actor.State;
        const auto& hair=state.hairFrame;
        const auto& face=L.People->PortraitLibrary.models[1];
        good&=face.ready()&&actor.Visible&&!courier.manual&&!courier.solveHair();
        // The courier keeps an active contact shell even at rest. Require
        // its fitted vertices to match a fresh solve for this same pose.
        // Hiding the hair, in contrast, must actually release both arrays.
        double error=0;
        if(n==134){
            good&=hair.curves.empty()&&hair.turns.empty();
            courier.restore();
        }else{
            ain::people::HairFrame clean;ain::people::Mesh mesh;
            const ain::portrait::State neutral;
            ain::people::town::coiffure(mesh,face,state.pose,hair.time,true,&neutral,clean,&state.mantle);
            good&=state.mantle.ready&&!hair.dynamic&&hair.curves.size()==face.guides.size()&&
                hair.curves.size()==clean.curves.size()&&hair.curves.size()==hair.turns.size();
            for(size_t i=0;i<std::min(hair.curves.size(),clean.curves.size());++i){
                for(int j=0;j<ain::portrait::knots;++j){
                    const auto& g=hair.curves[i];
                    const double gap=ain::portrait::mag(g.q[j]-clean.curves[i].q[j]);
                    good&=gap<1.e-5&&ain::portrait::mag(g.vel[j])<1.e-6;
                    error=std::max(error,gap);
                }
            }
            if(n==126)courier.set(ain::portrait::Groom,0);
        }
        UE_LOG(LogTemp,Display,TEXT("AF_RESET n=%d mantle=%d dynamic=%d curves=%d referenceMm=%.9f ok=%d"),
            n,int(state.mantle.ready),int(hair.dynamic),int(hair.curves.size()),error,int(good));
        if(n==142)Complete();
    }
    return;
}
