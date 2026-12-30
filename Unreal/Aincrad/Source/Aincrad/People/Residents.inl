// Included in FieldPawn.cpp after the shared procedural mesh helpers.
// Characters keep smooth normals and UVs, independent from the environment.
struct FResidentScene {
    using Mesh=ain::people::Mesh;
    using Person=ain::people::Person;
    struct Figure {
        UProceduralMeshComponent* Meshes[ain::people::PartCount]{};
        double Next=-1,LastDeath=-1.;
        ain::people::rebuild::Route Entrance;
        bool Visible=false,Buffeted=false;
        Person State;
        int Variant=-1;
        void Hide(){
            if(!Visible)return;
            for(auto* Part:Meshes)if(Part)Part->SetVisibility(false);
            Visible=false;Buffeted=false;
        }
    };
    ain::people::Cast Cast;
    ain::people::Traveler Player;
    int LoadedRole=-1;
    ain::people::town::ResidentHeads PortraitLibrary;
    ain::people::rebuild::FormLibrary Forms;
    template<class T>static bool Asset(const char* name,T& asset){
#if AINCRAD_VISIONOS
        std::vector<uint8_t> data;
        return field::readCharacter(name,data) && asset.load(data.data(),data.size());
#else
        TArray<uint8> data;
        FString file=FPaths::Combine(FPaths::ProjectDir(),TEXT("Art/People"),FString(UTF8_TO_TCHAR(name))+TEXT(".bin"));
        return FFileHelper::LoadFileToArray(data,*file) && asset.load(data.GetData(),data.Num());
#endif
    }
    bool OpenPlayer(int role){
        if(LoadedRole==role)return true;
        if(role<0 || role>1)return false;
        const char* name=role?"Traveler1":"Traveler0";
        const bool loaded=Asset(name,Player);
        LoadedRole=(loaded && int(Player.info.role)==role)?role:-1;
        UE_LOG(LogTemp,Display,TEXT("SAO_PLAYER loaded=%d vertices=%d motions=%d"),LoadedRole,
            int(Player.points.size()),LoadedRole<0?0:int(Player.bank.clips()));
        return LoadedRole==role;
    }
    TStrongObjectPtr<UMaterialInterface> Materials[4];
    AActor* Scene=nullptr;
    TStrongObjectPtr<UMaterialInterface> Finish;
    TStrongObjectPtr<UMaterialInterface> ResidentMaterial;
    std::array<Figure,9> Figures;
    bool Open(AActor* Actor){
        Scene=Actor;
        Visitor.Prepare();
        Finish.Reset(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Runtime/FieldLight/M_Land.M_Land")));
        auto read=[](const char* name,auto& asset){return FResidentScene::Asset(name,asset);};
        if(!Cast.load(read))return false;
        ResidentMaterial.Reset(LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Runtime/People/M_ResidentField.M_ResidentField")));
        // In editor games the material is demand-compiled. Request the
        // resource once on load; no blocking checks belong in Populate.
#if WITH_EDITOR
        if(ResidentMaterial.IsValid()){
            auto* mat=ResidentMaterial.Get();
            const bool wasReady=mat->IsComplete();
            if(!wasReady)mat->EnsureIsComplete();
            UE_LOG(LogTemp,Display,TEXT("RESIDENT_MATERIAL path=%s cached=%d compiled=%d"),
                *mat->GetPathName(),int(wasReady),int(mat->IsComplete()));
        }
#endif
        const bool heads=Asset("ResidentHeads",PortraitLibrary);
        if(!heads){UE_LOG(LogTemp,Error,TEXT("SAO_RESIDENT_HEADS failed to load Art/People/ResidentHeads.bin"));return false;}
        else {UE_LOG(LogTemp,Display,TEXT("SAO_RESIDENT_HEADS loaded=1 source=AFH4 roles=8"));}
        if(!Asset("ResidentForms",Forms)){
            UE_LOG(LogTemp,Warning,TEXT("SAO_RESIDENT_FORMS unavailable, keeping normal timed respawn"));
        }
        if(!Visitor.Open(Actor,ResidentMaterial.Get()))
            UE_LOG(LogTemp,Warning,TEXT("SAO_SAURIAN no skin or material, encounter inactive"));
        int i=0;
        for(const TCHAR* name:{TEXT("M_Cloth"),TEXT("M_Ada"),TEXT("M_Cornea"),TEXT("M_Groom")}){
            FString file=FString::Printf(TEXT("/Game/Runtime/FieldLight/%s.%s"),name,name);
            auto* mat=LoadObject<UMaterialInterface>(nullptr,*file);
            if(!mat)return false;
            Materials[i++].Reset(mat);
        }
        return true;
    }
    static void Upload(UProceduralMeshComponent* Target,const Mesh& Body){
        if(Body.vertices.empty() || Body.indices.empty()){Target->SetVisibility(false);return;}
        FProcMeshSection section;section.bEnableCollision=false;
        auto& verts=section.ProcVertexBuffer;auto& tris=section.ProcIndexBuffer;
        verts.Reserve(int(Body.vertices.size()));tris.Reserve(int(Body.indices.size()));
        for(auto& v:Body.vertices){
            FProcMeshVertex a;
            a.Position=FieldCM(v.position);a.Normal=FieldCM(v.normal).GetSafeNormal();
            FColor rgb{uint8(v.color>>16),uint8(v.color>>8),uint8(v.color),255};
            a.Color=FLinearColor::FromSRGBColor(rgb).ToFColor(false);
            a.UV0=FVector2D(v.u,v.v);a.UV1=FVector2D(double(v.rough),double(v.metal));
            a.UV2=FVector2D(static_cast<uint8>(v.surface),.01*v.response);
            a.UV3=FVector2D(static_cast<uint8>(v.finish),v.damp/255.);
            a.Tangent=FProcMeshTangent(FVector::ZeroVector,false);
            section.SectionLocalBox+=a.Position;verts.Add(a);
        }
        for(size_t i=0;i+2<Body.indices.size();i+=3){
            const auto x=Body.indices[i],y=Body.indices[i+1],z=Body.indices[i+2];
            auto& a=verts[x];auto& b=verts[y];auto& c=verts[z];
            auto ab=b.Position-a.Position,ac=c.Position-a.Position;
            auto n=FVector::CrossProduct(ac,ab);
            if(n.SizeSquared()<1.e-16)continue;
            bool reverse=FVector::DotProduct(n,a.Normal+b.Normal+c.Normal)<0.;
            tris.Add(x);tris.Add(reverse?z:y);tris.Add(reverse?y:z);
            auto s=b.UV0-a.UV0,t=c.UV0-a.UV0;
            double det=s.X*t.Y-s.Y*t.X;
            const auto dir=FMath::Abs(det)>1.e-13?((ab*t.Y-ac*s.Y)*(det<0?-1.:1.)).GetSafeNormal():ab.GetSafeNormal();
            for(auto* v:{&a,&b,&c}){
                v->Tangent.TangentX+=dir;
                v->Tangent.bFlipTangentY=reverse?(det<0):(det>0);
            }
        }
        for(auto& v:verts){
            auto& d=v.Tangent.TangentX;
            d=(d-v.Normal*FVector::DotProduct(v.Normal,d)).GetSafeNormal();
            if(d.IsNearlyZero()){
                d=FVector::CrossProduct(FMath::Abs(v.Normal.Z)>.95?FVector::ForwardVector:FVector::UpVector,v.Normal).GetSafeNormal();
            }
        }
        Complete(Target,section);Target->SetVisibility(true);
    }
#include "People/SaurianScene.inl"
    void Show(int index,int variant){
        auto& f=Figures[index];
        for(int i=0;i<ain::people::PartCount;++i){
            auto*& element=f.Meshes[i];
            const int slot=i==ain::people::Hands?0:(variant==1 || (variant==2 && i==ain::people::Locks))?i:0;
            const bool resident=index>0 && i==ain::people::Fabric && ResidentMaterial.IsValid();
            auto* selected=resident?ResidentMaterial.Get():Materials[slot].Get();
            if(!element)element=FieldMesh(Scene,selected);
            else if(variant!=f.Variant || (resident && element->GetMaterial(0)!=selected))
                element->SetMaterial(0,selected);
            Upload(element,f.State.parts[i]);
        }
        f.Variant=variant;f.Visible=true;
    }
    ain::people::FirstPerson Wearer;
    UProceduralMeshComponent* BodyMesh=nullptr;
    UProceduralMeshComponent* HandMesh=nullptr;
    bool BodyShown=false;
    void HidePlayer(){
        if(!BodyShown)return;
        if(BodyMesh)BodyMesh->SetVisibility(false);
        if(HandMesh)HandMesh->SetVisibility(false);
        Wearer.reset();BodyShown=false;
    }
    bool FirstView(const field::Session& s,int role,double yaw,const std::array<field::Finger,2>& palms,const field::xr::AppleGrip& fruit){
        using namespace ain::people;
        if(!s.canPlay() || !OpenPlayer(role) || !Wearer.pose(Cast,Player,s,yaw,palms,!BodyShown,&fruit)){
            HidePlayer();return false;
        }
        if(!BodyMesh)BodyMesh=FieldMesh(Scene,Materials[0].Get(),false);
        auto* skin=Materials[0].Get();
        if(!HandMesh)HandMesh=FieldMesh(Scene,skin,false);
        else if(HandMesh->GetMaterial(0)!=skin)HandMesh->SetMaterial(0,skin);
        const auto& base=Wearer.root;
        const auto rot=FRotationMatrix::MakeFromXY(FieldCM(base.r.y),FieldCM(base.r.x)).ToQuat();
        for(auto* mesh:{BodyMesh,HandMesh}){
            mesh->SetWorldLocationAndRotation(FieldCM(base.p),rot);
            mesh->SetWorldScale3D(FVector(Wearer.size));
        }
        if(Wearer.bodyChanged)Upload(BodyMesh,Wearer.player.parts[Fabric]);
        if(Wearer.handsChanged)Upload(HandMesh,Wearer.player.parts[Hands]);
        BodyShown=true;return true;
    }
    void HideAll(){HidePlayer();Visitor.Hide();for(auto& f:Figures)f.Hide();}
    const ain::portrait::Controls* Portraits=nullptr;
    unsigned LastFaceRevision[ain::portrait::count]{};
    void Populate(const field::Session& s){
        Visitor.Draw(s);
        using namespace ain::people;using ain::V;
        static_assert(town::castOrder.size()+1==std::tuple_size_v<decltype(Figures)>);
        for(int i=0;i<int(town::castOrder.size());i++){
            auto& actor=Figures[i+1];
            bool witness=i==0;
            const auto id=town::castOrder[i];
            const auto& body=s.sim.residents[i];
            const auto arrival=rebuild::Return::sample(s,i);
            const auto& form=Forms.forms[int(id)];
            const bool forming=arrival.building()&&form.ready();
            if(forming&&actor.LastDeath!=body.lastHit){
                actor.Entrance=rebuild::Return::route(s,i);
                actor.LastDeath=body.lastHit;
            }
            if(!body.dead())actor.LastDeath=-1.;
            const auto at=forming?actor.Entrance.position(arrival):town::mark(s,i);
            auto to=s.head()-at;
            const double distance=length(to);
            if((body.dead()&&!forming) || s.mode!=Entry::Field || distance>24. || dot(unit(to),-s.aim())<-.24){
                actor.Hide();continue;
            }
            const auto* controls=Portraits?Portraits->at(int(id)):nullptr;
            bool changed=controls && LastFaceRevision[i]!=controls->revision;
            // Spread the courier's simulation over the intervening ticks.
            // At the distant tier a mesh refresh can be 14 cloth steps apart.
            const bool buffeted=body.wind.active();
            const double refresh=distance<3.?.033:distance<8.?.054:.084;
            const bool drapeOnly=AINCRAD_VISIONOS && !body.displaced && actor.Visible && !changed &&
                actor.Buffeted==buffeted&&actor.Next>s.elapsed&&(!buffeted||actor.Next-s.elapsed<refresh);
            if(drapeOnly&&id!=town::Local::Courier)continue;
            if(controls)LastFaceRevision[i]=controls->revision;
            auto m=i%3==1?Motion::Talk:Motion::Idle;
            int variant=town::variant(id);
            double yaw=witness?1.15:i==7?-2.433:(i%2?-1.:1.)*ain::pi*.5;
            double stamp=s.sim.now*.87+i*.621;
            if(witness && (s.kept.task==Errand::Inspect || s.kept.task==Errand::Carry)){
                const bool coming=s.kept.task==Errand::Carry;
                auto target=coming?V{-3.82,.315,0}:s.kept.salvage;
                auto delta=flat(target-at);
                if(length(delta)>.25 && s.kept.worldTime-s.kept.noticed>2.1){
                    m=coming?Motion::Carry:Motion::Walk;yaw=std::atan2(delta.x,delta.y);
                }
            }
            if(m==Motion::Idle || m==Motion::Talk){
                if(distance<4. && id!=town::Local::Smith && id!=town::Local::Scout)yaw+=std::clamp(std::remainder(std::atan2(to.x,to.y)-yaw,2*ain::pi),-.62,.62);
            }
            auto lookAt=distance<3.?s.head():at+heading(yaw)*2.4+Z*1.55;
            if(body.displaced&&!forming){
                const bool braced=body.braced(s.sim.now);
                const auto bearing=braced?body.source-at:body.velocity;
                if(length(flat(bearing))>.06)yaw=std::atan2(bearing.x,bearing.y);
                m=braced?Motion::Ready:Motion::Walk;
                if(braced){
                    stamp=Cast.clips.duration(m)*(.21+.16*field::smooth((s.sim.now-body.lastHit)/1.18));
                    lookAt=body.source;
                }
            }
            bool detailed=distance<(AINCRAD_VISIONOS?2.45:6.5);
            const auto& face=PortraitLibrary.models[int(id)];
            if(!face.ready()){actor.Hide();continue;}
            auto& hair=actor.State.hairFrame;
            hair.rain=s.sim.weather.rain();
            if(forming){
                field::WindLoad breeze;
                field::airflow::respond(breeze,field::airflow::at(s.sim,at+Z*1.22),.18);
                const rebuild::Performance take{Cast,actor.State,face,id,yaw,stamp,s.sim.now+.44*i,m,
                                                lookAt,detailed,controls,&breeze,form};
                take.show(arrival,actor.Entrance,s.head());
            }else{
                town::perform(Cast,actor.State,face,id,at,yaw,stamp,s.sim.now+.44*i,m,lookAt,detailed,controls,drapeOnly,
                              body.displaced?&body:nullptr,s.sim.now,&body.wind);
            }
            if(drapeOnly)continue;
            actor.Buffeted=buffeted;
            Show(i+1,variant);
            const double regular=distance<3.?(AINCRAD_VISIONOS?.042:.026):distance<8.?.11:.235;
            actor.Next=body.displaced?s.elapsed:s.elapsed+(buffeted?std::min(regular,refresh):regular);
        }
    }
};
