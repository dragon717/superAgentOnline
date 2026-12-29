// Paired replay of the actual game meshes through the existing Metal fitting room.
// Build against either source tree. The actions below supply inputs, never vertex motion.
#include "People/TownLife.h"
#include "Colour.h"
#include <fstream>
#include <iostream>
#include <cstdio>
#include <cstdlib>
using namespace ain;
using namespace ain::studio;
using namespace ain::people;
namespace {
template<class T> bool read(const char* name,T& value){
    const char* art=std::getenv("SAO_ART");
    if(!art)return false;
    std::ifstream f(std::string(art)+"/People/"+name+".bin",std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),{});
    return f && value.load(data.data(),data.size());
}
void append(Geometry& g,const Mesh& m){
    unsigned base=unsigned(g.points.size());
    for(auto& v:m.vertices){
        const auto p=v.position,n=v.normal;
        double y=.2126*((v.color>>16)&255)+.7152*((v.color>>8)&255)+.0722*(v.color&255);
        g.points.push_back({float(p.x),float(p.y),float(p.z),float(.063+.944*y/255.),
            float(n.x),float(n.y),float(n.z),v.rough,float(v.u),float(v.v),v.surface==SurfaceGroup::Globe?-1.f:0.f,float(v.color)});
    }
    for(auto i:m.indices)g.indices.push_back(base+i);
}
void portraitShot(Mesh& m,Person& actor,const town::ResidentHeads& heads,const Cast& cast,
                  int role,int i,Camera& c){
    auto id=town::Local(role);
    const auto& face=heads.models[role];
    const double t=i/60.;
    double yaw=.95*smooth((t-.33)/.39)-1.38*smooth((t-1.45)/.45)+.43*smooth((t-2.4)/.56);
    auto p=cast.clips.sample(Motion::Idle,0,{},0,town::height(id),false);
    town::stature(p,id,0.,0.);
    p.skull=axes(yaw,.035,-.045*yaw);
    p.eyes=p.head+p.skull.world({0.,.061,.077})*p.scale;
    portrait::State state;state.hairstyle(portrait::Soft);state.set(portrait::Wind,0);
    auto& cache=actor.hairFrame;
    town::Costume(m,p,id,t,true).make(&actor.mantle,cache.wind,cache.rain,&face);
    face.apply(m,id,p,t,.36,p.eyes+Y,0.,&state,true);
    town::coiffure(m,face,p,t,true,&state,cache,id==town::Local::Courier?&actor.mantle:nullptr);
    c.center={0,-.04,town::dimensions[role].eyeZ-(role==7?.225:.105)};
    c.span=role==7?.87:.63;
    c.eye=c.center+V{role==7?1.24:-.80,-2.,.16};
    c.floor=0;
}
}
int main(int argc,char** argv)try{
    if(argc<5)throw std::runtime_error("DeformProof version shot frames width [frame.png]");
    const std::string label=argv[1],shot=argv[2];
    const bool hair=shot=="turn"||shot=="long";
    const bool roll=shot=="roll" || shot=="back";
    const bool pick=shot=="pick";
    const int frames=std::atoi(argv[3]),w=std::atoi(argv[4]),h=w*9/8;
    if(!hair && !roll && !pick && shot!="wind")throw std::runtime_error("unknown shot");
    const bool reverse=std::getenv("ALTERNATE_VIEW")!=nullptr;
    Cast cast;town::ResidentHeads heads;Traveler suit;
    if(!cast.load([](const char* key,auto& target){return read(key,target);})||
       !read("ResidentHeads",heads)||!read(shot=="back"?"Traveler1":"Traveler0",suit))
        throw std::runtime_error("missing game meshes");
    Workshop stage(w,h,2,2048);
    Plate out(w,h);
    Person actor;actor.wardrobe.enabled=true;Geometry g;Mesh m;
    const int take=roll?(shot=="roll"?10:55):pick?12:1;
    const double duration=suit.bank.find(take).duration();
    for(int i=0;i<frames;i++){
        Camera c;g.clear();m.clear();
        const double t=i/60.;
        if(hair){
            portraitShot(m,actor,heads,cast,shot=="long"?7:1,i,c);
            append(g,m);
        }else{
            const double phase=(roll||pick)?std::min(1.,t/duration):0.;
            const double turn=(roll||pick)?.23:1.16*smooth((t-.31)/.70);
            actor.wardrobe.wind=(roll||pick)?V{3.4,-.8,0}:V{4.2,-.95,0}*(smooth(t/.36)*(1.-smooth((t-.99)/.16)));
            if(!cast.player(actor,suit,take,phase,{},turn,t,true))throw std::runtime_error("action");
            for(const auto& part:actor.parts)append(g,part);
            c.center=roll?V{0,0,.76}:V{0,0,.77};
            c.span=roll?1.96:1.13;
            c.eye=c.center+(roll?V{-2.24,-1.51,.27}:V{.41,-2.6,.15});
            if(pick){c.center={0,.1,.48};c.span=1.12;c.eye=c.center+V{-2.3,.8,.11};}
            c.floor=1;
        }
        if(argc>5 && i+1!=frames)continue;
        if(reverse)c.eye=c.center+(hair?V{1.48,-1.5,.61}:V{2.3,-.65,-.18});
        c.shadowSpan=c.span*1.27;c.light=-.63;c.radius=.033*c.span;
        stage.paint(g,c,out);
        if(!label.empty()){
            out.type(label,w*.053,w*.067,w*.026,0xf3ede1,.5,false,true);
            out.type(shot=="turn"?"信使   /   无风转头":shot=="long"?"乐师   /   反向急停":
                shot=="roll"?"前滚   /   便装":shot=="back"?"后滚   /   便装":pick?"俯身   /   拾取":"衣摆   /   停风",w*.053,w*.105,w*.021,0xd2dbe2);
        }
        if(argc>5)out.png(argv[5]);
        else if(std::fwrite(out.pixels.data(),1,out.pixels.size(),stdout)!=out.pixels.size())return 2;
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
