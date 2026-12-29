// One AF source for the entire floor. The stone pose never changes. Only
// the joints of the paired, separately mounted primaries move during travel.
struct FWayfinderScene {
    struct Display {
        UProceduralMeshComponent* Stone=nullptr;
        TArray<UProceduralMeshComponent*> Wings;
        int Level=-1;
        double Last=-1.;
        ain::afedit::WingMotion Motion;
        bool Seen=false;
        void Show(bool visible){
            if(Seen==visible)return;
            Seen=visible;
            if(Stone)Stone->SetVisibility(visible);
            for(auto* joint:Wings)joint->SetVisibility(visible);
        }
    };
    std::array<Display,field::waypoint::Count> Placed;
    struct Projection {
        TArray<FProcMeshSection> Parts;
        FVector Root=FVector::ZeroVector;
        int Count=0;
    };
    Projection Models[2];
    bool Ready=false;
    bool Open(){
        ain::afedit::Wayfinder source;
#if AINCRAD_VISIONOS
        std::vector<uint8_t> raw;
        if(!field::readCharacter("Wayfinder",raw) || !source.load(raw.data(),raw.size()))return false;
#else
        TArray<uint8> raw;
        if(!FFileHelper::LoadFileToArray(raw,*(FPaths::ProjectDir()/TEXT("Art/People/Wayfinder.bin"))) ||
           !source.load(raw.GetData(),raw.Num()))return false;
#endif
        for(int l=0;l<2;++l){
            const auto& lod=source.levels[l];auto& model=Models[l];
            model.Count=int(lod.primaryCount);
            model.Root=FVector(lod.socket[1],lod.socket[0],lod.socket[2])*100.;
            model.Parts.SetNum(1+(l==0?2*model.Count:0));
            TArray<int32> remap;
            remap.Reserve(int32(lod.points.size()));
            for(const auto& p:lod.points){
                const int joint=l==0?int(p.joint):0;
                auto& section=model.Parts[joint];
                FProcMeshVertex v;
                v.Position=FVector(p.p[1],p.p[0],p.p[2])*100.;
                if(joint){
                    auto pivot=model.Root;
                    if(joint<=model.Count)pivot.Y=-pivot.Y;
                    v.Position-=pivot;
                }
                v.Normal=FVector(p.normal[1],p.normal[0],p.normal[2]);
                v.Tangent=FProcMeshTangent(FVector::CrossProduct(v.Normal,std::abs(v.Normal.Z)>.9?
                    FVector::RightVector:FVector::UpVector).GetSafeNormal(),false);
                v.Color=FLinearColor::FromSRGBColor(FColor(p.r,p.g,p.b)).ToFColor(false);
                v.Color.A=p.light;
                section.SectionLocalBox+=v.Position;
                remap.Add(section.ProcVertexBuffer.Add(v));
            }
            for(auto i:lod.indices)model.Parts[l==0?int(lod.points[i].joint):0].ProcIndexBuffer.Add(remap[i]);
        }
        Ready=true;
        UE_LOG(LogTemp,Display,TEXT("SAO_WAYFINDER loaded=1 sites=%d feathers=%d"),int(Placed.size()),2*Models[0].Count);
        return true;
    }
    void Tick(FFieldRuntime& L,AActor* stage,UMaterialInterface* stone,double dt){
        if(!Ready)return;
        const auto& s=L.Game;const auto& flight=L.Flight;
        for(int j=0;j<field::waypoint::Count;j++){
            auto& display=Placed[j];
            const auto& site=field::waypoint::sites[j];
            const auto centre=site.statue();
            const double range=ain::length(s.player.foot-centre);
            if(s.mode!=field::Entry::Field){
                display.Motion={};display.Last=-1.;display.Show(false);continue;
            }
            const double extension=display.Motion.update(flight.unfold(j),s.hasTracking?dt:0.);
            if(range>310.){display.Show(false);continue;}
            // Distance selects mesh detail only. Walking up cannot start
            // the animation. Keep all joints until the last feather closes.
            const int level=extension>0. || range<(display.Level==0?68.:56.)?0:1;
            const auto& model=Models[level];
            const FVector base=FieldCM(centre-field::origin)-FVector(0.,0.,8.);
            const auto bearing=FRotationMatrix::MakeFromXZ(FieldCM(field::flat(centre-site.landing)),FVector::UpVector).ToQuat();
            if(!display.Stone)display.Stone=FieldMesh(stage,stone);
            if(display.Level!=level){
                auto* object=display.Stone;
                object->SetWorldLocationAndRotation(base,bearing);
                object->SetProcMeshSection(0,model.Parts[0]);
                if(level==0 && display.Wings.IsEmpty()){
                    for(int i=1;i<model.Parts.Num();i++){
                        auto* plume=FieldMesh(stage,stone);
                        plume->SetProcMeshSection(0,model.Parts[i]);
                        display.Wings.Add(plume);
                    }
                }
                for(auto* plume:display.Wings)plume->SetVisibility(level==0);
                display.Level=level;display.Last=-1.;
            }
            if(!display.Seen){
                display.Show(true);
                if(level==1)for(auto* plume:display.Wings)plume->SetVisibility(false);
            }
            if(level==0 && display.Last!=extension){
                for(int i=0;i<display.Wings.Num();++i){
                    const int side=i>=model.Count?1:-1;
                    auto pivot=model.Root;pivot.Y*=side;
                    const double angle=side*ain::afedit::WingMotion::angle(i%model.Count,model.Count,extension);
                    display.Wings[i]->SetWorldLocationAndRotation(base+bearing.RotateVector(pivot),
                        bearing*FQuat(FVector::ForwardVector,angle));
                }
                display.Last=extension;
            }
        }
    }
};
