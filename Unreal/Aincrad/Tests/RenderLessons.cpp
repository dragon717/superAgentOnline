// Portable reference test and image source for the in-game rendering lab.
// Pass an output directory for RGBA previews; no game files are needed.
#include "Play/RenderLab/Canvas.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <string>
#include <vector>
using namespace ain::lesson;
static Canvas board;
static uint64_t digest(){
    uint64_t code=1469598103934665603ull;
    for(int j=0;j<board.size;++j)code=(code^board.rgba[j])*1099511628211ull;
    return code;
}
static unsigned difference(const std::vector<unsigned>& ref){
    unsigned changed=0;
    for(int i=0;i<board.size;i++)if(board.rgba[i]!=ref[i])++changed;
    return changed;
}
int main(int argc,char** argv){
    std::set<uint64_t> unique;
    const int first=argc>2?std::atoi(argv[2]):1,last=argc>3?std::atoi(argv[3]):count;
    const int width=argc>4?std::atoi(argv[4]):320;
    assert(valid(first)&&valid(last)&&first<=last);
    Session s;
    assert(!board.render(0,1,1,width)&&!board.render(count+1,1,1,width)&&!board.render(1,40,1,width+1));
    assert(!board.render(1,40,-1,width)&&!board.render(1,40,360,width)&&!board.render(1,40,0,2));
    int failures=0;
    std::printf("topic\twidth\tvalue\tchanged\tminMax\ttimeDelta\twork\taux\tmilliseconds\tfingerprint\n");
    for(int id=first;id<=last;id++){
        s.choose(id);
        const auto& spec=s.item();
        assert(s.topic==id&&s.level==spec.initial);
        s.rail(-.1);assert(s.selected()==spec.lo);
        s.rail(1.1);assert(s.selected()==spec.hi);
        s.press(184);s.press(185);assert(s.selected()==spec.reference);
        s.press(185);assert(s.selected()==spec.initial);
        int t=s.frame;
        auto draw=[&](int v,int f){
            if(!board.render(id,v,f,width)){std::fprintf(stderr,"Invalid %d %d %d\n",id,v,f);std::abort();}
        };
        auto save=[&](const char* suffix){
            if(argc<2||!argv[1][0])return;
            char file[80];std::snprintf(file,sizeof(file),"/%03d-%s.rgba",id,suffix);
            std::ofstream f(std::string(argv[1])+file,std::ios::binary);
            f.write(reinterpret_cast<const char*>(board.rgba),board.size*4);assert(f);
        };
        draw(s.level,t);
        uint64_t signature=digest();auto result=unique.insert(signature);
        std::vector<unsigned> initial(board.rgba,board.rgba+board.size);
        int work=board.work,aux=board.secondary;save("live");
        draw(spec.reference,t);unsigned changed=difference(initial);save("ref");
        draw(spec.lo,t);std::vector<unsigned> lo(board.rgba,board.rgba+board.size);
        draw(spec.hi,t);unsigned sweep=difference(lo);
        if(spec.lo==0&&spec.hi==360&&id!=47&&sweep>unsigned(board.size/100)){
            std::fprintf(stderr,"Angle seam %d changed=%u\n",id,sweep);++failures;
        }
        // A full rotation is intentionally periodic. Exercise opposite
        // quadrants too, while still checking both endpoints for validity.
        draw(spec.lo+(spec.hi-spec.lo)/4,t);sweep=std::max(sweep,difference(lo));
        draw(spec.lo+3*(spec.hi-spec.lo)/4,t);sweep=std::max(sweep,difference(lo));
        draw(spec.initial,(t+31)%360);unsigned motion=difference(initial);
        draw(spec.hi,359);draw(spec.lo,0);
        auto start=std::chrono::steady_clock::now();draw(spec.initial,t);
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(signature!=digest()||!result.second||changed<8||sweep<8||(animated(id)&&motion<4)){
            std::fprintf(stderr,"Inspect lesson %d repeat=%d distinct=%d changed=%u endpoints=%u movement=%u\n",
                id,signature==digest(),result.second,changed,sweep,motion);
            ++failures;
        }
        std::printf("%d\t%d\t%d\t%u\t%u\t%u\t%d\t%d\t%.4f\t%016llx\n",id,width,s.level,changed,sweep,motion,work,aux,ms,
                    static_cast<unsigned long long>(signature));
        std::fflush(stdout);
    }
    if(failures)return 2;
    std::fprintf(stderr,"PASS %d independent rendering lessons, reset, endpoints, time and deterministic replay\n",last-first+1);
}
