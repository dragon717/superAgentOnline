// Mac Development only, under -FieldProof. The continuous pass keeps
// the simulation and streaming live. Diagnostic passes freeze both.
if(mode==TEXT("creekcost") || mode==TEXT("cloudcost") || mode==TEXT("creeklong") || mode==TEXT("treeline") || mode==TEXT("treecost")){
    const bool trees=mode==TEXT("treecost");
    const bool live=mode==TEXT("creeklong"),cloud=mode==TEXT("cloudcost"),views=mode==TEXT("treeline");
    if(live)dt=1.f/30.f;
    if(n==1 && FParse::Param(FCommandLine::Get(),TEXT("LightBudget"))){
        field::lighterEnvironment(ui.settings);++ui.settingsRevision;
    }
    // First request prepares the pose. Actual travel stays on tick 2.
    if(n==1)ui.crossing=FParse::Param(FCommandLine::Get(),TEXT("HighBank"))?
        field::Interface::Crossing::HighBank:field::Interface::Crossing::LowBank;
    if(n<(live?92:107))return;
    if(!L.Floor || !L.Dressing || !L.Creek->Model || !L.DreamLight || !L.DreamLight->CloudComp || !ui.atCreek){good=false;Complete();return;}
    auto measure=[&](int step,int settle,int count,const TCHAR* name){
        if(!step)for(auto& data:timing)data.Reset();
        const double now=FPlatformTime::Seconds();
        if(step>=settle){
            timing[0].Add((now-last)*1000.);
            timing[1].Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
            timing[2].Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
            timing[3].Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
        }
        last=now;
        if(step==settle+count-1){
            for(auto& data:timing)data.Sort();
            const int i=(count-1)/2;
            UE_LOG(LogTemp,Display,TEXT("CREEK_COST test=%s frames=%d median=%.3f game=%.3f render=%.3f gpu=%.3f p95=%.3f trees=%d cover=%d pending=%d"),
                name,count,timing[0][i],timing[1][i],timing[2][i],timing[3][i],timing[0][(95*count+99)/100-1],
                L.Dressing->R8TotalInstances,L.Dressing->R9GroundTotalInstances,int(L.Dressing->Pending.size()));
        }
    };
    if(live){
        const int age=n-92,block=age/121;
        measure(age%121,1,120,*FString::Printf(TEXT("live-%d"),block));
        if(age==121*10-1){good&=L.Floor->Stream.viewReady();Complete();}
        return;
    }
    dt=0.f;
    const int start=(trees || views || FParse::Param(FCommandLine::Get(),TEXT("LateStream")))?707:107;
    if(n<start){
        if((n-107)%100==0)
            UE_LOG(LogTemp,Display,TEXT("CREEK_LOAD n=%d trees=%d cover=%d pending=%d tiles=%d"),n,
                L.Dressing->R8TotalInstances,L.Dressing->R9GroundTotalInstances,int(L.Dressing->Pending.size()),L.Floor->Tiles.Num());
        if(views && (n==107 || n==307))Capture(FString::Printf(TEXT("arrival-%d"),n),L);
        return;
    }
    // Stop streaming too. A frozen combat pose alone still admits distant
    // patches, so the last pass would otherwise draw more than the first.
    L.Floor->Next=s.elapsed+100.;
    if(n==start)UE_LOG(LogTemp,Display,TEXT("CREEK_LOCK trees=%d cover=%d pages=%d"),L.Dressing->R8TotalInstances,L.Dressing->R9GroundTotalInstances,L.Floor->Tiles.Num());
    if(views){
        if(n==start)initialBankAim={s.player.yaw,s.player.pitch};
        // Rotate in place in both runs. No independent scaling or widening the lens.
        const int view=(n-start)/22,frameInView=(n-start)%22;
        if(view>=10){Complete();return;}
        if(view>=5){
            if(!frameInView){
                s.player.yaw=initialBankAim.X+ain::pi;s.player.pitch=.018;
                auto& p=ui.settings;
                if(view==5)p.windSpeed=0.;
                if(view==6){p.windSpeed=15.;p.windBearing=115.;}
                if(view==7)p.windBearing=295.;
                if(view==8){p.windSpeed=0.;field::lighterEnvironment(p);}
                if(view==9)field::resetClimate(p,false);
                ++ui.settingsRevision;
            }
            if(frameInView==20){
                const auto& p=ui.settings;
                const auto* sky=L.DreamLight->CloudComp;
                const bool reduced=view==8;
                if(view>=8){
                    good&=std::abs(sky->ViewSampleCountScale-(reduced?.6f:1.f))<.001f;
                    good&=std::abs(sky->ShadowViewSampleCountScale-(reduced?.5f:.8f))<.001f;
                }
                UE_LOG(LogTemp,Display,TEXT("CREEK_WIND pass=%d wind=%.2f bearing=%.1f cloud=%.2f cloudshadow=%.2f trees=%d cover=%d ok=%d"),
                    view,p.windSpeed,p.windBearing,sky->ViewSampleCountScale,sky->ShadowViewSampleCountScale,
                    L.Dressing->R8TotalInstances,L.Dressing->R9GroundTotalInstances,int(good));
                Capture(FString::Printf(TEXT("wind-%d"),view),L);
            }
            return;
        }
        if(!frameInView && view){
            s.player.yaw=initialBankAim.X+(view%4)*ain::pi*.5;
            s.player.pitch=view==4?initialBankAim.Y:.018;
        }
        if(frameInView==20){
            if(view==4)good&=std::abs(s.player.pitch-initialBankAim.Y)<1.e-4 && std::abs(s.player.yaw-initialBankAim.X)<1.e-4;
            UE_LOG(LogTemp,Display,TEXT("CREEK_VIEW view=%d yaw=%.5f pitch=%.5f"),view,s.player.yaw,s.player.pitch);
            Capture(FString::Printf(TEXT("bank-%d"),view),L);
        }
        return;
    }
    const int settle=(cloud || trees)?22:14,count=40;
    const int pass=(n-start)/(settle+count),step=(n-start)%(settle+count);
    if(trees){
        constexpr float scales[]={1.f,.8f,.65f,.5f,.4f,1.f};
        if(pass>=int(UE_ARRAY_COUNT(scales))){Complete();return;}
        if(!step)for(auto& pair:L.Dressing->R8Trees){
            if(pair.Trunk)pair.Trunk->SetLODDistanceScale(scales[pass]);
            if(pair.Leaves)pair.Leaves->SetLODDistanceScale(scales[pass]);
        }
        const auto label=FString::Printf(TEXT("trees-%d"),pass);
        if(step==12)Capture(label,L);
        measure(step,settle,count,*label);
        return;
    }
    if(cloud){
        constexpr float profile[][2]={{3,1.6},{1.,.8},{.6,.5},{3,1.6}};
        if(pass>=int(UE_ARRAY_COUNT(profile))){Complete();return;}
        if(!step){
            auto* sky=L.DreamLight->CloudComp;
            sky->SetViewSampleCountScale(profile[pass][0]);
            sky->SetShadowViewSampleCountScale(profile[pass][1]);
        }
        const auto label=FString::Printf(TEXT("sky-%d"),pass);
        if(step==10)Capture(label,L);
        measure(step,settle,count,*label);
        return;
    }
    static const TCHAR* names[]={TEXT("reference"),TEXT("no_shadows"),TEXT("no_cloud"),TEXT("no_volume"),
        TEXT("no_trees"),TEXT("no_groundcover"),TEXT("no_giants"),TEXT("no_post"),
        TEXT("no_reflections"),TEXT("no_ao"),TEXT("no_cloud_shadow"),TEXT("restore")};
    if(pass>=int(UE_ARRAY_COUNT(names))){Complete();return;}
    if(step==0){
        auto& flags=GEngine->GameViewport->EngineShowFlags;
        if(!normalFlags.IsSet())normalFlags=flags;
        flags=normalFlags.GetValue();
        if(pass==1)flags.SetDynamicShadows(false);
        if(pass==3)flags.SetVolumetricFog(false);
        if(pass==7)flags.SetPostProcessing(false);
        if(pass==8)flags.SetScreenSpaceReflections(false);
        if(pass==9)flags.SetAmbientOcclusion(false);
        if(pass==2 || pass==3)L.DreamLight->CloudComp->SetVisibility(pass!=2);
        if(pass==10 || pass==11){
            L.DreamLight->KeyLight->bCastCloudShadows=pass!=10;
            L.DreamLight->KeyLight->MarkRenderStateDirty();
        }
        if(pass==4 || pass==5)for(auto& pair:L.Dressing->R8Trees){
            if(pair.Trunk)pair.Trunk->SetVisibility(pass!=4);
            if(pair.Leaves)pair.Leaves->SetVisibility(pass!=4);
        }
        if(pass==5 || pass==6)for(int k=0;k<5;k++)
            if(auto* ground=L.Dressing->R9Ground[k].Mesh)ground->SetVisibility(pass!=5);
        if(pass==6 || pass==7)for(auto& beast:L.Creek->Giants)beast.show(pass!=6);
        if(pass==0 || pass==11)
            Capture(pass==0?TEXT("cost-reference"):TEXT("cost-restored"),L);
    }
    measure(step,settle,count,names[pass]);
    return;
}
