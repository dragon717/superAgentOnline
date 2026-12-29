// Standalone Mac evidence. These dispatches never run inside the main game
// or take over the user's display. Supply a fresh output directory.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <MetalFX/MetalFX.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "Play/RenderLab/Math.h"

namespace {
using namespace ain::lesson;
using Command=id<MTLCommandBuffer>;
using Texture=id<MTLTexture>;
using Draw=id<MTLRenderCommandEncoder>;
using Pipeline=id<MTLRenderPipelineState>;
using Buffer=id<MTLBuffer>;
using Bytes=std::vector<unsigned>;
constexpr unsigned W=640,H=320;
constexpr auto format=MTLPixelFormatRGBA8Unorm;
struct Config {float dial,seconds;unsigned mode,count;};
struct Particle {V2 p,v;};
static_assert(sizeof(Particle)==16&&sizeof(Config)==16);
static void verify(bool condition,NSString* message){
    if(!condition){std::fprintf(stderr,"FAIL %s\n",message.UTF8String);std::exit(2);}
}
struct Probe {
    id<MTLDevice> device=MTLCreateSystemDefaultDevice();
    id<MTLCommandQueue> queue=[device newCommandQueue];
    id<MTLLibrary> library;
    NSMutableDictionary* report=[NSMutableDictionary dictionary];
    NSMutableArray* experiments=[NSMutableArray array];
    NSString* out;
    double elapsed=0;
    Probe(NSString* path,NSString* target):out(target){
        verify(device&&queue,@"Metal device");
        NSError* error=nil;
        library=[device newLibraryWithURL:[NSURL fileURLWithPath:path] error:&error];
        verify(library!=nil,error.localizedDescription);
        report[@"device"]=device.name;
        report[@"os"]=NSProcessInfo.processInfo.operatingSystemVersionString;
        report[@"trials"]=experiments;
        report[@"clock"]=@"Median GPU command-buffer time after warm-up. No readback or image encoding.";
        verify([[NSFileManager defaultManager] createDirectoryAtPath:out withIntermediateDirectories:YES attributes:nil error:&error],error.localizedDescription);
    }
    id<MTLFunction> function(NSString* name){
        auto f=[library newFunctionWithName:name];verify(f!=nil,name);return f;
    }
    Pipeline build(NSString* vertex,NSString* fragment,unsigned samples=1){
        auto d=[MTLRenderPipelineDescriptor new];
        d.vertexFunction=function(vertex);d.fragmentFunction=function(fragment);
        d.rasterSampleCount=samples;d.colorAttachments[0].pixelFormat=format;
        NSError* e=nil;
        auto state=[device newRenderPipelineStateWithDescriptor:d error:&e];
        verify(state!=nil,e.localizedDescription);return state;
    }
    id<MTLComputePipelineState> kernel(NSString* name){
        NSError* e=nil;
        auto state=[device newComputePipelineStateWithFunction:function(name) error:&e];
        verify(state!=nil,e.localizedDescription);return state;
    }
    Texture image(int width=W,int height=H,unsigned samples=1,bool mip=false,MTLTextureUsage extra=MTLTextureUsageUnknown){
        auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:width height:height mipmapped:mip];
        d.storageMode=MTLStorageModePrivate;
        if(samples>1){d.textureType=MTLTextureType2DMultisample;d.sampleCount=samples;}
        d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead|extra;
        auto tex=[device newTextureWithDescriptor:d];verify(tex!=nil,@"Texture allocation");return tex;
    }
    template<class V>Buffer memory(const std::vector<V>& data){
        auto m=[device newBufferWithBytes:data.data() length:data.size()*sizeof(V) options:MTLResourceStorageModeShared];
        verify(m!=nil,@"Buffer allocation");return m;
    }
    Draw begin(Command cb,Texture dest,Pipeline pipeline,Texture resolve=nil){
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];auto color=pass.colorAttachments[0];
        color.texture=dest;color.loadAction=MTLLoadActionClear;
        color.clearColor=MTLClearColorMake(.044,.086,.134,1.);
        color.storeAction=resolve?MTLStoreActionMultisampleResolve:MTLStoreActionStore;
        if(resolve)color.resolveTexture=resolve;
        auto e=[cb renderCommandEncoderWithDescriptor:pass];
        [e setRenderPipelineState:pipeline];return e;
    }
    double submit(Command cb){
        [cb commit];[cb waitUntilCompleted];
        verify(cb.status==MTLCommandBufferStatusCompleted,cb.error.localizedDescription?:@"GPU execution");
        return 1000*(cb.GPUEndTime-cb.GPUStartTime);
    }
    template<class F>void run(F encode){
        std::array<double,9> samples{};
        for(int k=-2;k<int(samples.size());++k)@autoreleasepool{
            Command cb=[queue commandBuffer];encode(cb);
            const auto t=submit(cb);if(k>=0)samples[k]=t;
        }
        std::sort(samples.begin(),samples.end());
        elapsed=samples[4];verify(std::isfinite(elapsed)&&elapsed>=0,@"GPU timer");
    }
    Bytes read(Texture image0){
        const auto width=image0.width,height=image0.height;
        Bytes data(width*height);auto staging=memory(data);
        Command cb=[queue commandBuffer];
        auto copy=[cb blitCommandEncoder];
        [copy copyFromTexture:image0 sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
            sourceSize:MTLSizeMake(width,height,1) toBuffer:staging destinationOffset:0
            destinationBytesPerRow:width*4 destinationBytesPerImage:width*height*4];
        [copy endEncoding];submit(cb);
        std::memcpy(data.data(),staging.contents,data.size()*4);
        return data;
    }
    void store(NSString* stem,const Bytes& bytes,int width=W,int height=H){
        verify(bytes.size()==size_t(width*height),@"Image size");
        auto provider=CGDataProviderCreateWithData(nullptr,bytes.data(),bytes.size()*4,nullptr);
        auto colors=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto img=CGImageCreate(width,height,8,32,width*4,colors,
            static_cast<uint32_t>(kCGImageAlphaLast)|static_cast<uint32_t>(kCGBitmapByteOrder32Big),
            provider,nullptr,false,kCGRenderingIntentDefault);
        auto path=[out stringByAppendingPathComponent:[stem stringByAppendingString:@".png"]];
        auto file=CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:path],CFSTR("public.png"),1,nullptr);
        verify(img&&file,@"Image destination");CGImageDestinationAddImage(file,img,nullptr);
        verify(CGImageDestinationFinalize(file),path);CFRelease(file);
        CGImageRelease(img);CGColorSpaceRelease(colors);CGDataProviderRelease(provider);
    }
    NSMutableDictionary* item(int id0,NSString* name,NSString* key,const Bytes& bytes){
        NSString* file=[NSString stringWithFormat:@"%03d-%@",id0,key];
        store(file,bytes);
        auto varied=std::count_if(bytes.begin(),bytes.end(),[&](auto p){return p!=bytes[0];});
        verify(varied>50,@"Blank render");
        NSMutableDictionary* item=[@{@"id":@(id0),@"label":name,@"name":file,@"gpuMs":@(elapsed),@"pixels":@(varied)}mutableCopy];
        [experiments addObject:item];
        std::printf("%03d %-15s  %.4f ms  %ld px\n",id0,key.UTF8String,elapsed,long(varied));std::fflush(stdout);
        return item;
    }
    void save(){
        NSError* error=nil;
        NSData* data=[NSJSONSerialization dataWithJSONObject:report options:NSJSONWritingPrettyPrinted|NSJSONWritingSortedKeys error:&error];
        verify(data&&[data writeToFile:[out stringByAppendingPathComponent:@"metrics.json"] atomically:YES],error.localizedDescription?:@"Metrics file");
    }
    void rays(){
        verify(device.supportsRaytracing,@"Hardware ray queries unavailable");
        static_assert(sizeof(Vec)==12);
        std::vector<Vec> pos;
        auto triangle=[&](Vec p,Vec q,Vec r){pos.push_back(p);pos.push_back(q);pos.push_back(r);};
        triangle({-20,0,-4},{20,0,-4},{20,0,20});
        triangle({-20,0,-4},{20,0,20},{-20,0,20});
        for(unsigned sphere=0;sphere<2;sphere++){
            const float radius=sphere?.433f:.636f;
            Vec center(sphere?.674f:-.53f,radius,sphere?-.07f:.25f);
            auto vertex=[&](int k,int j){
                float pitch=(j/22.f-.5f)*piL,phi=k/44.f*tau;
                V2 ring=polar(phi,radius*cosine(pitch));
                return center+Vec(ring.x,radius*sine(pitch),ring.y);
            };
            for(int j=0;j<22;++j)for(int k=0;k<44;++k){
                auto p=vertex(k,j),q=vertex(k+1,j),r=vertex(k+1,j+1),s=vertex(k,j+1);
                if(j>0)triangle(p,q,r);if(j<21)triangle(p,r,s);
            }
        }
        auto vertices=memory(pos);
        auto geometry=[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
        geometry.vertexBuffer=vertices;geometry.vertexFormat=MTLAttributeFormatFloat3;geometry.vertexStride=sizeof(Vec);
        geometry.triangleCount=pos.size()/3;geometry.opaque=true;
        auto desc=[MTLPrimitiveAccelerationStructureDescriptor descriptor];
        desc.geometryDescriptors=@[geometry];
        auto sizes=[device accelerationStructureSizesWithDescriptor:desc];
        auto structure=[device newAccelerationStructureWithSize:sizes.accelerationStructureSize];
        auto scratch=[device newBufferWithLength:sizes.buildScratchBufferSize options:MTLResourceStorageModePrivate];
        auto cb=[queue commandBuffer];
        auto build=[cb accelerationStructureCommandEncoder];
        [build buildAccelerationStructure:structure descriptor:desc scratchBuffer:scratch scratchBufferOffset:0];
        [build endEncoding];submit(cb);
        auto trace=kernel(@"tracing");auto target=image(W,H,1,false,MTLTextureUsageShaderWrite);
        for(unsigned mode:{2u,3u}){
            Bytes base;
            for(int test=0;test<2;test++){
                Config config{mode==2?(test?4.f:0.f):3.f,0,mode,mode==3&&test?16u:1u};
                run([&](Command cmd){
                    auto enc=[cmd computeCommandEncoder];[enc setComputePipelineState:trace];
                    [enc setAccelerationStructure:structure atBufferIndex:0];[enc setBuffer:vertices offset:0 atIndex:1];
                    [enc setBytes:&config length:sizeof(Config) atIndex:2];[enc setTexture:target atIndex:0];
                    [enc dispatchThreads:MTLSizeMake(W,H,1) threadsPerThreadgroup:MTLSizeMake(16,8,1)];[enc endEncoding];
                });
                auto frame=read(target);verify(base!=frame,@"Ray response");base=frame;
                auto entry=item(mode,mode==2?(test?@"最多 4 次反射":@"关闭反射"):(test?@"每像素 16 条路径":@"每像素 1 条路径"),test?@"live":@"ref",frame);
                entry[@"triangles"]=@(pos.size()/3);entry[@"primaryRays"]=@(W*H*config.count);
            }
        }
    }

    void fabric(){
        auto state=build(@"wave",@"textile");Texture target=image();
        for(unsigned k:{5u,6u}){
            Bytes reference;
            for(int j=0;j<2;j++){
                Config c{k==5?(j?.79f:0.f):(j?13.f:2.f),.47f,k,0};
                run([&](Command cb){
                    Draw encoder=begin(cb,target,state);
                    [encoder setVertexBytes:&c length:sizeof(c) atIndex:0];
                    [encoder setFragmentBytes:&c length:sizeof(c) atIndex:0];
                    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:38*16*6];[encoder endEncoding];
                });
                Bytes frame=read(target);
                if(j){
                    verify(frame!=reference,@"Wave did not respond");
                    size_t silhouette=0;
                    for(size_t n=0;n<frame.size();n++)silhouette+=(frame[n]==frame[0])!=(reference[n]==reference[0]);
                    verify(k==5?silhouette>1000:silhouette==0,@"Unexpected vertex / fragment coupling");
                }else reference=frame;
                NSString* caption=k==5?(j?@"波幅 79%":@"波幅 0%"):(j?@"13 条纹":@"2 条纹");
                item(k,caption,j?@"live":@"ref",frame);
            }
        }
    }
    void diffuse(){
        constexpr int width=128,height=64,n=width*height;
        std::vector<float> base(n);
        for(int j=0;j<6;j++){
            int cx=14+j*20,cy=31+int(16*std::sin(j*1.45));
            for(int y=0;y<height;++y)for(int x=0;x<width;++x)
                base[x+y*width]+=std::exp(-.077f*(sq(float(x-cx))+sq(float(y-cy))));
        }
        auto heat=kernel(@"diffusion");auto src=memory(base),first=memory(base),other=memory(base);
        for(int iterations:{1,24}){
            run([&](Command cb){
                for(int j=0;j<iterations;++j){
                    auto e=[cb computeCommandEncoder];[e setComputePipelineState:heat];
                    [e setBuffer:j==0?src:j%2?first:other offset:0 atIndex:0];[e setBuffer:j%2?other:first offset:0 atIndex:1];
                    [e dispatchThreads:MTLSizeMake(width,height,1) threadsPerThreadgroup:MTLSizeMake(16,16,1)];[e endEncoding];
                }
            });
            auto cpu=base;std::vector<float> next(n);
            for(int j=0;j<iterations;++j){
                for(int y=1;y<height-1;y++)for(int x=1;x<width-1;x++){
                    int i=x+width*y;
                    next[i]=.2f*(cpu[i]+cpu[i-1]+cpu[i+1]+cpu[i-width]+cpu[i+width]);
                }
                cpu.swap(next);
            }
            auto gpu=static_cast<float*>((iterations%2?first:other).contents);
            float error=0;
            Bytes pixels(W*H);
            for(int k=0;k<n;++k){
                verify(std::isfinite(gpu[k]),@"Nonfinite diffusion");
                error=std::max(error,std::abs(gpu[k]-cpu[k]));
                float q=std::sqrt(std::min(1.f,gpu[k]*2.97f));
                unsigned value=0xff000000u|unsigned(9+244*q*q)|unsigned(21+191*q)<<8|unsigned(35+126*(1-std::abs(q*2-1)))<<16;
                for(int i=0;i<5;i++)for(int j=0;j<5;j++)pixels[k%width*5+j+(k/width*5+i)*W]=value;
            }
            verify(error<.00001f,@"CPU and GPU diffusion mismatch");
            auto entry=item(7,iterations==1?@"1 轮热扩散":@"24 轮热扩散",iterations==1?@"ref":@"live",pixels);
            entry[@"maxError"]=@(error);entry[@"dispatches"]=@(iterations);
        }
    }
    void meshlets(){
        auto descriptor=[MTLMeshRenderPipelineDescriptor new];
        descriptor.objectFunction=function(@"selectFans");
        descriptor.meshFunction=function(@"buildFans");
        descriptor.fragmentFunction=function(@"colorPass");
        descriptor.maxTotalThreadsPerObjectThreadgroup=1;
        descriptor.maxTotalThreadsPerMeshThreadgroup=16;
        descriptor.maxTotalThreadgroupsPerMeshGrid=1;
        descriptor.colorAttachments[0].pixelFormat=format;
        NSError* error=nil;
        auto mesh=[device newRenderPipelineStateWithMeshDescriptor:descriptor options:MTLPipelineOptionNone reflection:nil error:&error];
        verify(mesh!=nil,error.localizedDescription);
        int before=0;
        auto target=image();
        for(float maximum:{.37f,1.13f}){
            Config c{maximum,0,8,78};
            run([&](Command cb){
                Draw enc=begin(cb,target,mesh);
                [enc setObjectBytes:&c length:sizeof(c) atIndex:0];
                [enc drawMeshThreadgroups:MTLSizeMake(78,1,1) threadsPerObjectThreadgroup:MTLSizeMake(1,1,1)
                      threadsPerMeshThreadgroup:MTLSizeMake(16,1,1)];
                [enc endEncoding];
            });
            auto frame=read(target);
            // Sample every fan centre, including rejected object groups.
            int selected=0,triangles=0;
            for(int j=0;j<78;j++){
                int col=j%13,row=j/13;
                float x=-.88f+.141f*col+.058f*(row%2),y=-.707f+.283f*row;
                float r=std::hypot(x,y*.5f);
                int px=int(W*(x*.5f+.5f)),py=int(H*(.5f-y*.5f));
                bool written=frame[px+W*py]!=frame[0];
                verify(written==(r<=maximum),@"Meshlet visibility");
                selected+=written;if(written)triangles+=r<.35f?12:6;
            }
            bool full=maximum>1;
            verify(full?selected==78&&selected>before:selected>0,@"Unexpected meshlet count");
            before=selected;
            auto entry=item(8,full?@"展开全部网格簇":@"按视区剔除",full?@"live":@"ref",frame);
            entry[@"visible"]=@(selected);entry[@"triangles"]=@(triangles);
        }
    }
    void visibility(){
        constexpr MTLPixelFormat zs=MTLPixelFormatDepth32Float_Stencil8;
        auto td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:zs width:W height:H mipmapped:NO];
        td.usage=MTLTextureUsageRenderTarget;td.storageMode=MTLStorageModePrivate;
        Texture z=[device newTextureWithDescriptor:td],base=image(),normal=image(),final=image();
        auto create=[&](NSString* stage,bool mrt){
            auto spec=[MTLRenderPipelineDescriptor new];
            spec.vertexFunction=function(@"plate");spec.fragmentFunction=function(stage);
            spec.colorAttachments[0].pixelFormat=format;
            if(mrt)spec.colorAttachments[1].pixelFormat=format;
            spec.depthAttachmentPixelFormat=zs;spec.stencilAttachmentPixelFormat=zs;
            NSError* err=nil;auto p=[device newRenderPipelineStateWithDescriptor:spec error:&err];
            verify(p!=nil,err.localizedDescription);return p;
        };
        auto forward=create(@"litForward",false);
        auto gbuffer=create(@"geometryPass",true);
        auto flat=create(@"colorPass",false);
        auto light=build(@"screenQuad",@"litDeferred");
        auto test=[&](bool depth,int stencil){
            auto config=[MTLDepthStencilDescriptor new];
            config.depthWriteEnabled=depth;
            config.depthCompareFunction=depth?MTLCompareFunctionLess:MTLCompareFunctionAlways;
            if(stencil){
                auto s=[MTLStencilDescriptor new];
                s.stencilCompareFunction=stencil==1?MTLCompareFunctionAlways:MTLCompareFunctionEqual;
                s.depthStencilPassOperation=stencil==1?MTLStencilOperationReplace:MTLStencilOperationKeep;
                config.frontFaceStencil=s;config.backFaceStencil=s;
            }
            return [device newDepthStencilStateWithDescriptor:config];
        };
        auto on=test(true,0),off=test(false,0),mark=test(false,1),inside=test(false,2);
        auto pass=[&](Command cb,Pipeline p,Texture out,bool mrt){
            auto desc=[MTLRenderPassDescriptor renderPassDescriptor];
            for(int i=0;i<(mrt?2:1);++i){
                auto c=desc.colorAttachments[i];c.texture=i?normal:out;
                c.loadAction=MTLLoadActionClear;c.storeAction=MTLStoreActionStore;
                c.clearColor=MTLClearColorMake(.044,.086,.134,mrt?0.:1.);
            }
            auto d=desc.depthAttachment;d.texture=z;d.clearDepth=1;
            d.loadAction=MTLLoadActionClear;d.storeAction=MTLStoreActionDontCare;
            auto s=desc.stencilAttachment;s.texture=z;s.clearStencil=0;
            s.loadAction=MTLLoadActionClear;s.storeAction=MTLStoreActionDontCare;
            auto enc=[cb renderCommandEncoderWithDescriptor:desc];
            [enc setRenderPipelineState:p];[enc setFrontFacingWinding:MTLWindingCounterClockwise];
            return enc;
        };
        run([&](Command cb){
            auto e=pass(cb,forward,final,false);[e setDepthStencilState:on];
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];[e endEncoding];
        });
        auto ref=read(final);item(9,@"逐片元直接着色",@"live",ref);
        run([&](Command cb){
            auto e=pass(cb,gbuffer,base,true);[e setDepthStencilState:on];
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];[e endEncoding];
            auto lightPass=begin(cb,final,light);
            [lightPass setFragmentTexture:base atIndex:0];[lightPass setFragmentTexture:normal atIndex:1];
            [lightPass drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
            [lightPass endEncoding];
        });
        auto deferred=read(final);
        double err0=0;
        for(size_t i=0;i<ref.size();++i)for(int j=0;j<3;j++)
            err0+=std::abs(int((ref[i]>>(8*j))&255)-int((deferred[i]>>(8*j))&255));
        err0/=3*ref.size();
        verify(err0<1,@"Forward / deferred mean error");
        item(10,@"几何与光照分两遍",@"live",deferred)[@"meanRGBError"]=@(err0);
        auto material=read(base),normals=read(normal);
        for(unsigned i=0;i<W*H;i++){
            verify((material[i]>>24)==(normals[i]>>24),@"Geometry coverage divergence");
            material[i]|=0xff000000u;normals[i]|=0xff000000u;
        }
        item(11,@"颜色附件 0 · 底色",@"ref",material);
        item(11,@"颜色附件 1 · 法线",@"live",normals);
        for(int k=12;k<=14;++k){
            Bytes before;
            for(int j=0;j<2;j++){
                run([&](Command cb){
                    auto enc=pass(cb,flat,final,false);
                    [enc setDepthStencilState:k==12&&j?on:off];
                    if(k==14&&j)[enc setCullMode:MTLCullModeBack];
                    if(k==13&&j){
                        [enc setDepthStencilState:mark];[enc setStencilReferenceValue:1];
                        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
                        [enc setDepthStencilState:inside];
                        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:3 vertexCount:3];
                    }else [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
                    [enc endEncoding];
                });
                auto pixels=read(final);uint32_t change=0;
                if(j){
                    for(unsigned i=0;i<ref.size();i++)change+=before[i]!=pixels[i];
                    verify(change>3000,@"Depth, stencil or culling had no effect");
                }else before=pixels;
                auto label=k==12?@"逐像素比较深度":k==13?@"第二层只画重叠区域":@"剔除反向绕序";
                item(k,j?label:@"无剔除，依次覆盖",j?@"live":@"ref",pixels)[@"changedPixels"]=@(change);
            }
        }
    }

    void msaa(){
        Bytes base;
        verify([device supportsTextureSampleCount:4],@"4x MSAA");
        for(unsigned samples:{1u,4u}){
            auto dst=image(W,H,samples);auto resolved=samples>1?image():nil;
            auto p=build(@"coverage",@"colorPass",samples);
            run([&](Command cb){
                Draw enc=begin(cb,dst,p,resolved);
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];[enc endEncoding];
            });
            auto frame=read(resolved?:dst);int mixed=0;
            if(samples==1)base=frame;
            else{
                for(unsigned k=0;k<base.size();k++)if(base[k]!=frame[k])mixed++;
                verify(mixed>=150&&mixed<5000,@"MSAA edge resolve");
            }
            auto entry=item(52,samples>1?@"4× MSAA":@"单点覆盖",samples==1?@"ref":@"live",frame);
            entry[@"changedPixels"]=@(mixed);
        }
    }
    void spray(){
        constexpr int n=65536;
        std::vector<Particle> initial(n);
        for(unsigned i=0;i<n;i++){
            float r=randf(11*i+17);
            float angle0=(i%7)/7.f*tau+3.78f*r+.38f*(randf(i+57)-.5f);
            float radius=.055f+.76f*r;
            V2 p=polar(angle0,radius);
            initial[i]={p,perp(p)*(.064f+.46f*(1-r))};
        }
        Buffer input=memory(initial),pool=memory(initial);
        auto state=kernel(@"transport");auto draw=build(@"points",@"spark");
        auto target=image();
        for(float wind:{0.f,2.4f}){
            Config c{wind,0.f,62,n};
            constexpr int steps=30;
            run([&](Command cb){
                auto load=[cb blitCommandEncoder];
                [load copyFromBuffer:input sourceOffset:0 toBuffer:pool destinationOffset:0 size:n*sizeof(Particle)];[load endEncoding];
                auto compute=[cb computeCommandEncoder];
                [compute setComputePipelineState:state];[compute setBuffer:pool offset:0 atIndex:0];
                [compute setBytes:&c length:sizeof(c) atIndex:1];
                for(int j=0;j<steps;j++){
                    [compute dispatchThreads:MTLSizeMake(n,1,1) threadsPerThreadgroup:MTLSizeMake(256,1,1)];
                    if(j+1<steps)[compute memoryBarrierWithScope:MTLBarrierScopeBuffers];
                }
                [compute endEncoding];
                auto e=begin(cb,target,draw);[e setVertexBuffer:pool offset:0 atIndex:0];
                [e drawPrimitives:MTLPrimitiveTypePoint vertexStart:0 vertexCount:n];[e endEncoding];
            });
            float maxDeviation=0;
            auto data=static_cast<const Particle*>(pool.contents);
            for(int i=0;i<n;i++){
                Particle q=initial[i];
                for(int j=0;j<steps;j++){
                    V2 acc=perp(q.p)*wind-q.p*.65f;
                    q.v=q.v*.985f+acc*.0125f;q.p+=q.v*.0125f;
                }
                float delta=mag(q.p-data[i].p);
                verify(std::isfinite(delta),@"Particle positions");maxDeviation=std::max(maxDeviation,delta);
            }
            verify(maxDeviation<.00001f,@"Particle transport mismatch");
            auto entry=item(62,wind>0?@"旋流场作用 30 步":@"零旋流 30 步",wind>0?@"live":@"ref",read(target));
            entry[@"maxError"]=@(maxDeviation);entry[@"particles"]=@(n);entry[@"dispatches"]=@(steps);
        }
    }
    void vat(){
        constexpr unsigned cols=80,frames=30;
        struct Texel {float x,y,z,w;};
        std::vector<Texel> table;
        for(unsigned i=0;i<frames;i++)for(unsigned j=0;j<cols;j++){
            float x=j/float(cols-1),phase=2*piL*i/frames;
            table.push_back({x*1.83f-.915f,.47f*std::sin(8*x+phase),std::cos(9*x+phase),1});
        }
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float width:cols height:frames mipmapped:NO];
        desc.usage=MTLTextureUsageShaderRead;desc.storageMode=MTLStorageModeShared;
        auto atlas=[device newTextureWithDescriptor:desc];
        [atlas replaceRegion:MTLRegionMake2D(0,0,cols,frames) mipmapLevel:0 withBytes:table.data() bytesPerRow:cols*16];
        auto state=build(@"decodeVAT",@"colorPass");
        Texture target=image();Bytes prior;
        for(float phase:{.04f,.57f}){
            Config c{0,phase,77,cols};
            run([&](Command cb){
                auto enc=begin(cb,target,state);
                [enc setVertexTexture:atlas atIndex:0];[enc setVertexBytes:&c length:sizeof(c) atIndex:0];
                [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:cols*2];[enc endEncoding];
            });
            auto frame=read(target);verify(prior!=frame,@"VAT row interpolation");
            auto entry=item(77,prior.empty()?@"第 1 至 2 帧":@"第 17 至 18 帧",prior.empty()?@"ref":@"live",frame);
            entry[@"phase"]=@(phase);prior=frame;
        }
    }
    void submissions(){
        constexpr int n=72;
        struct Item {float x,y,tint,value;};
        std::vector<Item> data;
        for(int j=0;j<n;j++)data.push_back({(j%12+.5f)/6-1,(j/12+.5f)/3-1,randf(61+j),randf(50+j)});
        auto items=memory(data);auto state=build(@"tile",@"colorPass");auto target=image(W,H,1,true);
        Bytes base;
        for(int id0=91;id0<=93;id0++){
            int count0=0;
            run([&](Command cb){
                auto enc=begin(cb,target,state);[enc setVertexBuffer:items offset:0 atIndex:0];count0=0;
                if(id0==93){
                    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:n];++count0;
                }else for(int j=0,batch=id0==91?1:8;j<n;j+=batch){
                    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:j*6 vertexCount:6*batch];++count0;
                }
                [enc endEncoding];
            });
            auto frame=read(target);
            verify(count0==(id0==91?72:id0==92?9:1),@"Submission count");
            if(id0>91)verify(frame==base,@"Batch or instance image changed");else base=frame;
            auto entry=item(id0,id0==91?@"逐物绘制":id0==92?@"每批 8 件":@"72 实例",@"live",frame);
            entry[@"draws"]=@(count0);entry[@"objects"]=@(n);
        }
        auto pass=build(@"screenQuad",@"texturePass");
        for(int id0:{95,98}){
            auto finalTexture=image();
            for(int j=0;j<2;j++){
                Config c{float(id0==95?j*5:0),0,j?unsigned(id0):0u,0};
                run([&](Command cb){
                    auto copy=[cb blitCommandEncoder];[copy generateMipmapsForTexture:target];[copy endEncoding];
                    auto enc=begin(cb,finalTexture,pass);
                    [enc setFragmentTexture:target atIndex:0];[enc setFragmentBytes:&c length:sizeof(c) atIndex:0];
                    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];[enc endEncoding];
                });
                auto result=read(finalTexture);
                if(j)verify(result!=base,@"Offscreen sampling");
                item(id0,j?(id0==95?@"第五级纹理":@"离屏纹理投影"):@"原始像素",j?@"live":@"ref",result);
            }
        }
    }
    void upscale(){
        verify([MTLFXSpatialScalerDescriptor supportsDevice:device],@"MetalFX spatial scaling unavailable");
        MTLFXSpatialScalerDescriptor* desc=[MTLFXSpatialScalerDescriptor new];
        desc.inputWidth=W/2;desc.inputHeight=H/2;desc.outputWidth=W;desc.outputHeight=H;
        desc.colorTextureFormat=format;desc.outputTextureFormat=format;
        desc.colorProcessingMode=MTLFXSpatialScalerColorProcessingModePerceptual;
        auto scaler=[desc newSpatialScalerWithDevice:device];verify(scaler,@"Spatial scaler");
        auto source=image(W/2,H/2,1,false,scaler.colorTextureUsage);
        auto output=image(W,H,1,false,scaler.outputTextureUsage);
        auto pass=build(@"screenQuad",@"texturePass"),draw=build(@"wave",@"textile");
        Config lowRes{.76f,.4f,6,0};Config copy{0,0,54,0};
        Command upload=[queue commandBuffer];auto e=begin(upload,source,draw);
        [e setVertexBytes:&lowRes length:sizeof(Config) atIndex:0];
        [e setFragmentBytes:&lowRes length:sizeof(Config) atIndex:0];
        [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:38*16*6];[e endEncoding];submit(upload);
        run([&](Command cb){
            auto enc=begin(cb,output,pass);
            [enc setFragmentTexture:source atIndex:0];[enc setFragmentBytes:&copy length:sizeof(copy) atIndex:0];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];[enc endEncoding];
        });
        auto linear=read(output);item(54,@"双线性 2×",@"ref",linear);
        scaler.colorTexture=source;scaler.outputTexture=output;
        run([&](Command cb){[scaler encodeToCommandBuffer:cb];});
        auto scaled=read(output);
        unsigned differ=0;
        for(size_t i=0;i<scaled.size();++i)differ+=linear[i]!=scaled[i];
        verify(differ>1000,@"Spatial scaler output");
        auto record=item(54,@"MetalFX 空间放大 2×",@"live",scaled);
        record[@"changedPixels"]=@(differ);
    }
};
} // namespace
int main(int argc,char* argv[]){
    @autoreleasepool {
        verify(argc==3,@"Probe <library.metallib> <output>");
        Probe p([NSString stringWithUTF8String:argv[1]],[NSString stringWithUTF8String:argv[2]]);
        std::printf("%s\n",p.device.name.UTF8String);
        p.rays();p.fabric();p.diffuse();p.meshlets();p.visibility();p.msaa();p.upscale();p.spray();p.vat();p.submissions();p.save();
        std::puts("PASS Metal graphics, compute, mesh and MetalFX");
    }
}
