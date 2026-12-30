#pragma once
#include "Play.h"
#include "../Spatial/Architecture.h"

namespace ain::play {
// Detail generator emits local east/north/up metres for both output paths.
// Integral part of the dynamic tone selects a finish, the fraction is value.
namespace dye {
enum Id:int { Chalk=0,Setts=1,Stone=2,Basalt=4,Grass=5,Wall=6,Wood=7,Dirt=8,Slate=9,Terra=10,
   Brass=11,Quartz=12,Lamp=13,Green=14,Pond=15,Iron=16,Red=17,Gold=18,Blue=20,Rough=21,
   Marble=22,Berry=24,Leaf=26,Bark=30,
   Hide=32,Mane,Nose,Tusk,Pupil,AppleSkin,Flesh,DarkWrap,Skin,Steel,Leather,DarkGold,
   Heat,Ember,Flare,Ice,Glacier,Dew,Indigo,Poison,Embers,Ash,Sand,Fern,Wild,Sunflower,Petal,
   Herb,Crack,Silver,Cloud,Glass,Amber,Foam,Cloth,Carbon,BarkFace,Grain,
   Pink,Velvet,Clay,Deep,Inlay,Orange,Runes,Lichen,Reed,Ink,Teeth,RubyCut,Rime,Spray,WetFilm,Condensation,
   FreshWood,FreshStone,Last=FreshStone};
}
// Local scenery encodes the dye in the integral part. Baked lake and
// river faces carry a plain fractional tone, even on the same floor.
inline bool trainingPond(int id,double tone){
    return id==dye::Pond && tone>=dye::Pond && tone<dye::Pond+1.;
}
inline double shade(int id,double value=.69){return id+std::clamp(value,.063,.91);}
double noise(unsigned i);
struct Model {
    World w;
    bool volumetric=false,sceneLens=false;
    Model(){w.parts.reserve(16);begin("Play");}
    void begin(const char* name){w.begin(name,1);}
    void tri(V a,V b,V c,double color){w.tri(a,b,c,color);}
    void quad(V a,V b,V c,V d,double color){w.quad(a,b,c,d,color);}
    void line(V a,V b,double radius,double end,double color,int n=7);
    void ball(V p,V size,double color,int n=12,int rings=8,Basis basis={});
    void box(Pose p,V half,double color,V cut={},double shift=0,double edge=0);
    void band(V c,V x,V y,double r,double width,double color,int n=48,double from=0,double to=2*pi);
    void line(V a,V b,double radius,double color){line(a,b,radius,radius,color);}
};
struct Pigment {double r,g,b,metal,glow;};
Pigment pigment(int id);
void scenery(Model& g);

void boar(Model& g,const Session& s,int study=0);
void boarPose(Model& g,const Boar& b,double now,V eye,int study=0);
void heldEquipment(Model& g,const Session& s);
void drawWeather(Model& g,const Session& s);
enum class GroundPass { All, Animated, Flowers, Scorch };
void drawArts(Model& g,const Session& s,GroundPass pass=GroundPass::All);
void drawSections(Model& g,const Session& s);
void drawGround(Model& g,const Session& s,int first,int end,GroundPass pass);
template<GroundPass Pass> struct GroundRows {
    static_assert(Pass==GroundPass::Flowers || Pass==GroundPass::Scorch);
    static constexpr int rows=8, count=(Sim::width+rows-1)/rows;
    std::array<bool,Sim::width*Sim::width> previous{};
    std::array<bool,count> visible{};
    template<class Upload> void sync(const Session& s,Upload upload){
        for(int i=0;i<count;++i){
            const int first=i*rows*Sim::width,end=std::min(first+rows*Sim::width,Sim::width*Sim::width);
            bool changed=false,any=false;
            for(int j=first;j<end;++j){
                const auto type=s.sim.ground[j].type;
                const bool present=Pass==GroundPass::Flowers ? type==Surface::Bloom :
                    (type==Surface::Char || type==Surface::Flame);
                changed|=previous[j]!=present;
                previous[j]=present;
                any|=present;
            }
            visible[i]=any;
            if(changed){
                Model m;
                if(any)drawGround(m,s,first,end,Pass);
                upload(i,m);
            }
        }
    }
};
void objects(Model& g,const Session& s,bool includeFruit=true,const V* eye=nullptr);
void appleMesh(Model& g,const Apple& a);
// The streamed player can be kilometres from the northern trial. A
// transported fruit or a moving animal must use its own live position.
inline bool nearTrialProp(V eye,V point,double extra=0.){
    const auto d=eye-point;
    const double radius=128.+extra;
    return dot(d,d)<=radius*radius;
}
inline void encounter(Model& g,const Session& s){
    const auto eye=s.head();
    objects(g,s,true,&eye);
    if(nearTrialProp(eye,s.sim.boar.p))boar(g,s);
    heldEquipment(g,s);drawArts(g,s);drawWeather(g,s);
}
} // namespace ain::play
