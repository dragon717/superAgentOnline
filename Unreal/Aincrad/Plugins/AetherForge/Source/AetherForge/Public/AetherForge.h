#pragma once
#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "af/AssetScope.h"
class UDynamicMeshComponent;
namespace UE::Geometry { class FDynamicMesh3; }
namespace af {struct Figure;struct TextureRecipe;struct GeoRecipe;struct MeshBuffer;}
struct FAetherForgeMaps
{
    FRDGTextureRef Albedo{};
    FRDGTextureRef NormalDX{};
    FRDGTextureRef Roughness{};
    FRDGTextureRef AO{};
    FRDGTextureRef Height{};
    float Metallic{};
    float Specular{.5f};
};
struct FAetherForgeReport
{
    int32 Vertices{},Triangles{},PartsChanged{};
    double GenerateMs{},ApplyMs{};
    bool bIncremental{};
};
class AETHERFORGE_API FAetherForge
{
public:
    explicit FAetherForge(af::AssetKind TargetKind);
    ~FAetherForge();
    FAetherForge(const FAetherForge&)=delete;
    FAetherForge& operator=(const FAetherForge&)=delete;
    static af::AssetKind KindOf(const UDynamicMeshComponent& Component);
    bool Update(UDynamicMeshComponent& Target,const af::GeoRecipe& Recipe,FAetherForgeReport& Report);
    bool UpdatePacket(UDynamicMeshComponent& Target,TConstArrayView<uint8> Bytes,FAetherForgeReport& Report);
    bool Courier(UDynamicMeshComponent& Target,uint64 Seed,float Length,bool bHair,FAetherForgeReport& Report);
    // Millimetre authoring controls. Output is in UE centimetres, feet on Z=0.
    bool CourierFigure(UDynamicMeshComponent& Target,const af::Figure& Body,uint64 Seed,float Length,bool bHair,FAetherForgeReport& Report);
    static bool BuildDynamic(const af::GeoRecipe& Recipe,af::AssetKind Target,UE::Geometry::FDynamicMesh3& Result);
    static bool AddPasses(FRDGBuilder& Graph,const af::TextureRecipe& Recipe,af::AssetKind Target,FIntPoint Size,FAetherForgeMaps& Out);
    static bool AddDefault(FRDGBuilder& Graph,af::AssetKind Target,uint64 Seed,FIntPoint Size,FAetherForgeMaps& Out);
private:
    struct FImpl;
    TUniquePtr<FImpl> State;
};
