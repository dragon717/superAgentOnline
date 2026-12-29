// The same contact fields, inputs, and per-knot transforms on Mac and Wasm.
#include "Deform/Groom.h"
#ifndef __wasm__
#include <cstdio>
#include <cstdlib>
#endif

namespace {
using namespace ain::nedo::groom;
constexpr unsigned maximum=1360,headSize=131*145*157,coatSize=181*165*155,sleeveSize=83*65*81;
constexpr unsigned header=20,stride=39*4,limits=65536;
static_assert(sizeof(Overhang)==16);
struct Descriptor {unsigned magic,count;float eye[3];};
struct Spec {float zone,mobile,seed,rest[knots*3],radius[knots];};
struct Link {int parent;float attach;};
static_assert(sizeof(Link)==8);
struct Frame {float time,angle,cosine,sine,wind[3];};
static_assert(sizeof(Descriptor)==header && sizeof(Spec)==stride && sizeof(Frame)==28);
alignas(16) unsigned char bytes[header+(stride+12)*maximum+2*(headSize+coatSize+2*sleeveSize)+limits*sizeof(Overhang)];
float transforms[maximum][knots][8];
Rod rods[maximum];
Surface surface;
Point eye;
Stats stats;
unsigned size,steps;
double remainder;
Frame last{};
bool ready=false;
double previousRate=0.;

Point vectorOf(const float* p){return {p[0],p[1],p[2]};}
void integrate(const Frame& a,const Frame& b,double t,double dt,bool initial){
    auto& pose=surface.pose;
    pose.cosine=a.cosine+(b.cosine-a.cosine)*t;
    pose.sine=a.sine+(b.sine-a.sine)*t;
    const double len=__builtin_sqrt(pose.cosine*pose.cosine+pose.sine*pose.sine);
    pose.cosine/=len;pose.sine/=len;
    pose.time=a.time+(b.time-a.time)*t;
    pose.wind=along(vectorOf(a.wind),vectorOf(b.wind),t);
    pose.rate=initial?0.:(b.angle-a.angle)/(b.time-a.time);
    pose.acceleration=(pose.rate-previousRate)/dt;
    previousRate=pose.rate;
    for(unsigned i=0;i<size;i++){
        rods[i].advance(surface,dt,stats,initial);
        rods[i].cacheFrame();
    }
}
void output(){
    for(unsigned i=0;i<size;i++){
#ifndef __wasm__
        rods[i].measure(surface,stats);
#endif
        rods[i].pack(eye,&transforms[i][0][0]);
    }
}
}
extern "C" {
#ifdef __wasm__
void* memset(void* p,int c,unsigned long n){
    auto* q=(volatile unsigned char*)p;
    for(unsigned long k=0;k<n;k++)q[k]=static_cast<unsigned char>(c);
    return p;
}
void* memcpy(void* target,const void* src,unsigned long n){
    auto* d=(volatile char*)target;auto* p=(const char*)src;
    for(unsigned long i=0;i<n;i++)d[i]=p[i];
    return target;
}
#endif
void* groomInput(){return bytes;}
unsigned groomCapacity(){return sizeof(bytes);}
void* groomOutput(){return transforms;}
void groomReset(){
    ready=false;remainder=0;steps=0;stats={};previousRate=0;
    for(unsigned i=0;i<size;i++)rods[i].g.place();
}
int groomTune(float stiffness,float damping,float windScale){
    if(!(stiffness>=.45f&&stiffness<=2.f&&damping>=.45f&&damping<=2.f&&windScale>=0&&windScale<=2.f))return 0;
    surface.stiffness=stiffness;surface.drag=damping;surface.windScale=windScale;
    return 1;
}
int groomStyle(float hold){
    if(!(hold>=0.f&&hold<=1.f))return 0;
    surface.hold=hold;return 1;
}
unsigned groomBind(unsigned byteCount){
    groomStyle(0);
    groomTune(1,1,1);
    size=0;groomReset();
    if(byteCount<header||byteCount>sizeof(bytes))return 0;
    const auto& data=*reinterpret_cast<const Descriptor*>(bytes);
    const bool sleeves=data.magic==0x34444641;
    const bool branches=sleeves||data.magic==0x33444641;
    const bool extra=branches||data.magic==0x32444641;
    if((data.magic!=0x31444641&&!extra)||!data.count||data.count>maximum)return 0;
    const unsigned end=header+data.count*stride+2*(headSize+coatSize+(sleeves?2*sleeveSize:0));
    const unsigned start=end+(extra?data.count*(branches?12:4):0);
    if(byteCount<start||(byteCount-start)%sizeof(Overhang))return 0;
    const auto* counts=reinterpret_cast<const unsigned*>(bytes+end);
    const auto* links=branches?reinterpret_cast<const Link*>(counts+data.count):nullptr;
    const auto* probes=reinterpret_cast<const Overhang*>(bytes+start);
    unsigned used=0,total=(byteCount-start)/sizeof(Overhang);
    if(total>limits)return 0;
    const auto* spec=reinterpret_cast<const Spec*>(bytes+header);
    const auto* head=reinterpret_cast<const short*>(bytes+header+data.count*stride);
    eye=vectorOf(data.eye);
    if(!finite(eye))return 0;
    surface.skin={head,{-130,-214,-154},2,131,145,157};
    surface.coat.core={head+headSize,{-360,-360,-660},4,181,165,155};
    for(unsigned j=0;j<2;j++){
        const short* slab=sleeves?head+headSize+coatSize+sleeveSize*j:nullptr;
        surface.coat.side[j]={slab,{j?312.:-804.,-288,-516},6,83,65,81};
    }
    surface.pose.pivot={-eye.x,-eye.y,-35.};
    for(unsigned i=0;i<data.count;i++){
        const auto& src=spec[i];
        if(!(src.zone>=0&&src.zone<=7&&src.zone==int(src.zone)&&src.mobile>=0&&src.mobile<=1&&
             src.seed>=0&&src.seed<=1))return 0;
        auto& r=rods[i];
        const auto link=links?links[i]:Link{-1,0};
        if(link.parent< -1||link.parent>=int(i)||!(link.attach>=0&&link.attach<=1)||
           (link.parent>=0&&(src.zone==ain::portrait::Tied||!src.mobile)))return 0;
        r.parent=link.parent<0?nullptr:rods+link.parent;r.attach=link.attach;
        r.hasChildren=false;
        if(link.parent>=0)rods[link.parent].hasChildren=true;
        r.overhang=probes+used;
        r.overhangs=extra?counts[i]:0;
        if(r.overhangs>total-used)return 0;
        double previous=0.;
        for(unsigned j=0;j<r.overhangs;j++){
            const auto& probe=r.overhang[j];
            if(!(probe.arc>=previous&&probe.arc<=knots-1&&mag(probe.position())<2600.))return 0;
            previous=probe.arc;
        }
        used+=r.overhangs;
        r.g.zone=int(src.zone);r.g.mobile=src.mobile;r.g.seed=src.seed;
        for(int j=0;j<knots;j++){
            auto p=vectorOf(src.rest+3*j);
            if(!finite(p)||mag(p)>2400||!(src.radius[j]>0&&src.radius[j]<120))return 0;
            if(j&&mag(p-r.g.rest[j-1])<.0001)return 0;
            r.g.rest[j]=p;r.width[j]=src.radius[j];
        }
        r.bind(surface);
    }
    if(used!=total)return 0;
    size=data.count;
    return size;
}
unsigned groomSteps(){return steps;}
int groomStep(float time,float angle,float cosine,float sine,float wx,float wy,float wz){
    if(!size||!__builtin_isfinite(time+angle+cosine+sine+wx+wy+wz)||
       magnitude(cosine*cosine+sine*sine-1.)>.001)return 0;
    Frame input{time,angle,cosine,sine,{wx,wy,wz}};
    constexpr double dt=1./120.;
    const double elapsed=double(time)-last.time;
    if(!ready||elapsed<0.||elapsed>.25||magnitude(angle-last.angle)>1.45){
        groomReset();integrate(input,input,1.,dt,true);ready=true;
    }else if(elapsed==0.)return 1;
    else{
        remainder+=elapsed;
        while(remainder>=dt-3.e-7){
            remainder-=dt;
            integrate(last,input,clamp01(1.-remainder/elapsed),dt,false);
            ++steps;
        }
    }
    last=input;output();return 1;
}
}
#ifndef __wasm__
int main(int argc,char** argv){
    if(argc!=4)return 2;
    FILE* in=std::fopen(argv[1],"rb");
    if(!in)return 3;
    unsigned n=unsigned(std::fread(bytes,1,sizeof(bytes),in));
    bool complete=std::fgetc(in)==EOF;
    std::fclose(in);
    if(!complete||!groomBind(n))return 4;
    FILE* input=std::fopen(argv[2],"rb");
    FILE* out=std::fopen(argv[3],"wb");
    if(!out||!input)return 5;
    unsigned frames=0;
    Frame f;
    while(std::fread(&f,1,sizeof(f),input)==sizeof(f)){
        if(!groomStep(f.time,f.angle,f.cosine,f.sine,f.wind[0],f.wind[1],f.wind[2]))return 6;
        if(std::fwrite(transforms,sizeof(transforms[0]),size,out)!=size)return 7;
        ++frames;
    }
    if(!std::feof(input)||!frames||std::fclose(input)||std::fclose(out))return 8;
    std::printf("{\"frames\":%u,\"steps\":%u,\"guides\":%u,\"accepted\":%u,\"attempts\":%u,"
                "\"rootMm\":%.9g,\"lengthErrorMm\":%.9g,\"headExtraMm\":%.7g,\"garmentMm\":%.7g,"
                "\"maxSpeedMmSec\":%.7g}\n",frames,steps,size,stats.accepted,stats.attempts,
                stats.root,stats.stretch,stats.scalpLoss,stats.coatDepth,stats.speed);
    return 0;
}
#endif
