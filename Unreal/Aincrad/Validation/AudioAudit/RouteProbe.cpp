// Isolated content-copy game, only with -DeterministicAudio. Never link into Aincrad.
#include "CoreMinimal.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "AudioDevice.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

class FRouteProbe : public IModuleInterface {
    using Mixer=UAudioMixerBlueprintLibrary;
    int32 Frame=-120, LastSources=-1, MaxSources=0, Sent=0;
    FDelegateHandle Handle;
    TMap<FString,USoundWave*> Bank;
    USoundAttenuation* Control=nullptr;
    struct FShot {int32 Tick; USoundWave* Wave; FVector Point; float Gain; float Pitch; bool IsUI;};
    TArray<FShot> Shots;
public:
    virtual void StartupModule() override {
        Handle=FWorldDelegates::OnWorldPostActorTick.AddRaw(this,&FRouteProbe::Tick);
    }
    virtual void ShutdownModule() override {
        FWorldDelegates::OnWorldPostActorTick.Remove(Handle);
    }
    USoundWave* Load(const FString& Key) {
        if(auto Found=Bank.Find(Key))return *Found;
        auto* Sound=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Runtime/Audio/%s.%s"),*Key,*Key));
        checkf(Sound,TEXT("missing %s"),*Key);
        Sound->AddToRoot();Bank.Add(Key,Sound);return Sound;
    }
    void Tick(UWorld* World,ELevelTick,float) {
        if(!World->IsGameWorld() || !World->GetFirstPlayerController())return;
        if(Frame==-120){
            if(Mixer::GetAudioDeviceRenderMode(World)!=EAudioDeviceRenderMode::Deterministic){
                UE_LOG(LogTemp,Error,TEXT("PROBE no offline device"));FPlatformMisc::RequestExit(false);return;
            }
            World->GetFirstPlayerController()->SetAudioListenerOverride(nullptr,FVector::ZeroVector,FRotator::ZeroRotator);
            Control=NewObject<USoundAttenuation>(); Control->AddToRoot();
            auto& A=Control->Attenuation;A.bAttenuate=true;A.bSpatialize=true;
            A.bEnableOcclusion=false;A.bEnableReverbSend=false;
            A.DistanceAlgorithm=EAttenuationDistanceModel::Linear;A.AttenuationShape=EAttenuationShape::Sphere;
            A.AttenuationShapeExtents=FVector(100.,0.,0.); A.FalloffDistance=1500.;
            TArray<FString> Lines;
            bool Ok=FFileHelper::LoadFileToStringArray(Lines,*(FPaths::ProjectDir()/TEXT("shots.csv")));
            check(Ok && !Lines.IsEmpty());
            for(const auto& Line:Lines){
                TArray<FString> F;Line.ParseIntoArray(F,TEXT(","));check(F.Num()==8);
                Shots.Add({FCString::Atoi(*F[0]),Load(F[1]),FVector(FCString::Atod(*F[2]),FCString::Atod(*F[3]),FCString::Atod(*F[4])),
                    FCString::Atof(*F[5]),FCString::Atof(*F[6]),FCString::Atoi(*F[7])!=0});
            }
            Load(TEXT("guard_iron_a"));
            UE_LOG(LogTemp,Display,TEXT("PROBE offline shots=%d assets=%d"),Shots.Num(),Bank.Num());
        }
        auto* Device=World->GetAudioDeviceRaw();check(Device);
        if(Frame==-90 || Frame==0 || Frame==2048) {
            UE_LOG(LogTemp,Display,TEXT("PROBE clock frame=%d game_dt=%.8f audio=%.6f"),Frame,FApp::GetDeltaTime(),Device->GetAudioClock());
        }
        if(Frame==0)Mixer::StartRecordingOutput(World,69.f);
        for(const auto& S:Shots)if(S.Tick==Frame){
            if(S.IsUI)UGameplayStatics::PlaySound2D(World,S.Wave,S.Gain);
            else UGameplayStatics::PlaySoundAtLocation(World,S.Wave,S.Point,S.Gain,S.Pitch);
            UE_LOG(LogTemp,Display,TEXT("PROBE issued index=%d frame=%d wave=%s ui=%d"),Sent,Frame,*S.Wave->GetName(),int(S.IsUI));
            ++Sent;
        }
        if(Frame>=1200 && Frame<1680 && (Frame-1200)%60==8){
            int Index=(Frame-1200)/60;
            double Y=(Index%2==0?-1.:1.)*((Index%4)<2?100.:1200.);
            auto* Block=Load(TEXT("guard_iron_a"));
            UGameplayStatics::PlaySoundAtLocation(World,Block,FVector(0,Y,0),FRotator::ZeroRotator,.4f,1.f,0.f,Index<4?nullptr:Control);
            FTransform Listener;bool HasListener=Device->GetListenerTransform(0,Listener);
            UE_LOG(LogTemp,Display,TEXT("PROBE test=%d y_cm=%.1f asset_att=%d explicit_att=%d listener=%s"),
                Index,Y,Block->GetAttenuationSettingsToApply()!=nullptr,Index>=4,HasListener?*Listener.ToString():TEXT("unknown"));
        }
        int32 N=Device->GetNumActiveSources();MaxSources=FMath::Max(MaxSources,N);
        if(LastSources!=N){UE_LOG(LogTemp,Display,TEXT("PROBE frame=%d active_sources=%d"),Frame,N);LastSources=N;}
        if(Frame==2048){
            check(Sent==Shots.Num());
            Mixer::StopRecordingOutput(World,EAudioRecordingExportType::WavFile,TEXT("Observed"),TEXT(""));
            UE_LOG(LogTemp,Display,TEXT("PROBE stop max_sources=%d"),MaxSources);
        }
        if(Frame>=2160 && (FPaths::FileExists(FPaths::ProjectSavedDir()/TEXT("BouncedWavFiles/Observed.wav")) || Frame>3000)){
            for(auto& KV:Bank)KV.Value->RemoveFromRoot();
            Bank.Empty();Control->RemoveFromRoot(); Control=nullptr;
            FWorldDelegates::OnWorldPostActorTick.Remove(Handle);
            FPlatformMisc::RequestExit(false);
        }
        ++Frame;
    }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FRouteProbe, RouteProbe, "RouteProbe");
