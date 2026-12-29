#include "SpatialLens.h"
#include "LensRegion.h"
#include "GlobalShader.h"
#include "ShaderParameterStruct.h"
#include "ShaderParameterUtils.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderUtils.h"
#include "RenderResource.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "SceneRenderTargetParameters.h"
#include "PipelineStateCache.h"
#include "RHIStaticStates.h"
#include "CommonRenderResources.h"
#include "UnrealClient.h"
#include "Modules/ModuleManager.h"
#include "Misc/ScopeLock.h"

#if defined(SAO_SYSTEM_HOVER)
extern "C" void SAOHoverEye(unsigned Frame,int EyeIndex,const void* Shapes,unsigned Count,
                            const SAOSurface::Eye& Eye,const SAOSurface::Snapshot& Surface);
#endif
namespace SAOOptics {
class FPaneVS final : public FGlobalShader
{
public:
    DECLARE_GLOBAL_SHADER(FPaneVS);
    SHADER_USE_PARAMETER_STRUCT(FPaneVS,FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, SAOGeometry)
        SHADER_PARAMETER(FVector4f, SAORect)
    END_SHADER_PARAMETER_STRUCT()
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P){
        return IsMetalPlatform(P.Platform);
    }
};
class FPanePS final : public FGlobalShader
{
public:
    DECLARE_GLOBAL_SHADER(FPanePS);
    SHADER_USE_PARAMETER_STRUCT(FPanePS,FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SAOImage)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SAODepth)
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, SAOGeometry)
        SHADER_PARAMETER(FIntPoint, SAOMaskRange)
        SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
        SHADER_PARAMETER(FVector4f, SAOEye)
        SHADER_PARAMETER_SAMPLER(SamplerState, SAOLinear)
        SHADER_PARAMETER(FVector4f, SAOCrop)
    END_SHADER_PARAMETER_STRUCT()
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P){
        return IsMetalPlatform(P.Platform);
    }
};
IMPLEMENT_GLOBAL_SHADER(FPaneVS, "/Project/Private/SpatialLens.usf", "LensVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FPanePS, "/Project/Private/SpatialLens.usf", "LensPS", SF_Pixel);

BEGIN_SHADER_PARAMETER_STRUCT(FLensPass,)
    SHADER_PARAMETER_STRUCT_INCLUDE(FPaneVS::FParameters,VS)
    SHADER_PARAMETER_STRUCT_INCLUDE(FPanePS::FParameters,PS)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

class FObserver final : public FSceneViewExtensionBase {
public:
    FObserver(const FAutoRegister& Token):FSceneViewExtensionBase(Token){}
    TArray<FPane> Published,EyePanes;
    FPresentation Pending,Current;
    TAtomic<bool> ReadableDepth{false};
    uint32 LastFrame=~uint32(0);
    FCriticalSection Guard;
    virtual void PostRenderView_RenderThread(FRDGBuilder& Graph,FSceneView& View) override {
        if(!View.Family || !View.Family->RenderTarget || View.bIsSceneCapture || View.bIsReflectionCapture ||
            !View.Family->EngineShowFlags.Game)return;
        // Both eyes must see the same pose, atlas and hover identifiers even
        // if the game thread publishes the next menu between their callbacks.
        if(LastFrame!=View.Family->FrameNumber){
            FScopeLock Lock(&Guard);
            EyePanes=Published;Current=Pending;LastFrame=View.Family->FrameNumber;
        }
        const auto& Panes=EyePanes;
        if(Panes.IsEmpty() && !Current.Surface)return;
        // Use the resolved colour at the end of this eye's render, not the
        // desktop mirror or a second scene capture. Never sample across eyes.
        FRDGTextureRef Target=View.Family->RenderTarget->GetRenderTargetTexture(Graph);
        if(!Target || Target->Desc.Dimension!=ETextureDimension::Texture2D || Target->Desc.NumSamples!=1 ||
           EnumHasAnyFlags(Target->Desc.Flags,TexCreate_Memoryless) ||
           !EnumHasAnyFlags(Target->Desc.Flags,TexCreate_RenderTargetable)){
            ReadableDepth.Store(false);return;
        }
        const FLensRegion Texture{0,0,Target->Desc.Extent.X,Target->Desc.Extent.Y};
        const FIntRect& ViewRect=View.UnscaledViewRect;
        const auto Visible=Texture.Crop(ViewRect.Min.X,ViewRect.Min.Y,ViewRect.Max.X,ViewRect.Max.Y);
        if(!Texture.Contains(Visible))return;
        const FIntRect Eye(Visible.Left,Visible.Top,Visible.Right,Visible.Bottom);
        TArray<FVector4f> Data,Masks;
        FLensRegion Crop;
        FRDGTextureRef SceneDepth=nullptr;
        const auto spell=[](const FPane& p){
            return p.Kind==EKind::Singularity || p.Kind==EKind::Cleave || p.Kind==EKind::Burst;
        };
        if(View.bIsViewInfo && Panes.ContainsByPredicate(spell)){
            const auto Textures=GetSceneTextureShaderParameters(View);
            if(const auto* scene=Textures.SceneTextures.GetUniformBuffer())SceneDepth=(*scene)->SceneDepthTexture;
            else if(const auto* mobile=Textures.MobileSceneTextures.GetUniformBuffer())SceneDepth=(*mobile)->SceneDepthTexture;
            // A memoryless, multisampled or array-only depth target cannot
            // safely be read here. Retain the depth-tested world geometry.
            if(SceneDepth && (SceneDepth->Desc.Dimension!=ETextureDimension::Texture2D ||
               SceneDepth->Desc.NumSamples!=1 || !SceneDepth->HasBeenProduced() ||
               SceneDepth->Desc.Extent.X<2 || EnumHasAnyFlags(SceneDepth->Desc.Flags,TexCreate_Memoryless) ||
               !EnumHasAnyFlags(SceneDepth->Desc.Flags,TexCreate_ShaderResource)))SceneDepth=nullptr;
            ReadableDepth.Store(SceneDepth!=nullptr);
        }
        const auto project=[&](const FVector& p,FVector2D& result){
            auto clip=View.WorldToScreen(p);
            return clip.W>3.f && View.ScreenToPixel(clip,result) && !result.ContainsNaN();
        };
#if defined(SAO_SYSTEM_HOVER)
        struct FArea { float X,Y,AX,AY,BX,BY,W,H,Radius; uint32 ID; };
        static_assert(sizeof(FArea)==40);
        TArray<FArea> Areas;
#endif
        for(const FPane& pane:Panes){
            FVector2D center,right,left,high,low;
            if(spell(pane)){
                if(!SceneDepth || !project(pane.Position,center))continue;
                const double z=View.WorldToScreen(pane.Position).W;
                const double r=pane.HalfWidth.Size();
                if(!(z>.01 && r>.01) || (pane.Kind==EKind::Singularity && z<=r))continue;
                const auto& P=View.ViewMatrices.GetViewToClip();
                const double scale=(pane.Kind==EKind::Singularity?4.8:.5)*r/z;
                const double w=scale*Eye.Width()*FMath::Abs(P.M[0][0]);
                const double h=scale*Eye.Height()*FMath::Abs(P.M[1][1]);
                if(!(w>4. && h>4.))continue;
                const auto bounds=Visible.Crop(center.X-w,center.Y-h,center.X+w,center.Y+h);
                if(!Visible.Contains(bounds))continue;
                Crop.Include(bounds);
                Data.Add(FVector4f(center.X,center.Y,w,h));
                Data.Add(FVector4f(w,0,0,h));
                Data.Add(FVector4f(float(pane.Kind),float(z),float(r),pane.Strength));
                const auto normal=pane.HalfHeight.GetSafeNormal();
                const auto toEye=(View.ViewMatrices.GetViewOrigin()-pane.Position).GetSafeNormal();
                Data.Add(FVector4f(pane.Phase,FVector::DotProduct(normal,View.GetViewRight()),
                    FVector::DotProduct(normal,View.GetViewUp()),FVector::DotProduct(normal,toEye)));
                continue;
            }
            if(!project(pane.Position,center)||!project(pane.Position+pane.HalfWidth,right)||
               !project(pane.Position-pane.HalfWidth,left)||!project(pane.Position+pane.HalfHeight,high)||
               !project(pane.Position-pane.HalfHeight,low))continue;
            auto a=(right-left)*.5;
            auto b=(low-high)*.5;
            double w=a.Size(),h=b.Size();
            if(w<1.8||h<1.8||!FMath::IsFinite(w+h))continue;
            const FVector2D extent(FMath::Abs(a.X)+FMath::Abs(b.X),FMath::Abs(a.Y)+FMath::Abs(b.Y));
            if(pane.Kind==EKind::InkMask){
                Masks.Add(FVector4f(center.X,center.Y,extent.X+3.,extent.Y+3.));
                continue;
            }
            const FVector2D horizontal=(left+right)*.5-center,vertical=(high+low)*.5-center;
            const bool bPanel=pane.Kind==EKind::Panel;
            if(!Visible.LensFits(center.X,center.Y,extent.X,extent.Y,
                    FMath::Max(FMath::Abs(horizontal.X),FMath::Abs(vertical.X)),
                    FMath::Max(FMath::Abs(horizontal.Y),FMath::Abs(vertical.Y)),bPanel))continue;
            const FVector2D span=extent+FVector2D(28.,28.);
            // TIntRect::IsEmpty only detects a point. A wholly offscreen
            // panel can clip to a horizontal line beyond the texture.
            const auto Shape=Visible.Crop(center.X-span.X,center.Y-span.Y,center.X+span.X,center.Y+span.Y);
            if(!Visible.Contains(Shape))continue;
#if defined(SAO_SYSTEM_HOVER)
            if(pane.Interaction && pane.Interaction<SAO_CONTROL_CAPACITY && Areas.Num()<64 &&
               FMath::IsFinite(pane.Radius) && (bPanel || pane.Kind==EKind::HoverOnly)){
                const double sx=2./Eye.Width(),sy=-2./Eye.Height();
                Areas.Add(FArea{float((center.X-Eye.Min.X)*sx-1.),float((center.Y-Eye.Min.Y)*sy+1.),
                    float(a.X*sx),float(a.Y*sy),float(b.X*sx),float(b.Y*sy),float(w),float(h),
                    FMath::Clamp(pane.Radius,0.f,1.f)*float(FMath::Min(w,h)),pane.Interaction});
            }
#endif
            if(pane.Kind==EKind::HoverOnly)continue;
            Crop.Include(Shape);
            Data.Add(FVector4f(center.X,center.Y,w,h));
            Data.Add(FVector4f(a.X,a.Y,b.X,b.Y));
            Data.Add(FVector4f(float(pane.Kind),pane.Radius,pane.Focus,pane.Strength));
            Data.Add(FVector4f(pane.Phase,0,0,0));
        }
#if defined(SAO_SYSTEM_HOVER)
        // The tracking pass has no colour/depth dependencies. Keep it even when
        // there is no glass, and queue its payload ahead of the same RHI present.
        const unsigned Frame=View.Family->FrameNumber;
        const int EyeIndex=View.StereoViewIndex;
        SAOSurface::Eye Projection;
        if(Current.Surface){
            const auto Base=View.WorldToScreen(Current.Base);
            const FVector4 cols[]={View.WorldToScreen(Current.Base+Current.Right)-Base,
                View.WorldToScreen(Current.Base+Current.Forward)-Base,
                View.WorldToScreen(Current.Base+Current.Up)-Base,Base};
            for(int i=0;i<4;++i){
                const auto& v=cols[i];auto* column=Projection.matrix+i*4;
                column[0]=float(v.X);column[1]=float(v.Y);column[2]=float(v.Z);column[3]=float(v.W);
            }
            // Build the inverse in double precision before reducing to
            // centimetres relative to the confirmed point on the floor.
            const auto& inverse=View.ViewMatrices.GetClipToWorld();
            for(int i=0;i<4;++i){
                auto* column=Projection.relative+i*4;
                const double w=inverse.M[i][3];
                column[0]=float((inverse.M[i][0]-Current.Foot.X*w)*.01);
                column[1]=float((inverse.M[i][1]-Current.Foot.Y*w)*.01);
                column[2]=float((inverse.M[i][2]-Current.Foot.Z*w)*.01);
                column[3]=float(w);
            }
        }
        Graph.AddPass(RDG_EVENT_NAME("SAO.TrackingAreas"),ERDGPassFlags::None,
            [Frame,EyeIndex,Projection,Sheet=Current.Surface,Areas=MoveTemp(Areas)](FRHICommandListImmediate& Cmd){
                Cmd.EnqueueLambda([Frame,EyeIndex,Projection,Sheet,Areas](FRHICommandListBase&){
                    SAOHoverEye(Frame,EyeIndex,Areas.GetData(),Areas.Num(),Projection,Sheet);
                });
            });
#endif
        if(Data.IsEmpty() || !Visible.Contains(Crop) || !Texture.Contains(Crop))return;
        const FIntRect Box(Crop.Left,Crop.Top,Crop.Right,Crop.Bottom);
#if !UE_BUILD_SHIPPING
        static bool bLogged[3]={};
        const int LogIndex=FMath::Clamp(View.StereoViewIndex+1,0,2);
        if(!bLogged[LogIndex]){
            bLogged[LogIndex]=true;
            UE_LOG(LogTemp,Display,TEXT("SAO_LENS bounds=2 eye=%d texture=%dx%d viewport=[%d,%d,%d,%d] crop=[%d,%d,%d,%d]"),
                   View.StereoViewIndex,Texture.Right,Texture.Bottom,Visible.Left,Visible.Top,Visible.Right,Visible.Bottom,
                   Crop.Left,Crop.Top,Crop.Right,Crop.Bottom);
        }
#endif
        const int Num=Data.Num()/4;
        Data.Append(Masks);
        FRDGBufferRef Buffer=CreateStructuredBuffer(Graph,TEXT("SAO.OpticalShapes"),Data);
        auto SourceDesc=FRDGTextureDesc::Create2D(Box.Size(),Target->Desc.Format,FClearValueBinding::None,
            TexCreate_ShaderResource | (Target->Desc.Flags & TexCreate_SRGB));
        FRDGTextureRef Backdrop=Graph.CreateTexture(SourceDesc,TEXT("SAO.PerEyeCopy"));
        FRHICopyTextureInfo Copy;
        Copy.SourcePosition=FIntVector(Box.Min.X,Box.Min.Y,0);
        Copy.Size=FIntVector(Box.Width(),Box.Height(),1);
        AddCopyTexturePass(Graph,Target,Backdrop,Copy);
        auto* Params=Graph.AllocParameters<FLensPass>();
        Params->VS.SAOGeometry=Graph.CreateSRV(Buffer);
        Params->PS.SAOGeometry=Params->VS.SAOGeometry;
        Params->PS.SAOMaskRange=FIntPoint(Num*4,Data.Num());
        Params->VS.SAORect=FVector4f(Eye.Min.X,Eye.Min.Y,2.f/Eye.Width(),-2.f/Eye.Height());
        Params->PS.SAOImage=Backdrop;
        Params->PS.SAODepth=SceneDepth?SceneDepth:Backdrop;
        Params->PS.View=View.ViewUniformBuffer;
        Params->PS.SAOEye=FVector4f(Eye.Min.X,Eye.Min.Y,1.f/Eye.Width(),1.f/Eye.Height());
        Params->PS.SAOLinear=TStaticSamplerState<SF_Bilinear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
        Params->PS.SAOCrop=FVector4f(Box.Min.X,Box.Min.Y,1.f/Box.Width(),1.f/Box.Height());
        Params->RenderTargets[0]=FRenderTargetBinding(Target,ERenderTargetLoadAction::ELoad);
        auto* Map=GetGlobalShaderMap(View.GetFeatureLevel());
        TShaderMapRef<FPaneVS> VS(Map);
        TShaderMapRef<FPanePS> PS(Map);
        Graph.AddPass(RDG_EVENT_NAME("SAO.Glass %d",Num),Params,ERDGPassFlags::Raster,
            [=](FRHICommandList& Cmd){
                FGraphicsPipelineStateInitializer State;
                Cmd.ApplyCachedRenderTargets(State);
                State.DepthStencilState=TStaticDepthStencilState<false,CF_Always>::GetRHI();
                State.BlendState=TStaticBlendState<CW_RGB>::GetRHI();
                State.RasterizerState=TStaticRasterizerState<FM_Solid,CM_None>::GetRHI();
                State.PrimitiveType=PT_TriangleList;
                State.BoundShaderState.VertexDeclarationRHI=GEmptyVertexDeclaration.VertexDeclarationRHI;
                State.BoundShaderState.VertexShaderRHI=VS.GetVertexShader();
                State.BoundShaderState.PixelShaderRHI=PS.GetPixelShader();
                SetGraphicsPipelineState(Cmd,State,0);
                Cmd.SetViewport(Eye.Min.X,Eye.Min.Y,0,Eye.Max.X,Eye.Max.Y,1);
                SetShaderParameters(Cmd,VS,VS.GetVertexShader(),Params->VS);
                SetShaderParameters(Cmd,PS,PS.GetPixelShader(),Params->PS);
                Cmd.DrawPrimitive(0,2*Num,1);
            });
    }
};
class FLayer final : public ILayer {
public:
    TSharedPtr<FObserver,ESPMode::ThreadSafe> Observer;
    FLayer():Observer(FSceneViewExtensions::NewExtension<FObserver>()){}
    bool HasSpellDepth()const override{return Observer->ReadableDepth.Load();}
    bool CompositesGlass() const override {
#if defined(SAO_SYSTEM_HOVER)
        return true;
#else
        return false;
#endif
    }
    void Submit(TArray<FPane>&& Items,FPresentation Presentation) override {
        FScopeLock Lock(&Observer->Guard);
        Observer->Published=MoveTemp(Items);Observer->Pending=MoveTemp(Presentation);
    }
};
TSharedPtr<ILayer> Create(){return MakeShared<FLayer>();}
}
IMPLEMENT_MODULE(FDefaultModuleImpl,AincradOptics)
