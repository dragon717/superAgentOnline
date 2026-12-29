#include "AetherForge.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"
#include "RenderTargetPool.h"
#include "af/TextureRecipe.h"

namespace {
FAetherForgeMaps Dispatch(FRDGBuilder& Graph,const af::TextureRecipe& R,FIntPoint Size){
    FAetherForgeMaps Out;
    if(!FAetherForge::AddPasses(Graph,R,R.owner,Size,Out))return {};
    return Out;
}
bool Probe(FRHICommandListImmediate& RHICmdList,const af::TextureRecipe& Recipe,int32 Id,FIntPoint Size=FIntPoint(137,131)){
    af::Texture CPU;af::Jobs Workers(3);
    if(!CPU.generate(Recipe,Size.X,Size.Y,Workers,af::Backend::Scalar))return false;
    TUniquePtr<FRHIGPUTextureReadback> Reads[5];
    for(int32 J=0;J<5;++J)Reads[J]=MakeUnique<FRHIGPUTextureReadback>(FName(TEXT("AFRead")));
    {
        FRDGBuilder Graph(RHICmdList);
        auto Maps=Dispatch(Graph,Recipe,Size);
        if(!Maps.Height){Graph.Execute();return false;}
        FRDGTextureRef Channels[]{Maps.Height,Maps.Albedo,Maps.NormalDX,Maps.Roughness,Maps.AO};
        for(int32 J=0;J<5;++J)AddEnqueueCopyPass(Graph,Reads[J].Get(),Channels[J]);
        Graph.Execute();
    }
    RHICmdList.SubmitAndBlockUntilGPUIdle();
    double WorstHeight=0;int32 Worst[5]{},Failed=0;
    for(int32 J=0;J<5;++J){
        if(!Reads[J]->IsReady())return false;
        int32 Pitch=0;
        const uint8* Buffer=static_cast<const uint8*>(Reads[J]->Lock(Pitch));
        if(!Buffer||Pitch<Size.X){Reads[J]->Unlock();return false;}
        for(int32 Y=0;Y<Size.Y;++Y)for(int32 X=0;X<Size.X;++X){
            int32 I=Y*Size.X+X,At=Y*Pitch+X;
            if(!J){
                float H=reinterpret_cast<const float*>(Buffer)[At];
                double Delta=FMath::Abs(double(H)-CPU.height[I]);
                if(!FMath::IsFinite(H)||Delta>.0005)++Failed;
                WorstHeight=FMath::Max(WorstHeight,Delta);
            }else if(J<=2){
                uint32 Expected=J==1?CPU.albedo[I]:CPU.normal[I];
                for(int32 K=0;K<3;++K){
                    int32 Delta=FMath::Abs(int32((Expected>>(K*8))&255)-int32(Buffer[At*4+K]));
                    Worst[J]=FMath::Max(Worst[J],Delta);
                    if(Delta>1)++Failed;
                }
            }else{
                int32 V=J==3?CPU.roughness[I]:CPU.ao[I];
                int32 Delta=FMath::Abs(V-int32(Buffer[At]));
                Worst[J]=FMath::Max(Worst[J],Delta);
                if(Delta>1)++Failed;
            }
        }
        Reads[J]->Unlock();
    }
    UE_LOG(LogTemp,Display,TEXT("AF_GPU test=%d size=%dx%d height_max=%.8f color=%d normal=%d roughness=%d ao=%d failing_values=%d"),
        Id,Size.X,Size.Y,WorstHeight,Worst[1],Worst[2],Worst[3],Worst[4],Failed);
    return Failed==0;
}
bool Measure(FRHICommandListImmediate& RHICmdList,af::AssetKind Owner){
    TArray<double> Times;
    for(int32 Trial=0;Trial<7;++Trial){
        auto Recipe=af::TextureRecipe::surface(Owner,0x8a575f0ab3f16c31ull+Trial);
        TRefCountPtr<IPooledRenderTarget> Retained[5];
        RHICmdList.SubmitAndBlockUntilGPUIdle();
        double Start=FPlatformTime::Seconds();
        {
            FRDGBuilder Graph(RHICmdList);
            auto Maps=Dispatch(Graph,Recipe,FIntPoint(4096,4096));
            if(!Maps.Height){Graph.Execute();return false;}
            FRDGTextureRef Channels[]{Maps.Height,Maps.Albedo,Maps.NormalDX,Maps.Roughness,Maps.AO};
            for(int32 J=0;J<5;++J)Graph.QueueTextureExtraction(Channels[J],&Retained[J]);
            Graph.Execute();
        }
        RHICmdList.SubmitAndBlockUntilGPUIdle();
        double Ms=(FPlatformTime::Seconds()-Start)*1000;
        for(auto& Target:Retained)if(!Target.IsValid()||Target->GetDesc().Extent!=FIntPoint(4096,4096))return false;
        UE_LOG(LogTemp,Display,TEXT("AF_MICRO owner=%d trial=%d rdg_wait_ms=%.3f"),int32(Owner),Trial,Ms);
        if(Trial>=2)Times.Add(Ms);
    }
    Times.Sort();
    UE_LOG(LogTemp,Display,TEXT("AF_BUDGET owner=%d size=4096 samples=5 synchronized_median_ms=%.3f worst_ms=%.3f target15=%s"),
        int32(Owner),Times[2],Times.Last(),Times[2]<15?TEXT("PASS"):TEXT("MISS"));
    return Times[2]<15||!FParse::Param(FCommandLine::Get(),TEXT("AetherStrictBudget"));
}
}
AETHERFORGE_API bool AFRunGPUProof(){
    bool Result=false;
    ENQUEUE_RENDER_COMMAND(AFValidate)([&Result](FRHICommandListImmediate& RHICmdList){
        auto Clasp=af::TextureRecipe::surface(af::AssetKind::Character,0x86ad43126bc65928ull);
        auto Scales=af::TextureRecipe::surface(af::AssetKind::Monster,0x46ad43126bc65928ull);
        bool Ok=Probe(RHICmdList,Clasp,1);
        Ok&=Probe(RHICmdList,Scales,2);
        af::TextureRecipe Custom=Clasp;Custom.zoom=1.27f;
        std::vector<uint8_t> RGB(64*64*3);
        for(size_t K=0;K<RGB.size();++K)RGB[K]=uint8((K*17+K/11)%239);
        Custom.learn(RGB,64,64);Custom.patchMix=.39f;
        Ok&=Probe(RHICmdList,Custom,3);
        Ok&=Probe(RHICmdList,Clasp,4,FIntPoint(4096,4096));
        Ok&=Measure(RHICmdList,af::AssetKind::Character);
        Ok&=Measure(RHICmdList,af::AssetKind::Monster);
        Result=Ok;
    });
    FlushRenderingCommands();
    return Result;
}
