// Included in FResidentScene. One immutable bind mesh and one affine palette
// serve both views. Only the brief construction lettering uses a CPU mesh.
struct FGateVisitor {
    ain::people::saurian::Skin Skin;
    ain::people::saurian::Motion Gait;
    Mesh Letters;
    UProceduralMeshComponent* Body=nullptr;
    UProceduralMeshComponent* Signs=nullptr;
    TStrongObjectPtr<UTexture2D> Matrices;
    TStrongObjectPtr<UMaterialInstanceDynamic> Finish;
    double Last=-1.;
    bool Visible=false;

    struct FPrepared {
        ain::people::saurian::Skin skin;
        FProcMeshSection geometry;
        double expanded=0.;
    };
    TFuture<TUniquePtr<FPrepared>> Pending;
#if WITH_EDITOR
    TStrongObjectPtr<UMaterialInterface> Compiling;
#endif
    void Prepare(){
        // No UObject is touched off the game thread. Overlap validating
        // and unpacking the skin with loading the existing resident cast.
        Pending=Async(EAsyncExecution::ThreadPool,[]()->TUniquePtr<FPrepared>{
            const double start=FPlatformTime::Seconds();
            auto ready=MakeUnique<FPrepared>();
            auto& source=ready->skin;
            if(!FResidentScene::Asset("Saurian",source))return {};
            auto& section=ready->geometry;
            auto& verts=section.ProcVertexBuffer;
            auto& triangles=section.ProcIndexBuffer;
            verts.Reserve(int32(source.points.size()));triangles.Reserve(int32(source.indices.size()));
            for(const auto& p:source.points){
                FProcMeshVertex a;
                a.Position=FieldCM(p.rest(source.unitSize));
                a.Normal=FieldCM(p.normal()).GetSafeNormal();
                const auto axis=FMath::Abs(a.Normal.Z)>.91?FVector::RightVector:FVector::UpVector;
                a.Tangent=FProcMeshTangent(FVector::CrossProduct(axis,a.Normal).GetSafeNormal(),false);
                a.Color=FColor(p.rgb[0],p.rgb[1],p.rgb[2],p.tag&63);
                a.UV0=FVector2D(p.bone[0],p.bone[1]);a.UV1=FVector2D(p.bone[2],p.bone[3]);
                a.UV2=FVector2D(p.weight[0]/65535.,p.weight[1]/65535.);
                a.UV3=FVector2D(p.weight[2]/65535.,p.weight[3]/65535.);
                verts.Add(a);
            }
            for(size_t i=0;i<source.indices.size();i+=3){
                const auto a=source.indices[i],b=source.indices[i+1],c=source.indices[i+2];
                const auto n=FVector::CrossProduct(verts[c].Position-verts[a].Position,verts[b].Position-verts[a].Position);
                const bool flip=FVector::DotProduct(n,verts[a].Normal+verts[b].Normal+verts[c].Normal)<0.;
                triangles.Add(a);triangles.Add(flip?c:b);triangles.Add(flip?b:c);
            }
            // Bounds must include the moving tail and horns in both directions.
            const double reach=source.height*131.;
            section.SectionLocalBox=FBox(FVector(-reach,-reach,-22.),FVector(reach,reach,reach));
            ready->expanded=(FPlatformTime::Seconds()-start)*1.e3;
            return ready;
        });
    }
    bool Open(AActor* stage,UMaterialInterface* ink){
        const double started=FPlatformTime::Seconds();
        auto* master=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Runtime/People/M_Saurian.M_Saurian"));
        if(!master||!ink)return false;
#if WITH_EDITOR
        if(!master->IsComplete()){
            master->CacheShaders(EMaterialShaderPrecompileMode::Background);
            Compiling.Reset(master);
        }
#endif
        auto packet=Pending.Consume();
        if(!packet)return false;
        Skin=MoveTemp(packet->skin);
        Finish.Reset(UMaterialInstanceDynamic::Create(master,stage));
        const int32 count=int32(Skin.rest.size()+Skin.stitches.size());
        Matrices.Reset(UTexture2D::CreateTransient(3,count,PF_A32B32G32R32F));
        if(!Matrices.IsValid()||!Finish.IsValid())return false;
        Matrices->SRGB=false;Matrices->NeverStream=true;Matrices->Filter=TF_Nearest;
        Matrices->AddressX=TA_Clamp;Matrices->AddressY=TA_Clamp;
        Matrices->UpdateResource();
        Finish->SetTextureParameterValue(TEXT("PoseRows"),Matrices.Get());
        Finish->SetScalarParameterValue(TEXT("Crown"),float(Skin.height));
        Body=FieldMesh(stage,Finish.Get());
        Signs=FieldMesh(stage,ink,false);
        Body->SetVisibility(false);Signs->SetVisibility(false);
        Complete(Body,packet->geometry);
        UE_LOG(LogTemp,Display,TEXT("SAO_SAURIAN vertices=%d triangles=%d joints=%d worker_ms=%.2f init_ms=%.2f"),
               int32(Skin.points.size()),int32(Skin.indices.size()/3),count,packet->expanded,
               (FPlatformTime::Seconds()-started)*1.e3);
        return true;
    }
    void Hide(){
        if(!Visible)return;
        Body->SetVisibility(false);Signs->SetVisibility(false);
        Gait={};Last=-1.;Visible=false;
    }
    void UploadPalette(){
        const int32 rows=int32(Gait.palette.size());
        const uint32 pitch=3*sizeof(FLinearColor);
        auto* ptr=static_cast<FLinearColor*>(FMemory::Malloc(rows*pitch));
        auto* out=ptr;
        for(const auto& transform:Gait.palette){
            const auto& r=transform.r;
            *out++=FLinearColor(r.x.x,r.y.x,r.z.x,transform.p.x);
            *out++=FLinearColor(r.x.y,r.y.y,r.z.y,transform.p.y);
            *out++=FLinearColor(r.x.z,r.y.z,r.z.z,transform.p.z);
        }
        Matrices->UpdateTextureRegions(0,1,new FUpdateTextureRegion2D(0,0,0,0,3,rows),
            pitch,sizeof(FLinearColor),reinterpret_cast<uint8*>(ptr),
            [](uint8* bytes,const FUpdateTextureRegion2D* rect){FMemory::Free(bytes);delete rect;});
    }
    double speed(){
#if WITH_EDITOR
        if(Compiling.IsValid()){
            if(!Compiling->IsComplete())return 0.;
            Compiling.Reset();
        }
#endif
        return Body?Skin.stride/Skin.period:0.;
    }
    void Draw(const field::Session& s){
        const auto& visit=s.sim.visitor;
        if(!Body||!visit.side||visit.age<0.||!s.hasTracking){Hide();return;}
        if(Last==s.sim.now)return;
        Last=s.sim.now;Visible=true;
        const auto cue=field::visitor::frame(s.sim);
        const auto foot=field::visitor::foot(visit);
        const auto at=foot+field::Z*(.65*Skin.height);
        const auto air=field::airflow::at(s.sim,at);
        const double rain=field::storm::localRain(s.sim.weather,at);
        const ain::people::saurian::MotionSample pose{{foot,field::axes(ain::pi)},visit.distance,visit.speed/speed()};
        Gait.sample(Skin,pose,visit.age,air,rain);
        Gait.letters(Skin,s.head(),cue,Letters);
        if(!Letters.indices.empty())FResidentScene::Upload(Signs,Letters);
        else Signs->SetVisibility(false);
        if(cue.form<=0.){Body->SetVisibility(false);return;}
        UploadPalette();
        Finish->SetVectorParameterValue(TEXT("AFBuild"),FLinearColor(cue.form,cue.feature,cue.garment,1.));
        Finish->SetScalarParameterValue(TEXT("AFDye"),float(cue.dye));
        Finish->SetScalarParameterValue(TEXT("AFLight"),float(cue.light));
        Finish->SetScalarParameterValue(TEXT("RainOnHide"),float(rain));
        Body->SetWorldLocation(FieldCM(foot));
        Body->SetVisibility(true);
    }
} Visitor;
