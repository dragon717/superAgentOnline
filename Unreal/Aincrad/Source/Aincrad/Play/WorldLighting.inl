// A single instance per UWorld drives both eyes and every streamed region.
// Never use a scaled light or an already-graded camera as the next baseline.
struct FWorldLighting {
    TStrongObjectPtr<UMaterialParameterCollection> Collection;
    TWeakObjectPtr<UMaterialParameterCollectionInstance> Instance;
    UDirectionalLightComponent* Sun=nullptr;
    UDirectionalLightComponent* Rim=nullptr;
    USkyLightComponent* Sky=nullptr;
    UExponentialHeightFogComponent* Fog=nullptr;
    FRotator BaseRotation=FRotator::ZeroRotator;
    FLinearColor BaseColor=FLinearColor::White;
    float BaseRim=1.f,BaseFog=.0036f,SunStrength=1.f,SkyStrength=1.f,Scatter=1.f,Extinction=1.f;
#if !AINCRAD_VISIONOS
    FPostProcessSettings BasePost;
    struct FLocalMist {
        ULocalFogVolumeComponent* component;
        float radial,height,phase;
        bool visible;
    };
    TArray<FLocalMist> Local;
    void BindMist(FFieldRuntime& L){
        if(!L.DreamLight)return;
        auto& sources=L.DreamLight->LocalFogs;
        if(Local.Num()!=sources.Num()){
            Local.Reset();
            for(auto* v:sources)Local.Add(FLocalMist{v,v->RadialFogExtinction,v->HeightFogExtinction,v->FogPhaseG,v->IsVisible()});
        }else for(auto& item:Local){
            item.phase=item.component->FogPhaseG;
            item.visible=item.component->IsVisible();
        }
    }
#endif
    int Mood=-1;
    unsigned Applied=~0u;
    double SaveAfter=-1.;
    FName Feet[10];
    FLinearColor LastFoot[10]{};
    FLinearColor PriorEdge=FLinearColor::Transparent;
    FLinearColor PriorWind=FLinearColor::Transparent;
    FVector2D PriorDirection=FVector2D::ZeroVector;
    field::SpatialSettings Previous;
    static void DesktopPrefs(field::SpatialSettings& settings,bool save,const FString& configPath=GGameUserSettingsIni){
#if !AINCRAD_VISIONOS
        if(!GConfig || configPath.IsEmpty())return;
        const TCHAR* section=TEXT("Aincrad.WorldLighting");
        field::eachWorldSetting(settings,[&](const char* key,double& value){
            const FString name=UTF8_TO_TCHAR(key);
            if(save)GConfig->SetDouble(section,*name,value,configPath);
            else GConfig->GetDouble(section,*name,value,configPath);
        });
        if(save)GConfig->SetBool(section,TEXT("ReducedCloudSampling"),settings.reducedCloudSampling,configPath);
        else GConfig->GetBool(section,TEXT("ReducedCloudSampling"),settings.reducedCloudSampling,configPath);
        settings.clamp();
        if(save)GConfig->Flush(false,configPath);
#endif
    }
    TStrongObjectPtr<UMaterialParameterCollection> PaneCollection;
    TWeakObjectPtr<UMaterialParameterCollectionInstance> Panes;
    FName PaneNames[14];
    FLinearColor PaneLast[14]{};
    void PaneLighting(FFieldRuntime& L,float strength){
        auto* instance=Panes.Get();
        if(!instance)return;
        const auto& ui=L.UI;
        const bool entered=L.Game.mode==field::Entry::Field;
        const auto light=-Sun->GetForwardVector();
        const auto tint=Sun->GetLightColor();
        FLinearColor values[14]{};
        int slots=0;
        auto pane=[&](const field::Pose& face,double radius,double width,double height){
            if(slots==4)return;
            auto* row=values+2+3*slots++;
            // The receiver uses UE axes in metres; the pane and hit test use
            // east/north/up in metres. A zero width disables an unused slot.
            row[0]=FLinearColor(face.p.y,face.p.x,face.p.z,radius);
            row[1]=FLinearColor(face.r.x.y,face.r.x.x,face.r.x.z,width*.5);
            row[2]=FLinearColor(face.r.z.y,face.r.z.x,face.r.z.z,height*.5);
        };
        if(entered){
            for(int i=0;i<ui.count;++i){
                const auto& tile=ui.panels[i];
                if(!field::ArmWindows::shell(tile.id))continue;
                const double angle=(tile.x-800.)/(tile.density()*tile.cylinder);
                pane({ui.position(tile.id,tile.x,tile.y,tile.lift),ui.frameFor(tile.id).r.combine(field::axes(angle))},
                     tile.cylinder,tile.w/tile.density(),tile.h/tile.density());
            }
#if AINCRAD_VISIONOS
            const auto& orbit=L.Vision.Controls.orbit;
            if(orbit.initialized && L.Vision.Hands.Mesh && L.Vision.Hands.Mesh->IsVisible())
                pane(orbit.diagnostic,orbit.range,orbit.width,orbit.height);
#endif
            // Only independent book surfaces cast shadows. Labels on the same
            // host and the tracking target around its handle add no coverage.
            if(ui.page!=field::Page::Hidden){
                for(int i=0;i<ui.count && slots<4;++i){
                    auto tile=ui.display(ui.panels[i]);
                    if(field::ArmWindows::layer(tile.id)!=field::ArmWindows::Book ||
                       tile.opacity<.7 || tile.w<110. || tile.h<48.)continue;
                    const double r=ui.radiusFor(field::ArmWindows::Book);
                    const double a=r>0.?(tile.x-800.)/(tile.density()*r):0.;
                    pane({ui.position(tile.id,tile.x,tile.y),ui.plane.r.combine(field::axes(a))},
                         r>0.?r:12.,tile.w/tile.density(),tile.h/tile.density());
                }
            }
        }
        const float amount=entered?FMath::Clamp(strength,0.f,1.5f):0.f;
        values[0]=FLinearColor(light.X,light.Y,light.Z,slots?amount*ui.settings.occlusion:0.);
        values[1]=FLinearColor(tint.R,tint.G,tint.B,amount);
        for(int i=0;i<14;++i)if(!values[i].Equals(PaneLast[i],.0001f)){
            instance->SetVectorParameterValue(PaneNames[i],values[i]);
            PaneLast[i]=values[i];
        }
    }
    void Start(AActor* Stage,UDirectionalLightComponent* key,USkyLightComponent* fill){
        Sun=key;Sky=fill;
        PaneCollection.Reset(LoadObject<UMaterialParameterCollection>(nullptr,
            TEXT("/Game/Runtime/FieldLight/MPC_Panes.MPC_Panes")));
        if(PaneCollection)Panes=Stage->GetWorld()->GetParameterCollectionInstance(PaneCollection.Get());
        PaneNames[0]=TEXT("PaneSun");PaneNames[1]=TEXT("PaneLight");
        for(int i=0;i<4;++i){
            PaneNames[2+i*3]=*FString::Printf(TEXT("Pane%dCenter"),i);
            PaneNames[3+i*3]=*FString::Printf(TEXT("Pane%dRight"),i);
            PaneNames[4+i*3]=*FString::Printf(TEXT("Pane%dUp"),i);
        }
        Collection.Reset(LoadObject<UMaterialParameterCollection>(nullptr,
            TEXT("/Game/Runtime/FieldLight/MPC_FirstFloor.MPC_FirstFloor")));
        if(Collection)Instance=Stage->GetWorld()->GetParameterCollectionInstance(Collection.Get());
        if(!Instance.IsValid())UE_LOG(LogTemp,Error,TEXT("SAO_FIELD_LIGHT missing MPC_FirstFloor"));
        for(int i=0;i<10;i++)Feet[i]=*FString::Printf(TEXT("FieldContact%d"),i);
    }
    void Set(FName key,FLinearColor value){
        if(auto* inst=Instance.Get()){
            if(!inst->SetVectorParameterValue(key,value))
                UE_LOG(LogTemp,Error,TEXT("SAO_FIELD_LIGHT unknown vector %s"),*key.ToString());
        }
    }
    void Foot(int i,ain::V location,double radius){
        const FLinearColor value=radius>0.?FLinearColor(location.y,location.x,location.z,radius):
            FLinearColor(0.,0.,-900.,0.);
        if(LastFoot[i].Equals(value,.0001f))return;
        LastFoot[i]=value;Set(Feet[i],value);
    }
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
    struct FRange { UHierarchicalInstancedStaticMeshComponent* Mesh;int32 Start,End;bool Tree,Feathered; };
    TArray<FRange> Ranges;
#endif
    void Foliage(FFieldRuntime& L,const field::SpatialSettings& p,bool first){
        if(!L.Dressing)return;
        auto& d=*L.Dressing;
        const bool range=first || Previous.leafReach!=p.leafReach || Previous.groundReach!=p.groundReach;
        const bool wind=first || Previous.windReach!=p.windReach || (Previous.windSpeed==0.)!=(p.windSpeed==0.);
        if(!range && !wind)return;
        d.TreeRange=p.leafReach;d.GroundRange=p.groundReach;
        d.LimitedRange=p.leafReach!=1. || p.groundReach!=1.;
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
        if(Ranges.IsEmpty()){
            auto remember=[&](UHierarchicalInstancedStaticMeshComponent* mesh,bool tree,bool feathered=false){
                if(!mesh)return;
                int32 start=0,end=0;mesh->GetCullDistances(start,end);
                if(end<=0){end=tree?74000:16500;start=end*9/10;}
                Ranges.Add(FRange{mesh,start,end,tree,feathered});
            };
            for(int i=0;i<d.kR8SpeciesCount;++i){
                const bool tree=L.Reel || i!=d.R8SlotForSpecies(ain::plants::UnderstoryShrub);
                remember(d.R8Trees[i].Trunk,tree);remember(d.R8Trees[i].Leaves,tree);
            }
            for(int i=0;i<d.kR9GroundCount-1;++i)remember(d.R9Ground[i].Mesh,false,d.R9Ground[i].fadeEndCm>0);
        }
        for(auto& entry:Ranges){
            const double gain=entry.Tree?p.leafReach:p.groundReach;
            const int32 end=int32(entry.End*gain);
            if(range){
                entry.Mesh->SetCullDistances(int32(entry.Start*gain),end);
                // Keep every tree in range. Reduce the mesh only when the
                // projected crown is small, before touching the draw distance.
                if(entry.Tree && !L.Reel)entry.Mesh->SetLODDistanceScale(.65f*float(gain));
            }
            if(wind || (range && entry.Feathered)){
                // Wind may stop before grass tapers out. Its root must still
                // collapse smoothly instead of popping back at zero wind.
                const int32 bend=p.windSpeed>0.?int32(p.windReach*100.):1;
                entry.Mesh->SetWorldPositionOffsetDisableDistance(entry.Feathered?FMath::Max(bend,end):bend);
            }
        }
#endif
    }
    void Surface(const field::SpatialSettings& p){
        const double hue=p.hueShift*ain::pi/180.,leaf=p.leafHue*ain::pi/180.;
        Set(TEXT("FieldFinish"),FLinearColor(p.roughness,p.fresnel,p.ambient,p.scatter));
        Set(TEXT("FieldColor"),FLinearColor(std::cos(hue),std::sin(hue),p.diffuseGain,p.bounceGain));
        Set(TEXT("FieldCanopy"),FLinearColor(std::cos(leaf),std::sin(leaf),p.leafChroma,p.leafValue));
        Set(TEXT("FieldLeaf"),FLinearColor(p.canopy,p.leafVar,p.transmission,p.thicknessMap));
        Set(TEXT("FieldBlade"),FLinearColor(p.leafBack,p.leafRough,p.leafNormal,1.));
        Set(TEXT("FieldGust"),FLinearColor(p.gust,2.*ain::pi/p.gustPeriod,p.shelter,p.windReach));
        Set(TEXT("FieldMotion"),FLinearColor(p.branchBend,p.flutter,p.grassBend,p.reedBend));
        Set(TEXT("FieldAir"),FLinearColor(.50,.70,.87,p.air));
        Set(TEXT("FieldLdr"),FLinearColor(p.saturation,p.valueGain,p.contrast,std::exp2(p.exposure)));
        Set(TEXT("FieldFilm"),FLinearColor(p.filmToe,p.filmSlope,p.filmShoulder,p.localContrast));
        Set(TEXT("FieldSky"),FLinearColor((p.whiteK-6500.)/3000.,p.bounceGain,p.cloudShade,p.sunAngle));
        Set(TEXT("FieldMist"),FLinearColor(p.fogDensity,p.fogStart,p.volumetric,p.shafts));
        Set(TEXT("FieldPhase"),FLinearColor(p.scatterG,p.fogReach,p.aoRadius/140.,field::environment::skyFactor(p)));
    }
    void Atmosphere(const field::SpatialSettings& p,UCameraComponent* Eyes,bool fresh){
        auto a=BaseRotation;a.Yaw+=p.azimuth;
        a.Pitch=FMath::Lerp(BaseRotation.Pitch,-5.,p.rake);
        Sun->SetWorldRotation(a);
        Sun->SetLightColor(BaseColor);
        Sun->SetShadowAmount(float(p.occlusion));
        Sun->SetCastShadows(p.occlusion>.0001);
        Sun->SetIndirectLightingIntensity(float(p.bounceGain));
        Sun->SetLightSourceAngle(float(p.sunAngle));
        const auto light=-Sun->GetForwardVector();
        Set(TEXT("FieldSun"),FLinearColor(light.X,light.Y,light.Z,p.occlusion));
        Sky->SetIntensity(SkyStrength*float(field::environment::skyFactor(p)));
        Sky->SetIndirectLightingIntensity(float(p.bounceGain));
#if AINCRAD_VISIONOS
        // Forward LDR has no screen-space contact/volume pass. The material
        // path uses receiver footprints and depth-bounded aerial scattering.
        Sun->SetDynamicShadowDistanceMovableLight(float(p.shadowReach*100.));
        Sun->SetShadowSourceAngleFactor(float(p.sunAngle/1.1));
        (void)Eyes;(void)fresh;
#else
        Sun->SetDynamicShadowDistanceMovableLight(float(p.shadowReach*100.));
        if(fresh || Previous.contact!=p.contact || Previous.cloudShade!=p.cloudShade){
            Sun->ContactShadowLengthInWS=true;
            Sun->ContactShadowLength=p.contact>0.?6.f+float(p.contact)*58.f:0.f;
            Sun->ContactShadowCastingIntensity=float(p.contact);
            Sun->ContactShadowNonCastingIntensity=0.f;
            Sun->CloudShadowStrength=float(p.cloudShade);
            Sun->CloudShadowOnSurfaceStrength=float(p.cloudShade);
            Sun->MarkRenderStateDirty();
        }
        if(Rim)Rim->SetIntensity(BaseRim*float(p.rim));
        // Shafts come from shadowed volume integration. No full-screen streaks.
        const bool mist=p.volumetric>.0001 && p.fogDensity>.0001 && p.air>.0001;
        const bool beams=mist && p.shafts>.0001 && p.occlusion>.0001;
        Sun->SetCastVolumetricShadow(beams);
        Sun->SetVolumetricScatteringIntensity(beams?Scatter*float(p.shafts):0.f);
        Sun->SetEnableLightShaftOcclusion(beams);
        Sun->SetEnableLightShaftBloom(beams);
        Sun->SetBloomScale(beams?.15f*float(p.shafts):0.f);
        if(Fog){
            Fog->SetFogDensity(BaseFog*float(p.air*p.air*p.fogDensity));
            Fog->SetStartDistance(float(100.*p.fogStart));
            Fog->SetVolumetricFog(mist);
            Fog->SetVolumetricFogDistance(float(p.fogReach*100.));
            Fog->SetVolumetricFogExtinctionScale(float(Extinction*p.volumetric));
            Fog->SetVolumetricFogScatteringDistribution(float(p.scatterG));
            Fog->SetVisibility(p.air>.0001 && p.fogDensity>.0001);
        }
        if(fresh || Previous.volumetric!=p.volumetric || Previous.fogDensity!=p.fogDensity ||
           Previous.scatterG!=p.scatterG || (Previous.air==0.)!=(p.air==0.)){
            const float density=float(p.volumetric*p.fogDensity);
            for(const auto& volume:Local){
                auto* v=volume.component;
                v->SetVisibility(mist && volume.visible);
                v->SetFogPhaseG(FMath::Clamp(volume.phase+float(p.scatterG-.64),0.f,.93f));
                v->SetRadialFogExtinction(volume.radial*density);
                v->SetHeightFogExtinction(volume.height*density);
            }
        }
        Eyes->SetFieldOfView(float(p.desktopFov));
        FPostProcessSettings& post=Eyes->PostProcessSettings;
        post.bOverride_AmbientOcclusionIntensity=true;
        post.AmbientOcclusionIntensity=float(p.ambient*.48);
        post.bOverride_AmbientOcclusionRadius=true;post.AmbientOcclusionRadius=float(p.aoRadius);
        post.bOverride_AmbientOcclusionRadiusInWS=true;post.AmbientOcclusionRadiusInWS=true;
        post.bOverride_IndirectLightingIntensity=true;post.IndirectLightingIntensity=float(p.bounceGain);
        post.bOverride_ColorSaturation=post.bOverride_ColorContrast=post.bOverride_ColorGain=true;
        post.ColorSaturation=BasePost.ColorSaturation;post.ColorSaturation.W*=p.saturation;
        post.ColorContrast=BasePost.ColorContrast;post.ColorContrast.W*=p.contrast;
        post.ColorGain=BasePost.ColorGain;post.ColorGain.W*=p.valueGain;
        post.bOverride_WhiteTemp=true;post.WhiteTemp=float(p.whiteK);
        post.bOverride_AutoExposureBias=true;post.AutoExposureBias=BasePost.AutoExposureBias+float(p.exposure);
        post.bOverride_FilmToe=post.bOverride_FilmSlope=post.bOverride_FilmShoulder=true;
        post.FilmToe=float(p.filmToe);post.FilmSlope=float(p.filmSlope);post.FilmShoulder=float(p.filmShoulder);
        post.bOverride_LocalExposureDetailStrength=true;
        post.LocalExposureDetailStrength=BasePost.LocalExposureDetailStrength*float(p.localContrast);
        post.bOverride_LocalExposureHighlightContrastScale=post.bOverride_LocalExposureShadowContrastScale=true;
        post.LocalExposureHighlightContrastScale=FMath::Clamp(float(1.-(1.-BasePost.LocalExposureHighlightContrastScale)*p.localContrast),.25f,1.f);
        post.LocalExposureShadowContrastScale=FMath::Clamp(float(1.-(1.-BasePost.LocalExposureShadowContrastScale)*p.localContrast),.25f,1.f);
        Eyes->PostProcessBlendWeight=1.f;
#endif
    }
    void Apply(FFieldRuntime& L,UCameraComponent* Eyes){
        auto& ui=L.UI;const auto& p=ui.settings;const auto& game=L.Game;
        int current=0;
#if !AINCRAD_VISIONOS
        if(L.DreamLight){
            current=int(L.DreamLight->CurrentMood);
            Rim=L.DreamLight->RimSun;Fog=L.DreamLight->FogComp;
        }
#endif
        const bool changed=current!=Mood;
        if(changed){
            Mood=current;BaseRotation=Sun->GetComponentRotation();
            BaseColor=Sun->GetLightColor();SunStrength=Sun->Intensity;SkyStrength=Sky->Intensity;
            Scatter=Sun->VolumetricScatteringIntensity;
            if(Rim)BaseRim=Rim->Intensity;
#if !AINCRAD_VISIONOS
            BasePost=Eyes->PostProcessSettings;BindMist(L);
            if(Fog){BaseFog=Fog->FogDensity;Extinction=Fog->VolumetricFogExtinctionScale;}
#endif
        }
        if(changed || Applied!=ui.settingsRevision){
            const bool edited=Applied!=~0u && Applied!=ui.settingsRevision;
            Applied=ui.settingsRevision;
            Surface(p);Foliage(L,p,changed);Atmosphere(p,Eyes,changed);
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
            // Reels keep their own authoring settings. Both live presets
            // retain the per-sample atmospheric transmission and cloud shadows.
            if(!L.Reel && L.DreamLight && L.DreamLight->CloudComp &&
               (changed || Previous.reducedCloudSampling!=p.reducedCloudSampling)){
                L.DreamLight->CloudComp->SetViewSampleCountScale(p.reducedCloudSampling?.60f:1.f);
                L.DreamLight->CloudComp->SetShadowViewSampleCountScale(p.reducedCloudSampling?.50f:.8f);
            }
#endif
            Previous=p;
#if !AINCRAD_VISIONOS
            if(edited && !FParse::Param(FCommandLine::Get(),TEXT("FieldProof")))SaveAfter=game.elapsed+.45;
#else
            (void)edited;
#endif
        }
        const float weather=float(1.-.74*game.sim.weather.shade());
        double eclipse=game.activeWell().eclipse();
        for(const auto& well:game.sim.wells)eclipse=std::max(eclipse,well.eclipse());
        const float key=float(field::environment::keyFactor(p))*weather*float(1.-.79*eclipse);
        const float target=SunStrength*key;
        PaneLighting(L,key);
        if(!FMath::IsNearlyEqual(Sun->Intensity,target,.002f))Sun->SetIntensity(target);
        const FLinearColor edge(p.rim,p.contact,key,0.f);
        if(!PriorEdge.Equals(edge,.0001f)){Set(TEXT("FieldEdge"),edge);PriorEdge=edge;}
        const auto wind=field::environment::sample(p,game.sim,game.feet());
        const FLinearColor motion(wind.direction.y,wind.direction.x,wind.speed,wind.phase);
        if(!PriorWind.Equals(motion,.00001f)){Set(TEXT("FieldWind"),motion);PriorWind=motion;}
        const FVector2D direction(wind.direction.y,wind.direction.x);
        if(L.Dressing && L.Dressing->Firefly && !direction.Equals(PriorDirection,.002)){
            L.Dressing->Firefly->SetVectorParameterValue(TEXT("WindDir"),FLinearColor(direction.X,direction.Y,0,0));
            PriorDirection=direction;
        }
        Foot(0,game.feet(),game.canPlay()?.32:0.);
        const auto& boar=game.sim.boar;
        Foot(1,boar.p,game.canPlay() && ain::length(game.feet()-boar.p)<75.?.72:0.);
        ui.timing.sample(FPlatformTime::Seconds(),FPlatformTime::ToMilliseconds(GGameThreadTime),
            FPlatformTime::ToMilliseconds(GRenderThreadTime),FPlatformTime::ToMilliseconds(GRHIThreadTime),
            FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
        if(SaveAfter>=0. && game.elapsed>=SaveAfter)Flush(ui);
    }
    void Flush(field::Interface& ui){
        if(SaveAfter>=0.)DesktopPrefs(ui.settings,true);
        SaveAfter=-1.;
    }
};
