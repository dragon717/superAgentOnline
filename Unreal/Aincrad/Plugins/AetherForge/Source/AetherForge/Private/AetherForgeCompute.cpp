#include "AetherForge.h"
#include "GlobalShader.h"
#include "ShaderParameterStruct.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderUtils.h"
#include "TextureInternal.h"
#include <bit>

class FAFSynthesizeCS final:public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FAFSynthesizeCS);
    SHADER_USE_PARAMETER_STRUCT(FAFSynthesizeCS,FGlobalShader);
    class FProfile : SHADER_PERMUTATION_INT("AF_PROFILE",3);
    using FPermutationDomain=TShaderPermutationDomain<FProfile>;
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
        SHADER_PARAMETER(FUintVector2,AFSize)
        SHADER_PARAMETER(uint32,AFCount)
        SHADER_PARAMETER(uint32,AFPatchPeriod)
        SHADER_PARAMETER(FVector4f,AFTint)
        SHADER_PARAMETER(FVector4f,AFSettings)
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint4>,AFNodes)
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>,AFPatches)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float>,OutHeight)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>,OutAlbedo)
    END_SHADER_PARAMETER_STRUCT()
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Params){
        return IsFeatureLevelSupported(Params.Platform,ERHIFeatureLevel::SM5);
    }
};
class FAFResolveCS final:public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FAFResolveCS);
    SHADER_USE_PARAMETER_STRUCT(FAFResolveCS,FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
        SHADER_PARAMETER(FUintVector2,AFSize)
        SHADER_PARAMETER(FVector4f,AFSettings)
        SHADER_PARAMETER_RDG_TEXTURE_SRV(Texture2D<float>,InHeight)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>,OutNormal)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float>,OutRoughness)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float>,OutAO)
    END_SHADER_PARAMETER_STRUCT()
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Params){
        return IsFeatureLevelSupported(Params.Platform,ERHIFeatureLevel::SM5);
    }
};
IMPLEMENT_GLOBAL_SHADER(FAFSynthesizeCS,"/AetherForge/Private/TextureSynth.usf","SynthesizeCS",SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FAFResolveCS,"/AetherForge/Private/TextureSynth.usf","ResolveCS",SF_Compute);

namespace {
int32 RecipeProfile(const af::TextureRecipe& Recipe){
    if(Recipe.zoom!=1)return 0;
    const auto Reference=af::TextureRecipe::surface(Recipe.owner,Recipe.seed);
    const auto& A=Recipe.graph;const auto& B=Reference.graph;
    if(A.size!=B.size)return 0;
    for(int32 I=0;I<A.size;++I){
        if(A.op[I]!=B.op[I]||A.period[I]!=B.period[I]||A.left[I]!=B.left[I]||A.right[I]!=B.right[I]||
            A.scale[I]!=B.scale[I]||A.bias[I]!=B.bias[I])return 0;
    }
    return Recipe.owner==af::AssetKind::Character?1:2;
}
}
bool FAetherForge::AddDefault(FRDGBuilder& Graph,af::AssetKind Owner,uint64 Seed,FIntPoint Size,FAetherForgeMaps& Out){
    return AddPasses(Graph,af::TextureRecipe::surface(Owner,Seed),Owner,Size,Out);
}
bool FAetherForge::AddPasses(FRDGBuilder& Graph,const af::TextureRecipe& R,af::AssetKind Target,FIntPoint Size,FAetherForgeMaps& Out){
    Out={};
    if(!IsInRenderingThread()||!af::canApply(Target,R.owner)||!R.valid()||
       Size.X<1||Size.Y<1||Size.X>8192||Size.Y>8192||int64(Size.X)*Size.Y>33554432||
       GMaxRHIFeatureLevel<ERHIFeatureLevel::SM5)return false;
    const auto Plan=af::texture::compile(R);
    TArray<FUintVector4,TInlineAllocator<64>> Nodes;
    for(int32 I=0;I<Plan.count;++I){
        const auto& S=Plan.steps[I];
        uint32 Op=uint32(S.op)|(uint32(S.a)<<8)|(uint32(S.b)<<16);
        Nodes.Emplace(Op,uint32(S.period),S.salt,std::bit_cast<uint32>(S.fraction));
        Nodes.Emplace(std::bit_cast<uint32>(S.scale),std::bit_cast<uint32>(S.bias),0,0);
    }
    TArray<uint32> Blocks;
    Blocks.SetNumUninitialized(Plan.patch?int32(R.patches.rgb.size()/3):1);
    Blocks[0]=0;
    if(Plan.patch)for(int32 I=0;I<Blocks.Num();++I){
        const auto* P=R.patches.rgb.data()+I*3;
        Blocks[I]=uint32(P[0])|(uint32(P[1])<<8)|(uint32(P[2])<<16);
    }
    auto Buffer=[&](const TCHAR* Name,const auto& Data){
        uint32 Stride=sizeof(Data[0]);
        return Graph.CreateSRV(CreateStructuredBuffer(Graph,Name,Stride,Data.Num(),Data.GetData(),uint64(Stride)*Data.Num()));
    };
    auto Map=[&](const TCHAR* Name,EPixelFormat Format){
        return Graph.CreateTexture(FRDGTextureDesc::Create2D(Size,Format,FClearValueBinding::None,TexCreate_ShaderResource|TexCreate_UAV),Name);
    };
    Out.Albedo=Map(TEXT("AetherForge.Albedo"),PF_R8G8B8A8);
    Out.NormalDX=Map(TEXT("AetherForge.NormalDX"),PF_R8G8B8A8);
    Out.Height=Map(TEXT("AetherForge.Height"),PF_R32_FLOAT);
    Out.Roughness=Map(TEXT("AetherForge.Roughness"),PF_R8);
    Out.AO=Map(TEXT("AetherForge.AO"),PF_R8);
    Out.Metallic=R.metallic;
    FIntVector Groups=FComputeShaderUtils::GetGroupCount(Size,FIntPoint(8,8));
    auto* Synth=Graph.AllocParameters<FAFSynthesizeCS::FParameters>();
    Synth->AFSize=FUintVector2(Size.X,Size.Y);
    Synth->AFCount=Plan.count;
    Synth->AFPatchPeriod=Plan.patch?uint32(FMath::Clamp(int32(16*R.zoom),1,1024)):0;
    Synth->AFTint=FVector4f(R.tint.x,R.tint.y,R.tint.z,R.contrast);
    Synth->AFSettings=FVector4f(R.relief,R.roughness,R.patchMix,R.metallic);
    Synth->AFNodes=Buffer(TEXT("AetherForge.Graph"),Nodes);
    Synth->AFPatches=Buffer(TEXT("AetherForge.Patches"),Blocks);
    Synth->OutHeight=Graph.CreateUAV(Out.Height);
    Synth->OutAlbedo=Graph.CreateUAV(Out.Albedo);
    FAFSynthesizeCS::FPermutationDomain Permutation;
    Permutation.Set<FAFSynthesizeCS::FProfile>(RecipeProfile(R));
    TShaderMapRef<FAFSynthesizeCS> SynthShader(GetGlobalShaderMap(GMaxRHIFeatureLevel),Permutation);
    FComputeShaderUtils::AddPass(Graph,RDG_EVENT_NAME("AetherForge Synthesize %dx%d",Size.X,Size.Y),SynthShader,Synth,Groups);
    auto* P=Graph.AllocParameters<FAFResolveCS::FParameters>();
    P->AFSize=Synth->AFSize;P->AFSettings=Synth->AFSettings;
    P->InHeight=Graph.CreateSRV(FRDGTextureSRVDesc::Create(Out.Height));
    P->OutNormal=Graph.CreateUAV(Out.NormalDX);P->OutRoughness=Graph.CreateUAV(Out.Roughness);P->OutAO=Graph.CreateUAV(Out.AO);
    TShaderMapRef<FAFResolveCS> ResolveShader(GetGlobalShaderMap(GMaxRHIFeatureLevel));
    FComputeShaderUtils::AddPass(Graph,RDG_EVENT_NAME("AetherForge Scharr and PBR"),ResolveShader,P,Groups);
    return true;
}
