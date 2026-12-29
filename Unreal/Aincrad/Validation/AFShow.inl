// Optional recording. Use the existing field entry and cursor ray so this
// shows the shipped UI rendered by the player camera. No desktop capture.
if(mode==TEXT("afshow")){
    dt=1.f/30.f;
    const auto mark=ain::people::town::mark(s,4);
    constexpr double view=1.5*ain::pi;
    s.player.foot=field::origin+mark-field::heading(view)*.83;
    s.player.eyeZ=s.player.foot.z+ain::eyeHeight;
    s.player.yaw=view-.17;s.player.pitch=.043;
    auto& actor=ui.residents.actors[6];
    if(!n){
        actor.pose(ain::portrait::Neutral);
        actor.set(ain::portrait::Dynamics,0);
        showFolder=TEXT("af-show-")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        auto path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/World")/showFolder);
        IFileManager::Get().MakeDirectory(*path,true);
        UE_LOG(LogTemp,Display,TEXT("AF_SHOW_DIR %s"),*path);
    }
    if(n==16){ui.gmTab=3;c.order=field::Order::GM;}
    if(n==22)tap(168);
    if(n==26)good&=ui.residents.target==6;
    if(n<25)return;
    int f=n-25;
    auto scrub=[&](int id,int from,int to,double a,double b){
        if(f<from||f>to)return;
        auto fraction=field::smooth((f-from)/double(to-from));
        auto value=a+(b-a)*fraction;
        bool moved=false;
        for(int k=0;k<ui.count;k++){
            const auto& p=ui.panels[k];if(p.id!=id)continue;
            auto sample=ui.position(id,p.x+(2*value-1)*p.rail.half,p.y+p.rail.y);
            auto ray=ain::unit(sample-s.head());
            moved=ui.pointerSlider(c,s.head(),ray,true,true);
            if(f==to)ui.pointerSlider(c,s.head(),{},false,false);
            break;
        }
        good&=moved;
    };
    scrub(121,14,42,.657,0.);
    scrub(121,53,90,0.,1.);
    if(f==100)tap(178);
    if(f==110)tap(173);
    scrub(124,121,149,.45,.96);
    scrub(124,155,183,.96,.15);
    if(f==191)tap(178);
    if(f==202){good&=!actor.form.active();tap(80);}
    if(f==239)tap(169);
    if(f==261)tap(182);
    if(f==295)tap(194);
    scrub(121,304,340,4./15.,1.);
    if(f==353)tap(185);
    if(f==379)tap(185);
    if(f==403){good&=ui.lessonDesk.topic==3;tap(182);}
    if(f==413)tap(190);
    if(f==426)tap(203);
    if(f==445)tap(197);
    scrub(121,475,518,.64,1.);
    if(f==539)tap(183);
    if(f==552||f==562)tap(186);
    if(f==579){good&=ui.lessonDesk.topic==76&&ui.lessonDesk.paused;tap(182);}
    if(f==589)tap(191);
    if(f==602)tap(203);
    if(f==616)tap(201);
    scrub(121,632,672,.515,1.);
    if(f==693){good&=ui.lessonDesk.topic==100;tap(56);}
    if(f<720)Capture(showFolder/FString::Printf(TEXT("Frame-%04d"),f),L);
    else {actor.restore();Complete();}
    return;
}
