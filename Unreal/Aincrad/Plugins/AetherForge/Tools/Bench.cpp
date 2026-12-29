#include "af/GeoSynth.h"
#include "af/TextureRecipe.h"
#include "af/Render.h"
#include "Bust.h"
#include "GuideFibres.h"
#include "CourierMaps.h"
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string_view>
#include <vector>
#include <algorithm>
#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif
using namespace af;
using Clock=std::chrono::steady_clock;
double millis(Clock::time_point t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();}
double rssMiB() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS info{};
    GetProcessMemoryInfo(GetCurrentProcess(),&info,sizeof(info));
    return info.PeakWorkingSetSize/1048576.;
#else
    rusage u{};getrusage(RUSAGE_SELF,&u);
#if defined(__APPLE__)
    return u.ru_maxrss/1048576.;
#else
    return u.ru_maxrss/1024.;
#endif
#endif
}
int main(int argc,char** argv) {
    if((argc-1)%2)return 64;
    constexpr std::string_view keys[]{"--mode","--backend","--seed","--hair","--reps","--size","--threads","--mesh-ms","--texture-ms","--rss-mib","--out","--strict","--ref","--kind","--tier"};
    for(int i=1;i<argc;i+=2){
        if(std::find(std::begin(keys),std::end(keys),std::string_view(argv[i]))==std::end(keys))return 64;
        for(int k=1;k<i;k+=2)if(std::strcmp(argv[k],argv[i])==0)return 64;
    }
    auto arg=[&](std::string_view k,const char* d) -> const char* {for(int i=1;i+1<argc;i+=2)if(argv[i]==k)return argv[i+1];return d;};
    std::string_view mode=arg("--mode","both"), backend=arg("--backend","native");
    auto kind=classify(arg("--kind","character"));
    if(!allowed(kind)||(mode!="texture"&&kind!=AssetKind::Character)){
        std::fprintf(stderr,"AetherForge accepts character or monster only. The A02 example is character-only.\n");
        return 64;
    }
    const std::string_view tier=arg("--tier","full");
    if(tier!="full"&&tier!="250k")return 64;
    const float quality=tier=="250k"?example::gameDetail:1.f;
    const int reps=std::clamp(std::atoi(arg("--reps","3")),1,101);
    const int size=std::clamp(std::atoi(arg("--size","4096")),16,4096);
    const int threads=std::clamp(std::atoi(arg("--threads","0")),0,64);
    const uint64_t seed=std::strtoull(arg("--seed","0x8a575f0ab3f16c31"),nullptr,0);
    const float hair=std::clamp(float(std::atof(arg("--hair","1"))),.65f,1.28f);
    if(!std::isfinite(hair))return 64;
    const double geoMax=std::atof(arg("--mesh-ms","200")), texMax=std::atof(arg("--texture-ms","15"));
    const double rssMax=std::atof(arg("--rss-mib","768"));
    const char* dest=arg("--out","");
    const bool save=dest[0]!=0,strict=std::atoi(arg("--strict","0"))!=0;
    if(mode!="mesh" && mode!="texture" && mode!="both")return 64;
    if(backend!="native" && backend!="scalar" && backend!="avx2")return 64;
    const auto backendId=backend=="scalar"?Backend::Scalar:backend=="avx2"?Backend::Avx2:Backend::Native;
    if(!available(backendId) && mode!="mesh") {std::fprintf(stderr,"backend unavailable: %s\n",backend.data());return 69;}
    if(save)std::filesystem::create_directories(dest);
    std::string root=std::string(dest)+"/";
    std::printf("owner=%s\n",label(kind));
    Jobs jobs(threads); bool valid=true, budget=true;
    auto stamp=[&](const char* what,std::vector<double> times,double limit){
        auto cold=times.front();times.erase(times.begin());std::sort(times.begin(),times.end());
        double median=(times[times.size()/2]+times[(times.size()-1)/2])*.5;
        bool pass=median<limit;
        std::printf("%s cold_ms=%.3f median_ms=%.3f worst_ms=%.3f limit_ms=%.3f budget=%s samples=%zu\n",
                    what,cold,median,times.back(),limit,pass?"PASS":"MISS",times.size());budget&=pass;
    };
    std::printf("threads=%u seed=%llu\n",jobs.count(),(unsigned long long)seed);
    if(mode!="texture"){
        GeoRecipe r=example::bust(seed,hair,true,quality);
        std::vector<double> times;Geometry g;
        for(int n=0;n<=reps;++n){
            g=Geometry{};
            auto st=Clock::now();g.build(r,jobs); times.push_back(millis(st));
        }
        stamp("mesh",times,geoMax);
        auto st=Clock::now();auto t=audit(g.mesh);double check=millis(st);auto bytes=encode(r);
        std::printf("vertices=%zu triangles=%zu components=%u boundary=%u nonmanifold=%u flipped=%u degenerate=%u bowties=%u invalid=%u euler=%d audit_ms=%.3f\n",
            g.mesh.size(),g.mesh.faces(),t.components,t.boundary,t.nonManifold,t.reversed,t.degenerate,t.bowties,t.invalid,t.euler,check);
        std::printf("mesh_bytes=%zu arena_bytes=%zu rss_mib=%.2f recipe_bytes=%zu pruned=%zu merged=%zu sampled=%zu digest=%016llx\n",
          g.mesh.bytes(),g.stats.arenaBytes,rssMiB(),bytes.size(),g.stats.pruned,g.stats.merged,g.stats.sampled,(unsigned long long)g.mesh.digest());
        valid&=t.closed() && g.mesh.faces()>=250000 && !bytes.empty() && bytes.size()<32768;
        if(save){
            st=Clock::now(); valid&=writeOBJ(root+"bust.obj",g.mesh);valid&=af::review::fibres(root+"hair.afh",r,g.mesh); valid&=review::finishFile(root+"bust.afc",g.mesh);
            const auto io=millis(st);
            valid&=review::fabricMaps(root,r);
            st=Clock::now(); valid&=renderViews(root,g.mesh,1024);valid&=writeBytes(root+"bust.afg",bytes);
            std::printf("obj_ms=%.2f views_ms=%.2f\n",io,millis(st));
        }
        auto next=example::bust(seed,hair+.025f,true,quality);st=Clock::now();g.build(next,jobs);
        std::printf("hair_edit_ms=%.3f updated=%zu parts=%zu\n",millis(st),g.stats.rebuilt,next.parts.size());
        valid&=g.stats.rebuilt>0 && g.stats.rebuilt<next.parts.size();
    }
    if(mode!="mesh"){
        auto r=TextureRecipe::surface(kind,seed);
        if(*arg("--ref","")){ if(!learnPPM(r,arg("--ref","")))return 65; r.patchMix=.72f; }
        Texture m;std::vector<double> times;
        for(int n=0;n<=reps;++n){
            r.seed=seed+uint64_t(reps-n);
            auto st=Clock::now();m.generate(r,size,size,jobs,backendId);times.push_back(millis(st));
            valid&=m.resampled;
        }
        std::printf("size=%d backend=%s\n",size,backendName(backendId));stamp("texture",times,texMax);
        auto t=m.checkMaterial();auto bytes=encode(r);
        std::printf("pbr_errors=%zu wrap_errors=%zu normal_errors=%zu texture_bytes=%zu recipe_bytes=%zu rss_mib=%.2f digest=%016llx\n",
          t.pbr,t.wrap,t.normals,m.bytes(),bytes.size(),rssMiB(),(unsigned long long)m.digest());
        valid&=t.ok() && bytes.size()<32768 && !bytes.empty();
        if(save){auto st=Clock::now();valid&=writeTextures(root,m);valid&=writeBytes(root+"surface.aft",bytes);std::printf("png_ms=%.2f\n",millis(st));}
        r.tint.z*=.8f;auto st=Clock::now();m.generate(r,size,size,jobs,backendId);
        std::printf("tint_ms=%.3f resampled=%d\n",millis(st),m.resampled);
        valid&=!m.resampled;
        if(strict && size!=4096) {std::fprintf(stderr,"strict texture requires 4096\n");return 64;}
    }
    budget&=rssMiB()<rssMax;
    std::printf("peak_rss_mib=%.2f rss_limit_mib=%.1f correctness=%s budget=%s strict=%d\n",
      rssMiB(),rssMax,valid?"PASS":"FAIL",budget?"PASS":"MISS",strict);
    if(!valid)return 1;
    return strict && !budget?2:0;
}
