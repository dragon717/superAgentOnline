// Run the shipping Metal source and the actual visionOS atlas on a Mac GPU.
// The backdrop can be a still of our own field or a high-frequency test chart.
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#include "SurfaceRenderer.h"
#include "Play/GlassSurface.h"
#include "Play/HudInk.h"
#include <cassert>
#include <iostream>
#include <string>
using namespace ain;
using namespace ain::play;
namespace {
constexpr int W=1280,H=1024,Wide=2*W;
using Pixels=std::vector<uint8_t>;
NSURL* url(const std::string& p){return [NSURL fileURLWithPath:[NSString stringWithUTF8String:p.c_str()]];}
void write(const std::string& file,const Pixels& p,int width=W,int height=H,int stride=Wide){
    auto space=CGColorSpaceCreateDeviceRGB();
    auto src=CGDataProviderCreateWithData(nullptr,p.data(),p.size(),nullptr);
    auto image=CGImageCreate(width,height,8,32,stride*4,space,
        uint32_t(kCGImageAlphaPremultipliedFirst)|uint32_t(kCGBitmapByteOrder32Little),src,nullptr,false,kCGRenderingIntentDefault);
    auto output=CGImageDestinationCreateWithURL((__bridge CFURLRef)url(file),CFSTR("public.png"),1,nullptr);
    assert(image && output);
    CGImageDestinationAddImage(output,image,nullptr);assert(CGImageDestinationFinalize(output));
    CGImageRelease(image);CGColorSpaceRelease(space);CGDataProviderRelease(src);CFRelease(output);
}
struct Test {
    std::string folder;
    id<MTLDevice> gpu=MTLCreateSystemDefaultDevice();
    id<MTLCommandQueue> q;
    id<MTLTexture> world,draw,z,sceneDepth,areas;
    id<MTLBuffer> distances;
    SAOSurface::Renderer renderer;
    SAOSurface::Eye views[2]{};
    MTLViewport vp[2]={{0,0,W,H,0.,1.},{W,0,W,H,0.,1.}};
    ain::display::InkMap map;
    Pixels pixels,ids,base;
    double gpuTime=0;
    int count=0;
    double clearDepth=.002;
    void start(const char* output,const char* backdrop){
        folder=output;
        assert(gpu);
        q=[gpu newCommandQueue];
        NSError* error=nil;
        auto lib=[gpu newLibraryWithURL:url(folder+"/Handle.metallib") error:&error];
        if(error)NSLog(@"%@",error);
        assert(lib);
        auto texture=[&](MTLPixelFormat f,bool depth=false){
            auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:Wide height:H mipmapped:false];
            d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
            d.storageMode=depth?MTLStorageModePrivate:MTLStorageModeShared;
            return [gpu newTextureWithDescriptor:d];
        };
        world=texture(MTLPixelFormatBGRA8Unorm_sRGB);
        draw=texture(world.pixelFormat);
        z=texture(MTLPixelFormatDepth32Float_Stencil8,true);
        sceneDepth=texture(MTLPixelFormatDepth32Float_Stencil8,true);
        distances=[gpu newBufferWithLength:Wide*H*4 options:MTLResourceStorageModeShared];
        areas=texture(MTLPixelFormatR8Uint);
        assert(world && draw && z && areas && distances);
        assert(renderer.configure(lib,draw.pixelFormat,z.pixelFormat,areas.pixelFormat) && renderer.tracking);
        map.prepare(2048,1152,true);
        pixels.resize(Wide*H*4);ids.resize(Wide*H);base.resize(pixels.size());
        if(backdrop){
            auto source=CGImageSourceCreateWithURL((__bridge CFURLRef)url(backdrop),nullptr);
            auto img=CGImageSourceCreateImageAtIndex(source,0,nullptr);assert(img);
            auto cs=CGColorSpaceCreateDeviceRGB();
            auto canvas=CGBitmapContextCreate(base.data(),Wide,H,8,Wide*4,cs,
                uint32_t(kCGImageAlphaPremultipliedFirst)|uint32_t(kCGBitmapByteOrder32Little));
            for(int j=0;j<2;j++){
                CGContextSaveGState(canvas);
                CGContextClipToRect(canvas,CGRectMake(W*j,0,W,H));
                double width=std::max(double(W),H*double(CGImageGetWidth(img))/CGImageGetHeight(img));
                CGContextDrawImage(canvas,CGRectMake(W*j+.5*(W-width),0,width,H),img);
                CGContextRestoreGState(canvas);
            }
            CGImageRelease(img);CFRelease(source);CGContextRelease(canvas);CGColorSpaceRelease(cs);
        }else for(int y=0;y<H;y++)for(int x=0;x<Wide;x++){
            const int n=4*(x+Wide*y);
            const int k=((x/5)^(y/5))&1;
            base[n]=uint8_t(k?64:185);
            base[n+1]=uint8_t(k?87:202);
            base[n+2]=uint8_t(k?35:160);
            base[n+3]=255;
        }
        [world replaceRegion:MTLRegionMake2D(0,0,Wide,H) mipmapLevel:0 withBytes:base.data() bytesPerRow:Wide*4];
        auto cmd=[q commandBuffer];
        auto p=[MTLRenderPassDescriptor renderPassDescriptor];
        p.depthAttachment.texture=sceneDepth;p.depthAttachment.loadAction=MTLLoadActionClear;
        p.depthAttachment.clearDepth=.01;p.depthAttachment.storeAction=MTLStoreActionStore;
        auto clear=[cmd renderCommandEncoderWithDescriptor:p];[clear endEncoding];
        [cmd commit];[cmd waitUntilCompleted];assert(!cmd.error);
    }
    SAOSurface::Frame sheet(const Interface& ui,const Session& s){
        SAOSurface::Frame f;
        map.typeset(ui,s,true);
        auto text=std::make_shared<SAOSurface::Ink>();
        text->width=map.width;text->height=map.height;text->letters=map.letters;
        map.exportBGRA(text->bgra);
        f.mesh=glass::surface(ui);f.ink=text;
        f.blur=ui.settings.blur;f.blurMix=ui.settings.blurMix;
#if !defined(SAO_INK_REFERENCE)
        glass::setTint(f,s.kept.glass);
#endif
        f.portal=s.mode!=Entry::Field;f.arriving=s.mode==Entry::Starting;
        f.phase=s.arrival.phase;f.sky=s.arrival.sky();f.radius=s.arrival.radius();f.width=s.arrival.width();
        return f;
    }
    void camera(const Interface& ui,const Session& s,double shift=0,double pitch=-.115,double focus=900.,double yaw=0.){
        for(int eye=0;eye<2;eye++){
            V origin=s.head()+X*(shift+(eye?.032:-.032))+Y*(std::abs(shift)*.33);
            V north=turn(unit(V{-shift,.48,pitch*.48}),yaw),east=unit(cross(north,Z)),up=unit(cross(east,north));
            auto column=[&](V dir,int i){
                auto& a=views[eye].matrix;
                a[i*4]=2.*focus/W*dot(dir,east);a[i*4+1]=2.*focus/H*dot(dir,up);
                a[i*4+2]=i==3?.1:0.;a[i*4+3]=dot(dir,north);
            };
            column(ui.plane.r.x,0);column(ui.plane.r.y,1);column(ui.plane.r.z,2);column(ui.plane.p-origin,3);
            auto inverse=[&](int i,V dir,double w){
                auto* a=views[eye].relative+4*i;
                a[0]=dir.x;a[1]=dir.y;a[2]=dir.z;a[3]=w;
            };
            inverse(0,east*(W*.5/focus),0.);
            inverse(1,up*(H*.5/focus),0.);
            inverse(2,origin*10.,10.);
            inverse(3,north,0.);
        }
    }
    void render(const SAOSurface::Frame& f,const std::string& name="",bool direct=false){
        auto cmd=[q commandBuffer];
        if(!direct){
            auto copy=[cmd blitCommandEncoder];
            [copy copyFromTexture:world toTexture:draw];[copy endEncoding];
        }
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
        pass.depthAttachment.texture=z;pass.depthAttachment.loadAction=MTLLoadActionClear;
        pass.depthAttachment.clearDepth=clearDepth;pass.depthAttachment.storeAction=MTLStoreActionStore;
        auto clear=[cmd renderCommandEncoderWithDescriptor:pass];[clear endEncoding];
        assert(renderer.encode(cmd,world,sceneDepth,draw,z,f,views,vp,2,direct));
        auto idsPass=[MTLRenderPassDescriptor renderPassDescriptor];
        auto a=idsPass.colorAttachments[0];a.texture=areas;a.loadAction=MTLLoadActionClear;a.storeAction=MTLStoreActionStore;
        idsPass.depthAttachment.texture=z;
        idsPass.depthAttachment.loadAction=MTLLoadActionLoad;
        idsPass.depthAttachment.storeAction=MTLStoreActionStore;
        auto region=[cmd renderCommandEncoderWithDescriptor:idsPass];
        uint32_t values[Interface::maxControl];
        for(unsigned k=0;k<Interface::maxControl;k++)values[k]=k;
        if(f.mesh && !f.mesh->indices.empty())for(int eye=0;eye<2;eye++){
            [region setViewport:vp[eye]];
            [region setScissorRect:MTLScissorRect{NSUInteger(W*eye),0,W,H}];
            renderer.drawIDs(region,SAOSurface::parameters(views[eye],f,vp[eye]),values);
        }
        [region endEncoding];
        auto read=[cmd blitCommandEncoder];
        [read copyFromTexture:z sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
                  sourceSize:MTLSizeMake(Wide,H,1) toBuffer:distances destinationOffset:0
                  destinationBytesPerRow:Wide*4 destinationBytesPerImage:Wide*H*4 options:MTLBlitOptionDepthFromDepthStencil];
        [read endEncoding];
        [cmd commit];[cmd waitUntilCompleted];
        if(cmd.error)NSLog(@"%@",cmd.error);assert(!cmd.error);
        gpuTime+=cmd.GPUEndTime-cmd.GPUStartTime;++count;
        [draw getBytes:pixels.data() bytesPerRow:Wide*4 fromRegion:MTLRegionMake2D(0,0,Wide,H) mipmapLevel:0];
        [areas getBytes:ids.data() bytesPerRow:Wide fromRegion:MTLRegionMake2D(0,0,Wide,H) mipmapLevel:0];
        if(!name.empty()){
            write(folder+"/"+name+".png",pixels);
            if(name=="side" || name=="room" || name=="sliders-right" || name=="slider-mid")write(folder+"/"+name+"-pair.png",pixels,Wide);
        }
    }
    void verify(const SAOSurface::Frame& f){
        int coverage=0,active=0,escaped=0;
        auto depth=static_cast<const float*>(distances.contents);
        for(int k=0;k<Wide*H;k++){
            if(depth[k]>.003f)coverage++;
            if(ids[k])++active;
            bool change=memcmp(pixels.data()+k*4,base.data()+k*4,3)!=0;
            if((change || ids[k]) && depth[k]<.003f)++escaped;
        }
        if(escaped || coverage<=100 || active<=50)fprintf(stderr,"FAIL coverage=%d hover=%d escaped=%d\n",coverage,active,escaped);
        assert(coverage>100 && escaped==0 && active>50);
        for(const auto& item:f.mesh->tiles)if(item.interaction>0)assert(item.interaction<Interface::maxControl);
        printf("  covered=%d hover=%d leaked=%d\n",coverage,active,escaped);
    }
};
}
#if !defined(SAO_ENTRY_REEL)
int main(int argc,char** argv){@autoreleasepool {
    assert(argc>=2);
    Test t;t.start(argv[1],argc>2?argv[2]:nullptr);
    Session s;Interface ui;s.arrival.enabled=true;
    ui.draw(s);s.elapsed+=.9;ui.draw(s);t.camera(ui,s,0.,0.);
    auto f=t.sheet(ui,s);
    const auto depth=static_cast<const float*>(t.distances.contents);
    // Replace every world pixel and vary the head pose. No virtual colour
    // may survive behind or inside the glass until the user confirms.
    Pixels contrast=t.base;
    for(auto& x:contrast)x=uint8_t(255-x);
    auto backdrop=[&](const Pixels& p){
        [t.world replaceRegion:MTLRegionMake2D(0,0,Wide,H) mipmapLevel:0 withBytes:p.data() bytesPerRow:Wide*4];
    };
    // If one eye arrives late, never reopen the room. A deliberate return to
    // the entry menu must still restore true passthrough.
    SAOSurface::Immersion immersion;
    SAOSurface::Frame scene;
    assert(!immersion.update(&scene,false) && !immersion.field);
    assert(immersion.update(&scene,true) && immersion.field);
    assert(!immersion.update(nullptr,false) && immersion.field);
    scene.portal=true;
    assert(!immersion.update(&scene,false) && immersion.field);
    assert(immersion.update(&scene,true) && !immersion.field);
    scene.arriving=true;
    assert(!immersion.update(&scene,true) && !immersion.field);
    scene.portal=scene.arriving=false;
    // Poison the source alpha, and make the last column of each view the
    // opposite colour. There must be no interpolation between eyes.
    Pixels diagonal=t.base;
    for(int y=0;y<H;y++)for(int x=0;x<Wide;x++){
        auto* px=&diagonal[(y*Wide+x)*4];
        px[0]=x>=W?255:0;px[1]=(x%W>=y/2+104)?245:12;px[2]=x<W?255:0;px[3]=0;
    }
    backdrop(diagonal);
    t.render(scene);
    for(int i=0;i<Wide*H;i++){
        assert(t.pixels[i*4+3]==255 && !memcmp(&t.pixels[i*4],&diagonal[i*4],3));
        assert(std::abs(depth[i]-t.clearDepth)<.00001);
    }
    t.render(scene,"",true);
    int softened=0;
    for(int y=0;y<H;y++)for(int x=0;x<Wide;x++){
        const int i=y*Wide+x;
        const auto* dst=&t.pixels[i*4];const auto* src=&diagonal[i*4];
        assert(dst[3]==255 && dst[0]==src[0] && dst[2]==src[2]);
        assert(std::abs(depth[i]-t.clearDepth)<.00001);
        if(std::abs(dst[1]-src[1])>1){
            assert(std::abs((x%W)-y/2-104)<=1);
            assert(dst[1]>12 && dst[1]<245);++softened;
        }
    }
    assert(softened>H);
    printf("PASS mixed/field lifecycle, missing eye, RGB/alpha/depth and stereo edges (%d edge samples)\n",softened);
    backdrop(t.base);
    for(Page page:{Page::Start,Page::Hold}){
        s.page=page;s.mode=page==Page::Start?Entry::Idle:Entry::Paused;
        ui.draw(s);s.elapsed+=.85;ui.draw(s);f=t.sheet(ui,s);
        for(double shift:{-.16,0.,.19}){
            t.camera(ui,s,shift,0.);
            t.render(f,shift==0.?(page==Page::Start?"room":"resume"):"");
            auto before=t.pixels;auto ids=t.ids;
            for(int eye=0;eye<2;eye++){
                int button=0;
                for(int y=0;y<H;y++)for(int x=0;x<W;x++){
                    const int k=eye*W+x+Wide*y;
                    button+=t.ids[k]==3;
                    if(depth[k]==0.)assert(t.pixels[k*4+3]==0 && t.ids[k]==0);
                    if(std::hypot(x-W*.5,y-H*.5)<80.)assert(depth[k]==0. && t.pixels[k*4+3]==0);
                }
                assert(button>100);
            }
            backdrop(contrast);t.render(f);
            assert(before==t.pixels && ids==t.ids);
            backdrop(t.base);
        }
    }
    t.camera(ui,s,0.,0.);
    f.mesh.reset();f.ink.reset();
    t.render(f);
    for(int i=0;i<Wide*H;i++)assert(t.pixels[i*4+3]==0 && depth[i]==0. && t.ids[i]==0);
    puts("PASS room only on launch and resume, two eyes x three poses, no world contribution behind the glass");
    int last=-1;f.arriving=true;
    for(double phase:{0.,.15,.38,.43,.45,.49,.60,.88,1.}){
        s.arrival.phase=phase;f.sky=s.arrival.sky();f.phase=phase;f.radius=s.arrival.radius();f.width=s.arrival.width();
        t.render(f,phase==.45?"grid":phase==1?"field":"");
        int visible=0,zero=0;
        for(int i=0;i<Wide*H;i++){
            if(t.pixels[4*i+3]==255)++visible;
            if(t.pixels[4*i+3]==0){++zero;assert(depth[i]==0);}
        }
        if(phase==1.)assert(visible==Wide*H);
        // A wall at ten metres stays in the room until the ground front
        // reaches it, even in the dead centre of both views.
        if(phase<=.38)assert(zero==Wide*H);
        if(phase>=.60)assert(visible==Wide*H);
        assert(visible>=last);last=visible;
        printf("phase=%.2f room=%d field=%d\n",phase,zero,visible);
    }
    s.mode=Entry::Field;
    auto show=[&](Page page,int tab,const std::string& name){
        ui.gmTab=tab;s.gmOpen=page==Page::Hidden && name.find("gm-")==0;s.page=page;ui.draw(s);s.elapsed+=1.;ui.draw(s);t.camera(ui,s);
        auto sheet=t.sheet(ui,s);
        t.render(sheet,name);t.verify(sheet);return sheet;
    };
    ui.trouble.reason=waypoint::Trouble::Slow;
    show(Page::Hidden,0,"unstuck");
    assert(ui.ready(waypoint::Alert) && ui.ready(waypoint::Dismiss));
    ui.trouble.reason=waypoint::Trouble::None;
    auto spells=show(Page::Spells,0,"spells");
    auto blurred=t.pixels;auto region=t.ids;
    f=spells;f.blur=0.;t.render(f,"no-blur");assert(region==t.ids);
    int changes=0;auto nmask=std::count_if(f.ink->letters.begin(),f.ink->letters.end(),[](int x){return x>2;});
    for(int j=0;j<Wide*H;j++)if(memcmp(&blurred[j*4],&t.pixels[j*4],3)){
        assert(t.ids[j]<10 || t.ids[j]>13); // no blur on the pictogram rail
        ++changes;
    }
    printf("letters=%td blur-only pixels=%d\n",nmask,changes);assert(changes>500 && nmask>2500);
    for(double side:{-.21,-.12,.14,.25}){
        t.camera(ui,s,side);t.render(spells,side==.25?"side":"");t.verify(spells);
    }
    show(Page::Appearance,0,"settings");
    auto glassTable=show(Page::Hidden,0,"gm-glass");
    // Light changes must affect glass colour, never geometry, alpha or tracking IDs.
    auto unlit=t.pixels;auto tracked=t.ids;auto lit=glassTable;
    lit.sun[1]=-.8f;lit.sun[2]=.6f;lit.sun[3]=1.f;
    t.render(lit,"gm-lit",true);
    assert(t.ids==tracked);
    int litPixels=0;
    for(int i=0;i<Wide*H;i++){
        assert(t.pixels[i*4+3]==unlit[i*4+3]);
        if(depth[i]>.003f && memcmp(&t.pixels[4*i],&unlit[4*i],3))++litPixels;
    }
    assert(litPixels>5000);
    printf("PASS glass sun response %d pixels, constant alpha and control IDs\n",litPixels);
    for(double shift:{-.25,.25}){
        t.camera(ui,s,shift);
        t.render(glassTable,shift<0?"sliders-left":"sliders-right");
        t.verify(glassTable);
    }
    t.camera(ui,s,.17);
    assert(ui.beginSlider(0,31,121));
    for(double amount:{0.,.5,1.}){
        Command move;
        const auto& control=*ui.panel(121);
        ui.hold(121);ui.changeFocus(121,s.elapsed);
        assert(ui.slideX(move,control.x+control.rail.half*(2.*amount-1.)));
        s.elapsed+=.15;ui.draw(s);
        auto dragging=t.sheet(ui,s);
        t.render(dragging,amount==0?"slider-min":amount==1?"slider-max":"slider-mid");t.verify(dragging);
    }
    ui.endMove();ui.beginInput();ui.changeFocus(-1,s.elapsed);
    show(Page::Hidden,1,"gm-hands");show(Page::Hidden,2,"gm-entry");
    // Render the merged toolbar at device projection. The final environment
    // page must display the stereo hint in place of a desktop FOV rail.
    for(int group:{-1,0,7,9}){
        ui.environmentPage=group;
        show(Page::Hidden,environmentTab,"gm-environment-"+std::to_string(group));
        if(group==9)assert(!ui.panel(121) && ui.panel(166));
    }
    ui.environmentPage=-1;
    for(int group:{2,6,7}){
        ui.residents.group=group;
        show(Page::Hidden,Interface::faceTab,"gm-resident-"+std::to_string(group));
    }
    ui.residents.group=0;
    auto actions=show(Page::Actions,0,"actions");
    t.clearDepth=.91;t.render(actions);
    assert(t.pixels==t.base && std::none_of(t.ids.begin(),t.ids.end(),[](int x){return x!=0;}));
    t.clearDepth=.002;t.render(actions);
    auto before=t.pixels;
    for(int i=0;i<4;i++){
        for(int step=0;step<(i==2?14:25);step++){
            s.elapsed+=1./90.;ui.beginInput();
            ui.changeFocus(i==3?-1:17,s.elapsed);
            if(i==1)ui.hold(17);
            ui.draw(s);
        }
        t.render(t.sheet(ui,s),i==0?"focus":i==1?"pressed":i==2?"spring":"rest");
        t.verify(actions);
        assert(before!=t.pixels);
        before=t.pixels;
    }
    t.render(actions);assert(t.pixels==before);
    puts("PASS occluder blocks both lens and automatic hover; focus, held press, rebound and exact idle return");
    show(Page::Satchel,0,"satchel");
    using Cue=GripGuide::Cue;
    for(auto cue:{Cue::FindHand,Cue::LooseGrip,Cue::Calibrating,Cue::Push,Cue::Moved}){
        ui.gripGuide.show(cue,s.elapsed,.65);ui.gripGuide.done=cue==Cue::Moved;
        show(Page::Hidden,0,"guide-"+std::to_string(int(cue)));
    }
    // The map sidebar has a separate glass surface and hit regions.
    // Check the exact interaction ID written by the GPU in each eye.
    s.page=Page::Hidden;s.mapOpen=s.gmOpen=true;ui.gmTab=3;
    s.player.yaw=0.;ui.settings.reach=.48;ui.windows={};ui.draw(s);
    // Deliberately non-round timing samples make clipping or atlas overlap visible.
    for(int k=0;k<50;k++)ui.timing.sample(k/59.,6.3,4.2,1.4,12.7);
    int checks=0;
    auto checkWindow=[&](const std::string& name,double shift){
        const auto layer=s.mapLast?ArmWindows::Map:ArmWindows::GM;
        const auto& window=ui.windows.get(layer);
        assert(window.open && ui.windows.stacked && !ui.ready(s.mapLast?53:36));
        t.camera(ui,s,shift,-.14,710.,window.yaw);
        auto drawn=t.sheet(ui,s);t.render(drawn,name);t.verify(drawn);
        int glass=0;
        for(auto& tile:drawn.mesh->tiles)if(tile.kind==4.f)++glass;
        assert(glass==(layer==ArmWindows::Map?3:2));
        for(int i=0;i<ui.count;i++){
            const auto& p=ui.panels[i];const int id=p.id;
            if(!Interface::control(id) || ArmWindows::layer(id)!=layer)continue;
            const auto q=ui.position(id,p.x,p.y+p.rail.y,p.lift+.007);
            assert(ui.selectTip(q)==id);
            const auto local=ui.plane.local(q);
            for(int eye=0;eye<2;eye++){
                const auto* m=t.views[eye].matrix;
                auto proj=[&](int j){return m[j]*local.x+m[4+j]*local.y+m[8+j]*local.z+m[12+j];};
                const int x=int((1.+proj(0)/proj(3))*W*.5),y=int((1.-proj(1)/proj(3))*H*.5);
                if(!(x>4 && x<W-4 && y>4 && y<H-4))
                    fprintf(stderr,"offscreen window=%s eye=%d id=%d pixel=%d,%d depth=%.3f\n",name.c_str(),eye,id,x,y,ui.windows.radius);
                assert(x>4 && x<W-4 && y>4 && y<H-4);
                assert(t.ids[y*Wide+eye*W+x]==unsigned(id));++checks;
            }
        }
        assert(std::none_of(t.ids.begin(),t.ids.end(),[&](unsigned id){
            return id && ArmWindows::layer(id)!=ArmWindows::Book && ArmWindows::layer(id)!=layer;
        }));
    };
    for(int id:{36,53}){
        s.act(id==36?Order::Map:Order::GM);ui.draw(s);
        checkWindow(id==36?"map":"items",0.);
        if(id==36){
            Command press;
            assert(ui.accept(press,waypoint::Directory,InputType::SpatialTap,s.elapsed));
            s.elapsed+=.27;ui.draw(s);
            checkWindow("waypoints",0.);
            assert(ui.chart.drawer==LiveMap::Drawer::Shrines && ui.ready(waypoint::First) && ui.ready(waypoint::Fly-1));
            assert(!ui.ready(waypoint::Rescue) && !ui.ready(92) && ui.ready(32));
            assert(ui.accept(press,waypoint::People,InputType::SpatialTap,s.elapsed));
            s.elapsed+=.27;ui.draw(s);checkWindow("map-people",0.);
            assert(ui.ready(waypoint::Marker+LiveMap::Scout-1));
            assert(ui.accept(press,waypoint::People,InputType::SpatialTap,s.elapsed));
            s.elapsed+=.27;ui.draw(s);
            assert(ui.accept(press,waypoint::Directory,InputType::SpatialTap,s.elapsed));
            s.elapsed+=.27;ui.draw(s);
            assert(ui.accept(press,waypoint::Directory,InputType::SpatialTap,s.elapsed));
            s.elapsed+=.27;ui.draw(s);
        }
        const int handle=id==36?ArmWindows::mapGrip:ArmWindows::gmGrip;
        const auto& bar=*ui.panel(handle);
        auto start=ui.position(handle,bar.x,bar.y,.005)-ui.windows.base;
        assert(ui.beginMove(id==36?left:right,start,2079,handle));
        ui.moveTo(turn(start,id==36?-.125:.078)-Z*.014);
        ui.endMove();s.elapsed+=.1;ui.draw(s);
        checkWindow(id==36?"map-drag":"gm-drag",0.);
        checkWindow("",-.033);checkWindow("",.033);
        const auto layer=ArmWindows::layer(id);
        ui.windows.push(layer,.14);ui.draw(s);
        checkWindow(id==36?"map-far":"gm-far",.02);
        ui.windows.push(layer,-.20);ui.draw(s);
        checkWindow(id==36?"map-near":"gm-near",-.02);
        ui.windows.push(layer,.06);ui.draw(s);
    }
    assert(ui.adjust(148));s.elapsed+=.2;ui.draw(s);checkWindow("gm-environment-hub",0.);
    for(int j=0;j<environmentPages;j++){
        assert(ui.adjust(149+j));s.elapsed+=.2;ui.draw(s);
        checkWindow("",j%2?.017:-.017);
        assert(ui.adjust(163));s.elapsed+=.2;ui.draw(s);
    }
    assert(ui.adjust(132));s.elapsed+=.2;ui.draw(s);
    for(int id:{136,137,138,139,140,141,146,147}){
        assert(ui.adjust(id));s.elapsed+=.2;ui.draw(s);checkWindow("",0.);
    }
    auto navigate=[&](int id){assert(ui.adjust(id));s.elapsed+=.23;ui.draw(s);};
    navigate(168);
    for(int region=0;region<5;region++){
        navigate(170+region);
        for(int p=0;p<ui.formPages();++p){
            checkWindow(region==3&&!p?"gm-af-brow":"",.01);
            navigate(176);
        }
    }
    navigate(169);
    for(int k=0;k<10;k++){
        navigate(182);navigate(187+k/2);navigate(202+k%2);
        checkWindow(k==0?"gm-render-index":"",-.017);
        navigate(192+k);assert(ui.lessonDesk.topic==11*k+1);
        checkWindow(k==0?"gm-render-view":"",.018);
    }
    for(int tab:{103,104,105}){
        assert(ui.adjust(tab));s.elapsed+=.2;ui.draw(s);
        checkWindow("",.018);
    }
    printf("PASS %d per-eye control IDs, front sheet and one toolbar, hidden controls excluded\n",checks);
    printf("PASS %d stereo pairs / actual Metal shader and projected mesh, %.2f ms Mac GPU incl. test copies\n",t.count,t.gpuTime*1000./t.count);
}}
#endif
