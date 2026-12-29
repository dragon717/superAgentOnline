#include "AetherForge.h"
#if WITH_EDITOR
#include "Components/DynamicMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "String/LexFromString.h"

namespace {
struct FCourierPreview {
    TWeakObjectPtr<UDynamicMeshComponent> Target;
    TUniquePtr<FAetherForge> Bridge;
    FDelegateHandle Cleanup;
    void Release(){
        if(Cleanup.IsValid()){
            FWorldDelegates::OnWorldBeginTearDown.Remove(Cleanup);
            Cleanup.Reset();
        }
        Target.Reset();Bridge.Reset();
    }
    void Teardown(UWorld* World){
        if(!Target.IsValid()||Target->GetWorld()==World)Release();
    }
    void Close(){
        if(auto* Mesh=Target.Get())if(auto* Owner=Mesh->GetOwner())Owner->Destroy();
        Release();
    }
    void Command(const TArray<FString>& Args,UWorld* World){
        if(!World||!World->IsGameWorld()||World->IsNetMode(NM_DedicatedServer))return;
        if(Args.Num()==1&&Args[0]==TEXT("close")){Close();return;}
        const bool Valid=Args.Num()>0&&Args.Num()<=3&&(Args[0]==TEXT("hair")||Args[0]==TEXT("bare"));
        float Ratio=1,Turn=0;
        if(!Valid||(Args.Num()>1&&(!Args[1].IsNumeric()||!LexTryParseString(Ratio,*Args[1])))||
           (Args.Num()>2&&(!Args[2].IsNumeric()||!LexTryParseString(Turn,*Args[2])))||
           !FMath::IsFinite(Ratio)||Ratio<.65f||Ratio>1.28f||!FMath::IsFinite(Turn)||FMath::Abs(Turn)>180){
            UE_LOG(LogTemp,Warning,TEXT("af.Courier bare | hair [0.65..1.28] [-180..180] | close"));
            return;
        }
        auto* PC=World->GetFirstPlayerController();
        if(!PC)return;
        FVector Eye;FRotator Look;PC->GetPlayerViewPoint(Eye,Look);
        if(Target.IsValid()&&Target->GetWorld()!=World)Close();
        if(!Target.IsValid()){
            Release();
            FActorSpawnParameters Params;Params.ObjectFlags|=RF_Transient;
            auto* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Params);
            if(!Owner)return;
            Owner->Tags.Add(TEXT("AetherForge.Character"));
            Owner->Tags.Add(TEXT("AetherForge.Preview.A02"));
            auto* Mesh=NewObject<UDynamicMeshComponent>(Owner,NAME_None,RF_Transient);
            Owner->SetRootComponent(Mesh);Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCanEverAffectNavigation(false);Mesh->SetCastShadow(false);
            auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
            if(Material)Mesh->SetMaterial(0,Material);
            Mesh->RegisterComponent();Target=Mesh;
            Cleanup=FWorldDelegates::OnWorldBeginTearDown.AddRaw(this,&FCourierPreview::Teardown);
            Bridge=MakeUnique<FAetherForge>(af::AssetKind::Character);
        }
        FAetherForgeReport Report;
        const bool bHair=Args[0]==TEXT("hair");
        if(!Bridge->Courier(*Target.Get(),0x8a575f0ab3f16c31ull,Ratio,bHair,Report)){Close();return;}
        const FRotator Rotation(-Look.Pitch,Look.Yaw+180-Turn,0);
        FVector Origin=Eye+Look.Vector()*(bHair?57:44)-Rotation.RotateVector(FVector(0,bHair?3:0,28));
        Target->GetOwner()->SetActorLocationAndRotation(Origin,Rotation);
        UE_LOG(LogTemp,Display,TEXT("AF_PREVIEW A02 hair=%d length=%.3f turn=%.1f faces=%d parts=%d hot=%d"),
            bHair,Ratio,Turn,Report.Triangles,Report.PartsChanged,Report.bIncremental);
    }
};
FCourierPreview Preview;
FAutoConsoleCommandWithWorldAndArgs CourierCommand(TEXT("af.Courier"),
    TEXT("Preview A02 on a transient component. bare | hair [length ratio] [yaw] | close"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateRaw(&Preview,&FCourierPreview::Command));
}
void CloseAetherForgePreview(){Preview.Close();}
#endif
