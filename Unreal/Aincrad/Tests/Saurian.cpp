#include "People/SaurianMotion.h"
#include "Play/Regions.h"
#include "Play/SaurianVisit.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
using namespace ain;
using namespace ain::play;
namespace biped=ain::people::saurian;

namespace {
void visit(const World& floor,const biped::Skin& mesh,int hz){
    Session s;s.mode=Entry::Field;s.page=Page::Hidden;
    const auto step=[&](int count){while(count--)s.advance(floor,{},1./hz);};
    s.player.foot=origin+V{2.96,8.52,0.};
    step(hz);assert(!s.sim.visitor.side); // Old install, no skin.
    s.visitorSpeed=mesh.stride/mesh.period;
    auto& v=s.sim.visitor;
    const auto wins=s.kept.defeats;
    step(hz);
    assert(v.side==1&&v.distance==0.&&!visitor::live(v));
    assert(!visitor::hit(s,visitor::gate,.2,100.,Element::Fire));
    const double started=v.age;
    s.stopped=true;step(hz);assert(v.age==started);
    s.stopped=false;
    Command lost;lost.tracked=false;s.advance(floor,lost,1./hz);assert(v.age==started);
    step(1);assert(s.hasTracking && v.age==started);
    s.mode=Entry::Paused;step(hz);s.mode=Entry::Field;assert(v.age==started);
    step(3*hz);
    assert(v.distance>.8 && !visitor::live(v));
    const auto before=s.sim;
    s.player.foot=origin+visitor::foot(v)-Y*1.27;
    step(hz);
    assert(v.distance<before.visitor.distance+.35&&v.speed==0.);
    const auto held=v.distance;step(hz);assert(v.distance==held);
    s.sim=before;s.player.foot=origin+V{2.96,8.52,0.};
    step(4*hz);
    assert(visitor::live(v) && v.distance==visitor::journey && v.speed==0.);
    const V place=visitor::foot(v);
    assert(!visitor::hit(s,place+X*3.,.2,100.,Element::Fire));
    // Gameplay area impacts use their real damage and radius.
    for(int i=0;i<4;i++)s.area(Element::Fire,place+Z*.78,.7,1.,-Z,-1);
    assert(!visitor::live(v) && v.age<0. && v.health==0.);
    const double born=v.age;
    s.area(Element::Fire,place,.7,1.,-Z,-1);
    assert(v.age==born && !v.health);
    step(5*hz-1);assert(!v.health && !visitor::live(v));
    step(2);assert(v.health==100. && visitor::live(v));
    assert(s.kept.defeats==wins && s.grants==0);
    s.player.foot=origin+X*82.;
    step(1);assert(!v.side);
    std::printf("PASS %d Hz activation, blocked lane, pause, lost input, fire, 5 s respawn and exit\n",hz);
}
void stream(const biped::Skin& mesh,int hz,int frames,bool gale){
    biped::Motion actor;
    assert(std::fwrite(mesh.indices.data(),sizeof(uint32_t),mesh.indices.size(),stdout)==mesh.indices.size());
    std::vector<float> xyz;
    for(int i=0;i<frames;i++){
        const double seconds=i/double(hz);
        const auto pose=biped::MotionSample::enter(mesh,{},seconds,4.16,visitor::journey);
        const auto wind=gale?V{14.,-8.,4.}:V{.72,-.41,.03};
        actor.sample(mesh,pose,seconds,wind);
        xyz.clear();xyz.reserve(3*mesh.points.size());
        for(size_t k=0;k<mesh.points.size();k++){
            auto p=actor.point(mesh,k).position;
            for(auto value:{p.x,p.y,p.z})xyz.push_back(float(value));
        }
        assert(std::fwrite(xyz.data(),sizeof(float),xyz.size(),stdout)==xyz.size());
    }
}
}
int main(int argc,char** argv){
    std::ifstream src("Art/People/Saurian.bin",std::ios::binary|std::ios::ate);
    assert(src&&src.tellg()>60&&src.tellg()<=16*1024*1024);
    std::vector<uint8_t> data(size_t(src.tellg()));
    assert(src.seekg(0).read(reinterpret_cast<char*>(data.data()),data.size()));
    biped::Skin skin;
    assert(skin.load(data.data(),data.size()));
    if(argc>1){
        assert(argc==5&&std::string(argv[1])=="--motion");
        auto a=std::stoi(argv[2]),b=std::stoi(argv[3]);
        assert(a>=1&&a<=120&&b>=1&&b<=1600);
        stream(skin,a,b,std::string(argv[4])=="gale");
        return 0;
    }
    assert(skin.points.size()==359050 && skin.indices.size()==714848*3);
    assert(skin.rest.size()==31 && skin.charts.size()==12 && skin.pins.size()==312);
    assert(!skin.load(data.data(),data.size()-1));
    for(size_t where:{size_t(0),size_t(11),size_t(54),data.size()-5}){
        data[where]^=1;assert(!skin.load(data.data(),data.size()));data[where]^=1;
    }
    assert(skin.points.size()==359050);
    std::ifstream file("LocalProof/Stream/Field.regions",std::ios::binary|std::ios::ate);
    assert(file);
    Regions grid;World floor;
    auto read=[&](uint64_t off,void* dst,size_t n){return bool(file.seekg(off).read(static_cast<char*>(dst),n));};
    assert(grid.open(file.tellg(),read));assert(grid.collision(floor,origin+Y*13.));
    for(int hz:{30,60,90,120})visit(floor,skin,hz);
    biped::Motion a,b;
    double peak=0.,low=1.;
    for(int k=0;k<=480;k++){
        double t=k/60.;
        auto sample=biped::MotionSample::enter(skin,{},t,4.16,visitor::journey);
        a.sample(skin,sample,t);
        b.sample(skin,sample,t,{12.,-5.,3.});
        assert(valid(a.palette.front().r));
        for(auto i:skin.sole)low=std::min(low,a.point(skin,i).position.z);
        for(size_t i=0;i<a.drift.size();i++)peak=std::max(peak,length(a.drift[i]-b.drift[i]));
        if(k%60==0){
            auto stamp=a.panels.front().steps;
            a.sample(skin,sample,t);
            assert(a.panels.front().steps==stamp);
        }
    }
    for(auto& p:a.panels)assert(p.neural.accepted && p.steps>=480);
    assert(low>-.00001 && peak>.001);
    std::printf("PASS AFS1, %.3f mm minimum sole, %.3f mm wind response, 12 NeDO panels\n",low*1000.,peak*1000.);
    a.sample(skin,{},.45);
    assert(a.panels.front().steps==1);
}
