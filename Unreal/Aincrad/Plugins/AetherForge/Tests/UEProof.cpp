#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "GameFramework/Pawn.h"
#include "Modules/ModuleManager.h"
#include "AetherForge.h"
#include "af/Figure.h"
#include "af/CharacterAdjuster.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Components/LightComponent.h"
#include "UDynamicMesh.h"
#include "Materials/MaterialInterface.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

extern AETHERFORGE_API bool AFRunGPUProof();
class FAetherProofGame final: public FDefaultGameModuleImpl {
    TUniquePtr<FAetherForge> Bridge;
    TWeakObjectPtr<UDynamicMeshComponent> Component;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<APlayerController> Controller;
    FTSTicker::FDelegateHandle Handle;
    TArray<double> EditTimes;
    int32 Frames=0;
    int32 Polls=0;
    bool Passed=true;
    static constexpr uint64 Seed=0x8a575f0ab3f16c31ull;
    TArray<FVector3d> ReferenceVertices;
    TArray<FVector3f> ReferenceNormals;
    bool VerifyMotion(bool bRestore){
        const auto& Mesh=Component->GetDynamicMesh()->GetMeshRef();
        const auto* Normals=Mesh.Attributes()->PrimaryNormals();
        if(!Normals||!Mesh.IsCompactV())return false;
        if(ReferenceVertices.IsEmpty()){
            ReferenceVertices.Reserve(Mesh.VertexCount());
            ReferenceNormals.Reserve(Mesh.VertexCount());
            for(int32 I=0;I<Mesh.VertexCount();++I){
                ReferenceVertices.Add(Mesh.GetVertex(I));ReferenceNormals.Add(Normals->GetElement(I));
            }
            return true;
        }
        if(ReferenceVertices.Num()!=Mesh.VertexCount())return false;
        int32 Moved=0,DifferentNormals=0;double MaxCm=0;
        for(int32 I=0;I<Mesh.VertexCount();++I){
            auto Delta=(Mesh.GetVertex(I)-ReferenceVertices[I]).Length();
            if(Delta>0){++Moved;MaxCm=FMath::Max(Delta,MaxCm);}
            if(Normals->GetElement(I)!=ReferenceNormals[I])++DifferentNormals;
        }
        UE_LOG(LogTemp,Display,TEXT("AF_MATCH restoring=%d tested=%d moved=%d different_normals=%d max_mm=%.7f"),bRestore,Mesh.VertexCount(),Moved,DifferentNormals,MaxCm*10);
        return bRestore?(Moved==0&&DifferentNormals==0):(Moved>0&&DifferentNormals>0&&Moved<Mesh.VertexCount());
    }
    bool SetState(bool Hair,float Length,bool ExpectIncrement){
        FAetherForgeReport Report;
        auto* Target=Component.Get();
        const bool Ok=Bridge->Courier(*Target,Seed,Length,Hair,Report);
        const auto& Mesh=Target->GetDynamicMesh()->GetMeshRef();
        bool Valid=Ok&&Mesh.TriangleCount()==Report.Triangles&&Mesh.VertexCount()==Report.Vertices&&
            (!Hair||Report.Triangles>=250000)&&Report.bIncremental==ExpectIncrement&&
            Mesh.CheckValidity({},UE::Geometry::EValidityCheckFailMode::ReturnOnly);
        UE_LOG(LogTemp,Display,TEXT("AF_VIEW hair=%d length=%.2f vertices=%d faces=%d changed=%d incremental=%d core_ms=%.3f apply_ms=%.3f ok=%d"),
            Hair,Length,Report.Vertices,Report.Triangles,Report.PartsChanged,Report.bIncremental,Report.GenerateMs,Report.ApplyMs,Valid);
        return Valid;
    }
    bool VerifyFigure(){
        af::CharacterAdjuster parameters;
        if(!parameters.apply({{"ear-out",.94f},{"brow-peak",.35f}}))return false;
        auto& Body=parameters.body;
        FAetherForgeReport Report;
        auto Verify=[&](bool bIncrement){
            if(!Bridge->CourierFigure(*Component.Get(),Body,Seed,1,Body.dressed,Report))return false;
            const auto& Mesh=Component->GetDynamicMesh()->GetMeshRef();
            double Foot=1.e9,Left=1.e9,Right=-1.e9;
            for(int32 I=0;I<Mesh.VertexCount();++I){
                auto P=Mesh.GetVertex(I);Foot=FMath::Min(Foot,P.Z);Left=FMath::Min(Left,P.Y);Right=FMath::Max(Right,P.Y);
            }
            bool Valid=FMath::Abs(Foot)<.05&&FMath::Abs((Right-Left)*10-Body.spanMm)<.5&&Report.bIncremental==bIncrement&&
                Mesh.CheckValidity({},UE::Geometry::EValidityCheckFailMode::ReturnOnly);
            UE_LOG(LogTemp,Display,TEXT("AF_FIGURE height_mm=%.2f span_mm=%.3f foot_mm=%.4f dressed=%d triangles=%d incremental=%d ok=%d"),
                Body.heightMm,(Right-Left)*10,Foot*10,Body.dressed,Report.Triangles,Report.bIncremental,Valid);
            return Valid;
        };
        Body.dressed=false;
        if(!Verify(false))return false;
        Body.dressed=true;
        if(!Verify(false))return false;
        Body.spanMm=1702;
        if(!Verify(true))return false;
        Body.heightMm=1730;
        if(!Verify(false))return false;
        Body.spanMm=0;
        return !Bridge->CourierFigure(*Component.Get(),Body,Seed,1,true,Report);
    }
    void Setup(UWorld& World,APlayerController& PC){
        Controller=&PC;
        FActorSpawnParameters Params; Params.ObjectFlags|=RF_Transient;
        auto* Actor=World.SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Params);
        auto* Target=NewObject<UDynamicMeshComponent>(Actor);
        Actor->SetRootComponent(Target);Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Target->SetCastShadow(false);Target->RegisterComponent();Component=Target;
        auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
        if(Material)Target->SetMaterial(0,Material);
        Bridge=MakeUnique<FAetherForge>(af::AssetKind::Character);
        FAetherForgeReport Report;
        bool Denied=!Bridge->Courier(*Target,Seed,1,true,Report);
        Actor->Tags.Add(TEXT("AetherForge.Monster"));
        Denied&=!Bridge->Courier(*Target,Seed,1,true,Report);
        Actor->Tags.Add(TEXT("AetherForge.Character"));
        Denied&=!Bridge->Courier(*Target,Seed,1,true,Report);
        Denied&=Target->GetDynamicMesh()->GetMeshRef().VertexCount()==0;
        Actor->Tags.Remove(TEXT("AetherForge.Monster"));
        UE_LOG(LogTemp,Display,TEXT("AF_PROOF unauthorized_empty_monster_ambiguous=%d material=%s"),Denied,*GetNameSafe(Material));
        Passed&=Denied&&(Material!=nullptr);
        for(int32 I=0;I<3;++I){
            auto* Light=World.SpawnActor<ADirectionalLight>();
            Light->GetLightComponent()->SetMobility(EComponentMobility::Movable);
            Light->SetActorRotation(FRotator(I==0?-38.f:I==1?-17.f:-33.f,I==0?151.f:I==1?222.f:18.f,0));
            Light->GetLightComponent()->SetIntensity(I==0?3.85f:I==1?1.9f:4.6f);
            Light->GetLightComponent()->SetLightColor(I==0?FLinearColor(1,.89f,.80f):FLinearColor(.81f,.89f,1));
        }
        auto* View=World.SpawnActor<ACameraActor>();Camera=View;
        auto* Cam=View->GetCameraComponent();
        Cam->SetProjectionMode(ECameraProjectionMode::Orthographic);
        Cam->SetOrthoWidth(36);Cam->SetConstraintAspectRatio(false);
        Cam->PostProcessSettings.bOverride_AutoExposureMethod=true;
        Cam->PostProcessSettings.AutoExposureMethod=AEM_Manual;
        Cam->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        Cam->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure=false;
        Cam->PostProcessSettings.bOverride_AutoExposureBias=true;
        Cam->PostProcessSettings.AutoExposureBias=-1.08f;
        PC.bAutoManageActiveCameraTarget=false;
        PC.SetViewTarget(View);
        if(APawn* Pawn=PC.GetPawn())Pawn->SetActorHiddenInGame(true);
        Aim(0,false);Passed&=SetState(false,1,false);
    }
    void Aim(float Degrees,bool bHair){
        FVector Focus(0,bHair?3:0,bHair?28.f:28.4f);
        const float Angle=FMath::DegreesToRadians(Degrees);
        FVector D(FMath::Cos(Angle),FMath::Sin(Angle),0);
        Camera->SetActorLocationAndRotation(Focus+D*100,(-D).Rotation());
        Camera->GetCameraComponent()->SetOrthoWidth(bHair?45:33);
        Controller->SetViewTarget(Camera.Get());
    }
    void Capture(const TCHAR* Label){
        auto File=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("AetherForge")/(FString(Label)+TEXT(".png")));
        FScreenshotRequest::RequestScreenshot(File,false,false);
        UE_LOG(LogTemp,Display,TEXT("AF_FRAME %s"),*File);
    }
    bool Tick(float){
        if(++Polls>2400){Passed=false;return Finish();}
        if(!Component.IsValid()){
            if(!GEngine||!GEngine->GameViewport)return true;
            UWorld* World=GEngine->GameViewport->GetWorld();
            if(!World||!World->HasBegunPlay()||!World->GetFirstPlayerController())return true;
            Setup(*World,*World->GetFirstPlayerController());return true;
        }
        ++Frames;
        if(Frames>=170&&Frames<190){
            FAetherForgeReport Detail;
            const float Length=.725f+.025f*float(Frames-170);
            const bool Ok=Bridge->Courier(*Component.Get(),Seed,Length,true,Detail);
            Passed&=Ok&&Detail.bIncremental;
            if(Detail.PartsChanged)EditTimes.Add(Detail.GenerateMs+Detail.ApplyMs);
        }
        switch(Frames){
        case 36:Capture(TEXT("01-bare"));break;
        case 42:Aim(0,true);Passed&=SetState(true,1,false);if(Passed)Passed&=VerifyMotion(false);break;
        case 75:Capture(TEXT("02-hair"));break;
        case 82:Aim(45,true);break;
        case 105:Capture(TEXT("03-profile"));break;
        case 110:Passed&=SetState(true,.75f,true);if(Passed)Passed&=VerifyMotion(false);break;
        case 130:Capture(TEXT("04-short"));break;
        case 135:Passed&=SetState(true,1,true);if(Passed)Passed&=VerifyMotion(true);break;
        case 158:Capture(TEXT("05-restore"));break;
        case 164:Passed&=SetState(true,1,true);break;
        case 192:
            Passed&=SetState(true,1,true);
            if(Passed)Passed&=VerifyMotion(true);
            EditTimes.Sort();
            if(EditTimes.Num()==20){
                double Median=(EditTimes[9]+EditTimes[10])*.5;
                UE_LOG(LogTemp,Display,TEXT("AF_EDITS n=20 median_ms=%.3f p95_ms=%.3f worst_ms=%.3f"),Median,EditTimes[18],EditTimes.Last());
            }else Passed=false;
            break;
        case 199:
            Passed&=VerifyFigure();
            break;
        case 205:
            if(FParse::Param(FCommandLine::Get(),TEXT("AetherGPUProof")))Passed&=AFRunGPUProof();
            break;
        case 210:{
            UWorld* World=Component->GetWorld();
            auto Count=[&](){
                int32 Number=0;
                for(TActorIterator<AActor> It(World);It;++It)if(It->ActorHasTag(TEXT("AetherForge.Preview.A02")))++Number;
                return Number;
            };
            auto Run=[&](const TCHAR* Cmd){return IConsoleManager::Get().ProcessUserConsoleInput(Cmd,*GLog,World);};
            bool Ok=Count()==0;
            Ok&=Run(TEXT("af.Courier bare"))&&Count()==1;
            Ok&=Run(TEXT("af.Courier hair 0.90 45"))&&Count()==1;
            Ok&=Run(TEXT("af.Courier hair 1.08 90"))&&Count()==1;
            Ok&=Run(TEXT("af.Courier close"))&&Count()==0;
            Passed&=Ok;UE_LOG(LogTemp,Display,TEXT("AF_PREVIEW_COMMANDS ok=%d"),Ok);break;
        }
        case 215:return Finish();
        default:break;
        }
        return true;
    }
    bool Finish(){
        UE_LOG(LogTemp,Display,TEXT("AF_DONE ok=%d"),Passed);
        Handle.Reset();FPlatformMisc::RequestExit(false);return false;
    }
public:
    void StartupModule() override {
        if(FParse::Param(FCommandLine::Get(),TEXT("AetherProof"))){
            IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir()/TEXT("AetherForge")),true);
            Handle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this,&FAetherProofGame::Tick));
        }
    }
    void ShutdownModule() override {
        if(Handle.IsValid())FTSTicker::GetCoreTicker().RemoveTicker(Handle);
        Bridge.Reset();
    }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FAetherProofGame,ForgeLab,"ForgeLab");
