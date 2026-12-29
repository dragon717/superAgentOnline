#include "AetherForge.h"
#include "Components/DynamicMeshComponent.h"
#include "UDynamicMesh.h"
#include "Components/MeshRenderDecomposition.h"
#include "Async/ParallelFor.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "GameFramework/Actor.h"
#include "af/GeoSynth.h"
#include "af/Palette.h"
#include "Courier.h"

namespace {
using UE::Geometry::FDynamicMesh3;
using UE::Geometry::EMeshResult;
using UE::Geometry::FIndex3i;
// Standalone busts retain their historical local origin. A full figure
// uses the same head-space recipe with a separate placement transform.
FVector3d FigureOrigin(const af::GeoRecipe& Recipe){
    for(const auto& Part:Recipe.parts)if(Part.shape==af::Shape::Figure){
        return FVector3d(.29,0.,af::Figure::from(Part).origin()*.1);
    }
    return FVector3d::ZeroVector;
}
FVector3d Position(const af::MeshBuffer& M,size_t I,FVector3d Origin){return FVector3d(-M.y[I],-M.x[I],M.z[I])+Origin;}
FVector3f Normal(const af::MeshBuffer& M,size_t I){return FVector3f(-M.ny[I],-M.nx[I],M.nz[I]);}
FVector4f Color(const af::MeshBuffer& M,size_t I){
    const af::V3 C=M.finish[I].color();
    FLinearColor RGB=FLinearColor::FromSRGBColor(FColor(uint8(C.x),uint8(C.y),uint8(C.z)));
    return FVector4f(RGB.R,RGB.G,RGB.B,M.curvature[I]);
}
bool FillMesh(const af::MeshBuffer& M,FDynamicMesh3& Dest,FVector3d Origin){
    if(!M.size()||M.size()>size_t(MAX_int32)||M.faces()>size_t(MAX_int32))return false;
    Dest.Clear();
    Dest.EnableTriangleGroups(0);
    Dest.EnableAttributes();
    auto* Attr=Dest.Attributes();
    Attr->EnablePrimaryColors();
    auto* RGB=Attr->PrimaryColors();auto* Normals=Attr->PrimaryNormals();auto* UV=Attr->PrimaryUV();
    if(!RGB||!Normals||!UV)return false;
    for(int32 I=0;I<int32(M.size());++I){
        if(Dest.AppendVertex(Position(M,I,Origin))!=I || Normals->AppendElement(Normal(M,I))!=I ||
            RGB->AppendElement(Color(M,I))!=I || UV->AppendElement(FVector2f(M.u[I],M.v[I]))!=I)return false;
    }
    for(size_t I=0;I<M.faces();++I){
        const uint32* T=M.indices.data()+I*3;
        // Our reflected basis already reverses winding for UE clockwise front faces.
        FIndex3i Tri{int32(T[0]),int32(T[1]),int32(T[2])};
        const int32 Face=Dest.AppendTriangle(Tri,int32(M.material[T[0]]));
        if(Face<0)return false;
        auto Corners=M.faceUV(I);
        FIndex3i Tex=Tri;
        for(int32 J=0;J<3;++J){
            auto C=Corners[J];int32 V=Tri[J];
            if(C.u!=M.u[V]||C.v!=M.v[V])Tex[J]=UV->AppendElement(FVector2f(C.u,C.v));
        }
        if(Normals->SetTriangle(Face,Tri)!=EMeshResult::Ok || RGB->SetTriangle(Face,Tri)!=EMeshResult::Ok ||
           UV->SetTriangle(Face,Tex)!=EMeshResult::Ok)return false;
    }
    return true;
}
}
struct FAetherForge::FImpl {
    af::AssetKind Owner;
    af::Geometry Geometry;
    af::Jobs Jobs{6};
    TWeakObjectPtr<UDynamicMeshComponent> Component;
    uint32 TopologyStamp{};
    FVector3d Placement=FVector3d::ZeroVector;
    TWeakObjectPtr<UDynamicMesh> Object;
    static constexpr int32 Chunk=8192;
    explicit FImpl(af::AssetKind Kind):Owner(Kind){}
};
FAetherForge::FAetherForge(af::AssetKind TargetKind):State(MakeUnique<FImpl>(TargetKind)){}
FAetherForge::~FAetherForge()=default;
af::AssetKind FAetherForge::KindOf(const UDynamicMeshComponent& Component){
    const auto* Actor=Component.GetOwner();
    if(!Actor)return af::AssetKind::Unknown;
    const bool Character=Actor->ActorHasTag(TEXT("AetherForge.Character"));
    const bool Monster=Actor->ActorHasTag(TEXT("AetherForge.Monster"));
    if(Character==Monster)return af::AssetKind::Unknown;
    return Character?af::AssetKind::Character:af::AssetKind::Monster;
}
bool FAetherForge::BuildDynamic(const af::GeoRecipe& R,af::AssetKind Target,FDynamicMesh3& Result){
    if(!af::canApply(Target,R.owner))return false;
    af::Jobs Jobs(6);af::Geometry G;
    if(!G.build(R,Jobs))return false;
    FDynamicMesh3 Temp;
    if(!FillMesh(G.mesh,Temp,FigureOrigin(R)))return false;
    Result=MoveTemp(Temp);return true;
}
bool FAetherForge::Update(UDynamicMeshComponent& Target,const af::GeoRecipe& Recipe,FAetherForgeReport& Report){
    Report={};
    if(!IsInGameThread()||!af::canApply(State->Owner,Recipe.owner)||!af::canApply(KindOf(Target),Recipe.owner))return false;
    double Start=FPlatformTime::Seconds();
    auto& G=State->Geometry;
    if(!G.build(Recipe,State->Jobs))return false;
    auto& M=G.mesh;
    const FVector3d Origin=FigureOrigin(Recipe);
    Report.GenerateMs=(FPlatformTime::Seconds()-Start)*1000;
    Report.Vertices=int32(M.size());Report.Triangles=int32(M.faces());Report.PartsChanged=int32(G.stats.rebuilt);
    Start=FPlatformTime::Seconds();
    auto* Current=Target.GetDynamicMesh();
    if(Current&&Origin==State->Placement&&State->Component.Get()==&Target&&State->Object.Get()==Current&&!G.layoutChanged&&
       Current->GetMeshRef().GetTopologyChangeStamp()==State->TopologyStamp&&
       Current->GetMeshRef().VertexCount()==Report.Vertices&&Current->GetMeshRef().TriangleCount()==Report.Triangles&&
       Current->GetMeshRef().HasAttributes()&&Current->GetMeshRef().Attributes()->PrimaryNormals()&&
       Current->GetMeshRef().Attributes()->PrimaryColors()){
        Report.bIncremental=true;
        if(Report.PartsChanged){
            auto& Mesh=Current->GetMeshRef();
            auto* Normals=Mesh.Attributes()->PrimaryNormals();auto* RGB=Mesh.Attributes()->PrimaryColors();
            TArray<int32> ChangedGroups;
            for(auto Range:G.dirty){
                const int32 StartVertex=int32(Range.vertex),EndVertex=int32(Range.vertex+Range.vertices);
                ParallelFor(FMath::DivideAndRoundUp(EndVertex-StartVertex,2048),[&](int32 Job){
                    int32 First=StartVertex+Job*2048;
                    const int32 Limit=FMath::Min(EndVertex,First+2048);
                    for(int32 I=First;I<Limit;++I){
                        Mesh.SetVertex(I,Position(M,I,Origin),false);
                        Normals->SetElement(I,Normal(M,I));RGB->SetElement(I,Color(M,I));
                    }
                });
                int32 Last=int32(Range.triangle+Range.triangles);
                for(int32 T=int32(Range.triangle);T<Last;T=(T/FImpl::Chunk+1)*FImpl::Chunk)ChangedGroups.Add(T);
            }
            Mesh.UpdateChangeStamps(true,false);
            Target.FastNotifyTriangleVerticesUpdated(ChangedGroups,EMeshRenderAttributeFlags::Positions|
                EMeshRenderAttributeFlags::VertexNormals|EMeshRenderAttributeFlags::VertexColors);
        }
    }else{
        State->Component.Reset();
        FDynamicMesh3 Result;
        if(!FillMesh(M,Result,Origin))return false;
        auto Decomposition=MakeUnique<FMeshRenderDecomposition>();
        Decomposition->Initialize(FMath::DivideAndRoundUp(Report.Triangles,FImpl::Chunk));
        for(int32 K=0;K<Decomposition->Num();++K){
            auto& Group=Decomposition->GetGroup(K);Group.Material=Target.GetMaterial(0);
            int32 First=K*FImpl::Chunk,Last=FMath::Min(First+FImpl::Chunk,Report.Triangles);
            Group.Triangles.Reserve(Last-First);
            for(int32 T=First;T<Last;++T)Group.Triangles.Add(T);
        }
        Decomposition->BuildAssociations(&Result);
        Target.SetMesh(MoveTemp(Result));
        Target.SetExternalDecomposition(MoveTemp(Decomposition));
        State->Placement=Origin;State->Component=&Target;State->Object=Target.GetDynamicMesh();
        State->TopologyStamp=State->Object->GetMeshRef().GetTopologyChangeStamp();
    }
    Report.ApplyMs=(FPlatformTime::Seconds()-Start)*1000;
    return true;
}
bool FAetherForge::UpdatePacket(UDynamicMeshComponent& Target,TConstArrayView<uint8> Packet,FAetherForgeReport& Report){
    af::GeoRecipe R;return af::decode({Packet.GetData(),size_t(Packet.Num())},R)&&Update(Target,R,Report);
}
bool FAetherForge::Courier(UDynamicMeshComponent& Target,uint64 Seed,float Length,bool bHair,FAetherForgeReport& Report){
    if(State->Owner!=af::AssetKind::Character||!FMath::IsFinite(Length)||Length<.65f||Length>1.28f)return false;
    return Update(Target,af::example::bust(Seed,Length,bHair),Report);
}

bool FAetherForge::CourierFigure(UDynamicMeshComponent& Target,const af::Figure& Body,uint64 Seed,float Length,bool bHair,FAetherForgeReport& Report){
    Report={};
    if(State->Owner!=af::AssetKind::Character||!Body.valid()||!(Length>=.65f&&Length<=1.28f))return false;
    af::example::Courier Model;
    Model.body=Body;Model.seed=Seed;Model.ponytail=Length;Model.hair=bHair;
    return Update(Target,Model.build(af::example::Courier::preview),Report);
}
