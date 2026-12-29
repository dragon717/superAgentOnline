// Mac Development. Exercise the merged GM without touching the active
// user's settings or save slots. The two preference modes run in separate
// editor processes so that the read cannot succeed on cached values alone.
if(mode==TEXT("gmsave") || mode==TEXT("gmread")){
    const bool write=mode==TEXT("gmsave");
    const auto dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/GM"));
    const auto file=FConfigCacheIni::NormalizeConfigIniPath(dir/TEXT("PanelTest.ini"));
    if(n==0){
        IFileManager::Get().MakeDirectory(*dir,true);
        good&=GConfig!=nullptr && file!=GGameUserSettingsIni;
        if(!good){Complete();return;}
        if(!write && !FPaths::FileExists(file)){good=false;Complete();return;}
        FConfigFile empty;
        GConfig->LoadFile(file,&empty);
        if(!write)FWorldLighting::DesktopPrefs(ui.settings,false,file);
        ui.gmTab=3;c.order=field::Order::GM;
    }
    if(n==3)tap(79);
    if(n==5&&write)tap(107);
    if(n==7)tap(148);
    if(n==9)tap(149);
    if(n==11&&write)tap(111);
    if(n==13)tap(163);
    if(n==15)tap(156);
    if(n==17&&write)tap(107);
    if(n==20){
        if(write)FWorldLighting::DesktopPrefs(ui.settings,true,file);
        int keys=0;
        field::eachWorldSetting(ui.settings,[&](const char* name,double value){
            double actual=-100000.;
            if(GConfig->GetDouble(TEXT("Aincrad.WorldLighting"),UTF8_TO_TCHAR(name),actual,file) &&
               std::abs(actual-value)<.00001)++keys;
        });
        good&=keys==field::worldCount+field::environmentCount && std::abs(ui.settings.roughness-.55)<.00001 &&
            std::abs(ui.settings.valueGain-1.05)<.00001 && std::abs(ui.settings.windSpeed-4.)<.00001;
        UE_LOG(LogTemp,Display,TEXT("GM_REOPEN writing=%d keys=%d roughness=%.2f brightness=%.2f wind=%.1f ok=%d"),
           int(write),keys,ui.settings.roughness,ui.settings.valueGain,ui.settings.windSpeed,int(good));
        GConfig->UnloadFile(file);
        Complete();
    }
    return;
}
if(mode==TEXT("gmwindow")){
    if(n==1){ui.gmTab=3;c.order=field::Order::GM;}
    if(n==4)tap(148);
    if(n==7)Capture(TEXT("gm-hub"),L);
    if(n==9)tap(156);
    if(n==13)Capture(TEXT("gm-wind"),L);
    if(n==16)tap(163);
    if(n==19)tap(158);
    if(n==22)Capture(TEXT("gm-budget"),L);
    if(n==24||n==40){
        for(int k=0;k<ui.count;k++){
            const auto& rail=ui.panels[k];if(rail.id!=121)continue;
            const double f=n==24?-1.:1.;
            const auto p=ui.position(121,rail.x+f*rail.rail.half,rail.y+rail.rail.y);
            const auto ray=ain::unit(p-s.head());
            good&=ui.pointerSlider(c,s.head(),ray,true,true);
            ui.pointerSlider(c,s.head(),ray,false,false);
        }
        good&=std::abs(ui.settings.desktopFov-(n==24?60.:105.))<.01;
    }
    if(n==30)Capture(TEXT("gm-60"),L);
    if(n==46)Capture(TEXT("gm-105"),L);
    if(n==49)tap(102);
    if(n==52)tap(132);
    if(n==55)tap(146);
    if(n==58)tap(142);
    if(n==62)Capture(TEXT("gm-hair"),L);
    if(n==64)tap(148);
    if(n==66)tap(149);
    if(n==70)Capture(TEXT("gm-color"),L);
    if(n==73){good&=ui.residents.current().style==ain::portrait::Firm && ui.settings.desktopFov==88.;Complete();}
    return;
}
// Visit each actual world mark. No GM is opened and no model is injected
// by this test. Populate and screen visibility follow ordinary game paths.
if(mode==TEXT("gmpeople")){
    if(n>=8*18){Complete();return;}
    const int slot=n/18;
    const int role=int(ain::people::town::castOrder[slot]);
    const auto mark=ain::people::town::mark(s,slot);
    const double facing=slot==0?1.15:slot==7?-2.433:(slot%2?-1.:1.)*ain::pi*.5;
    const double view=facing+ain::pi+(slot==0?.22:slot==5?-.18:0.);
    const double reach=slot==5?1.46:1.18;
    s.player.foot=field::origin+mark-field::heading(view)*reach;
    s.player.eyeZ=s.player.foot.z+ain::eyeHeight;
    s.player.yaw=view-.29;s.player.pitch=-.20;
    if(n%18==16){
        const bool loaded=L.People.IsValid() && L.People->PortraitLibrary.models[role].ready();
        const bool active=loaded && L.People->Figures[slot+1].Visible;
        const auto* mesh=active?L.People->Figures[slot+1].Meshes[ain::people::Fabric]:nullptr;
        const auto& pose=ain::people::town::dimensions[role];
        const bool finished=loaded && mesh && L.People->ResidentMaterial.IsValid() &&
            mesh->GetMaterial(0)==L.People->ResidentMaterial.Get();
        const bool shown=active && finished && mesh->IsVisible() && !s.gmOpen &&
            !L.People->Figures[slot+1].State.parts[ain::people::Fabric].indices.empty();
        good&=shown;
        UE_LOG(LogTemp,Display,TEXT("RESIDENT_WORLD slot=%d role=%d height=%.3f active=%d mesh=%d material=%d gm=%d ok=%d"),
            slot,role,pose.crownZ,int(active),int(mesh!=nullptr),int(finished),int(s.gmOpen),int(shown));
        Capture(FString::Printf(TEXT("resident-%02d"),role),L);
    }
    return;
}
