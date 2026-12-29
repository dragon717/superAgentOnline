// Development only. Use the actual player, controls, entry sequence and streaming.
if(mode==TEXT("envproof")){
    // Real viewport samples, no film camera, generated frames or time skips.
    dt=1.f/24.f;
    if(n==0){ui.gmTab=3;c.order=field::Order::GM;}
    if(n==2)tap(148);
    if(n==29)tap(156);
    if(n>=39 && n<=59){
        bool ok=false;
        for(int k=0;k<ui.count;k++){
            const auto& rail=ui.panels[k];if(rail.id!=121)continue;
            const double amount=.21875+.47*std::sin(ain::pi*(n-39)/20.);
            auto point=ui.position(121,rail.x+(2.*amount-1.)*rail.rail.half,rail.y+rail.rail.y);
            const auto ray=ain::unit(point-s.head());
            ok=ui.pointerSlider(c,s.head(),ray,n==39,true);
            if(n==59)ui.pointerSlider(c,s.head(),ray,false,false);
        }
        UE_LOG(LogTemp,Display,TEXT("GM_WIND_DRAG n=%d wind=%.3f captured=%d ok=%d"),n,ui.settings.windSpeed,int(ui.pointerOnRail),int(ok));
        good&=ok;
    }
    if(n==67)tap(163);
    if(n==83)tap(159);
    if(n>=4 && n<352)Capture(FString::Printf(TEXT("live-%04d"),n-4),L);
    if(n==352){
        UE_LOG(LogTemp,Display,TEXT("GM_WIND_END prior=%d creek=%d low=%d speed=%.8f"),int(good),int(ui.atCreek),int(ui.onLowBank),ui.settings.windSpeed);
        good&=ui.atCreek&&ui.onLowBank&&ui.settings.windSpeed==3.5;Complete();
    }
    return;
}
if(mode==TEXT("lab")){
    if(n==1){ui.gmTab=3;c.order=field::Order::GM;}
    if(n==5)tap(148);
    if(n==10)Capture(TEXT("lab-hub"),L);
    if(n==11)tap(167);
    if(n==12)good&=ui.settings.poseRate==30. && ui.settings.groundReach==.90 && ui.settings.reducedCloudSampling;
    if(n==13)tap(162);
    if(n==14)good&=ui.settings.leafChroma==1. && ui.settings.rake==.18;
    if(n==15)tap(161);
    if(n==17)good&=ui.settings.leafChroma==.77 && ui.settings.rake==.50;
    const int k=n-21;
    if(k>=0 && k<field::environmentPages*18){
        const int pageIndex=k/18,phase=k%18;
        if(phase==0)tap(149+pageIndex);
        if(phase==4)Capture(FString::Printf(TEXT("lab-%02d"),pageIndex),L);
        if(phase>=5 && phase<10){
            const int cell=121+phase-5;
            bool found=false;
            for(int index=0;index<ui.count;++index){
                const auto& rail=ui.panels[index];if(rail.id!=cell)continue;
                auto q=ui.position(cell,rail.x-.35*rail.rail.half,rail.y+rail.rail.y);
                auto dir=ain::unit(q-s.head());
                const bool moved=ui.pointerSlider(c,s.head(),dir,true,true);
                ui.pointerSlider(c,s.head(),dir,false,false);
                const auto range=ui.range(cell);
                found=moved && std::abs(ui.gmLevel(cell)-.325)<=.001+.51*range.quantum/(range.hi-range.lo);
            }
            good&=found;
            UE_LOG(LogTemp,Display,TEXT("ENV_DRAG page=%d rail=%d ok=%d"),pageIndex,cell,int(found));
        }
        if(phase==11)tap(107);
        if(phase==12)tap(102);
        if(phase==14){
            auto def=field::SpatialSettings{};
            for(int row=0;row<field::worldRows;++row){
                auto m=field::environmentRow(pageIndex,row).range.member;
                good&=std::abs(ui.settings.*m-def.*m)<1.e-5;
            }
        }
        if(phase==16)tap(163);
    }
    if(n==203)tap(159);
    if(n==231){ui.gmTab=field::environmentTab;c.order=field::Order::GM;}
    if(n==237)Capture(TEXT("lab-low"),L);
    if(n==239)tap(160);
    if(n==254){ui.gmTab=field::environmentTab;c.order=field::Order::GM;}
    if(n==257)Capture(TEXT("lab-high"),L);
    if(n==260)tap(81);
    if(n==264)tap(82);
    if(n==272){
        good&=!ui.returnReady && !ui.atCreek && ain::length(s.feet())<.01;
        Complete();
    }
    return;
}
if(mode==TEXT("habitat") || mode==TEXT("climate") || mode==TEXT("canopy") || mode==TEXT("leafdiag")){
    const bool diagnostic=mode==TEXT("leafdiag");
    const bool canopy=mode==TEXT("canopy") || diagnostic;
    const bool pairs=mode==TEXT("climate");
    if(n==1)ui.crossing=canopy?field::Interface::Crossing::HighBank:field::Interface::Crossing::LowBank;
    if(n<107)return;
    if(!L.Creek->Model || !ui.atCreek){good=false;Complete();return;}
    dt=0.f;
    const int age=n-107;
    const int settle=pairs?10:20;
    const int item=age/settle;
    const int total=diagnostic?17:pairs?field::environmentCount*2:10;
    if(item>=total){Complete();return;}
    if(age%settle==0){
        auto& p=ui.settings;p={};
        if(diagnostic){
            auto& flags=GEngine->GameViewport->EngineShowFlags;
            if(!normalFlags.IsSet())normalFlags=flags;
            flags=normalFlags.GetValue();
            switch(item){
                case 1:p.windSpeed=0.;break;
                case 2:flags.SetContactShadows(false);break;
                case 3:flags.SetDynamicShadows(false);break;
                case 4:flags.SetPostProcessing(false);break;
                case 5:flags.SetTemporalAA(false);flags.SetAntiAliasing(false);break;
                case 6:flags.SetGlobalIllumination(false);flags.SetAmbientOcclusion(false);break;
                case 7:flags.SetScreenSpaceReflections(false);break;
                case 8:flags.SetSpecular(false);break;
                case 9:flags.SetSkyLighting(false);break;
                case 10:flags.SetVolumetricFog(false);break;
                case 11:flags.SetLighting(false);break;
                case 12:p.leafNormal=0.;break;
                case 13:p.transmission=0.;break;
                case 14:p.flutter=0.;break;
                case 15:p.branchBend=0.;break;
                default:break;
            }
        }else if(pairs){
            const auto& spec=field::environmentParameters[item/2];
            const bool azimuth=item/2==10;
            spec.range.set(p,azimuth?(item%2?.75:.25):item%2?1.:0.);
            UE_LOG(LogTemp,Display,TEXT("ENV_SAMPLE key=%s x=%.3f"),UTF8_TO_TCHAR(spec.key),p.*(spec.range.member));
        }else{
            if(item==1)field::resetClimate(p,true);
            if(item==2){p.windSpeed=0.;}
            if(item==3){p.windSpeed=15.;p.windBearing=115.;}
            if(item==4){p.windSpeed=15.;p.windBearing=295.;}
            if(item==5){p.leafChroma=1.;p.leafValue=1.;p.transmission=1.;p.canopy=0.;}
            if(item==6){p.keyGain=0.;p.rim=0.;}
            if(item==7){p.occlusion=0.;}
            if(item==8){p.fogDensity=1.45;p.shafts=2.;p.scatterG=.85;p.fogStart=0.;p.volumetric=1.5;}
        }
        ++ui.settingsRevision;
    }
    if(age%settle==settle-1)Capture(FString::Printf(TEXT("%s-%03d"),*mode,item),L);
    return;
}
