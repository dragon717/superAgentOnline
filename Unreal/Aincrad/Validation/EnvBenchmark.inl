// Ordinary player path, same sample and resolution in the baseline and the new build.
// Keep the timer samples separate from screenshots, which force a readback.
if(mode==TEXT("envbench")){
    dt=1.f/30.f;
    if(n==1 && FParse::Param(FCommandLine::Get(),TEXT("LightBudget"))){
        field::lighterEnvironment(ui.settings);++ui.settingsRevision;
    }
    if(n==2){
        // Compare the first stream update without counting screenshot readbacks.
        ui.crossing=field::Interface::Crossing::Travel;
        last=FPlatformTime::Seconds();
    }
    if(n>=3 && n<=8){
        const double t=FPlatformTime::Seconds();
        UE_LOG(LogTemp,Display,TEXT("ENV_ARRIVAL frame=%d interval_ms=%.3f game_ms=%.3f gpu_ms=%.3f"),n-3,
            (t-last)*1000.,FPlatformTime::ToMilliseconds(GGameThreadTime),FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
        last=t;
    }
    if(n==3 && L.Floor && FParse::Param(FCommandLine::Get(),TEXT("DeferredBank")))L.Floor->atBank=true;
    if(n==4){
        const auto bank=tide::site+ain::V{16.,-10.,4.079};
        good&=ui.atCreek && ain::length(s.player.foot-bank)<.005;
    }
    if(n==56)Capture(TEXT("benchmark-eye"),L);
    if(n>=92 && n<=332){
        double now=FPlatformTime::Seconds();
        if(n!=92){
            timing[0].Add(1000.*(now-last));
            timing[1].Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
            timing[2].Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
            timing[3].Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
        }
        last=now;
    }
    if(n==332){
        for(int i=0;i<4;i++){
            auto& v=timing[i];v.Sort();
            UE_LOG(LogTemp,Display,TEXT("ENV_BENCH metric=%d samples=%d p50=%.3f p95=%.3f max=%.3f"),i,v.Num(),v[119],v[227],v.Last());
        }
        good&=ui.atCreek && L.Creek->Model && L.Floor && L.Floor->Stream.viewReady();
        Complete();
    }
    return;
}
