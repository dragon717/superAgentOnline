#include "Play/BoarReturn.h"
#include "Tide/Return.h"
#include <fstream>
#include <cassert>
#include <iostream>
using namespace ain;
using namespace ain::play;
namespace {
struct Report {
    size_t code=0,clay=0,live=0;
    explicit Report(const Model& m){
        for(const auto& group:m.w.parts)for(const auto& q:group.tris){
            assert(std::isfinite(length(q.a)+length(q.b)+length(q.c)+q.tone));
            const int swatch=int(q.tone);
            if(swatch==dye::Flare)++code;
            else if(swatch==dye::Chalk)++clay;
            else ++live;
        }
    }
};
Report image(const Session& s){
    Model model;boar(model,s);
    return Report(model);
}
void restart(const World& world,int hz){
    Session s;s.mode=Entry::Field;s.page=Page::Hidden;
    auto step=[&](int n){while(n--)s.advance(world,{},1./hz);};
    auto order=[&](Order o){Command cmd;cmd.order=o;s.advance(world,cmd,1./hz);};
    auto& b=s.sim.boar;
    const auto normal=image(s);
    assert(!normal.clay&&normal.live>5000);
    order(Order::Challenge);
    assert(b.active()&&b.assembledAt<0.);
    s.wound(100.,b.p,.11);
    step(2*hz);
    const auto rewards=s.kept.defeats;
    const auto chest=s.kept.chest.p;
    assert(b.phase==Phase::Down&&image(s).live==0);
    order(Order::Restart);
    assert(b.phase==Phase::Approach&&b.assembledAt>=0.&&s.kept.defeats==rewards);
    assert(length(b.p-chest)>1.5&&length(s.kept.chest.p-chest)==0.);
    step(hz/8);
    const auto start=image(s);assert(start.code>1000&&start.clay==0&&!start.live);
    const double time=s.sim.now;s.stopped=true;step(hz/4);
    assert(s.sim.now==time&&image(s).code==start.code);
    s.stopped=false;
    step(int(hz*.64));
    const auto middle=image(s);assert(middle.code>0&&middle.clay>500&&!middle.live);
    const auto snapshot=s.sim;
    step(hz);const auto final=image(s);
    assert(!final.clay&&final.live>5000&&s.kept.defeats==rewards);
    s.sim=snapshot;
    assert(image(s).clay==middle.clay);
    s.wound(5,b.p,.11);
    const auto hit=image(s);
    assert(b.hp==95.&&hit.live>5000&&!hit.clay);
    std::cout<<"PASS M01 "<<hz<<" Hz, glyph "<<start.code<<" form "<<middle.clay
             <<" full "<<final.live<<", stop, replay, wound, one reward"<<std::endl;
}
void creek(){
    tide::Encounter model;
    for(int j:{0,1}){
        auto& beast=model.s.beasts[j];
        tide::rig::Mesh mesh;
        std::ifstream file(j?"Art/Tide/B.mesh":"Art/Tide/A.mesh",std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)),{});
        assert(mesh.load(data.data(),data.size()));
        tide::arrival::Sequence show;
        show.bind(mesh);
        int groups[3]{};
        for(const auto& v:mesh.v){
            auto mark=show.mark(v);assert(mark.order>.021&&mark.order<.98);
            ++groups[int(mark.layer)];
        }
        assert(groups[0]&&groups[1]&&groups[2]&&groups[0]+groups[1]+groups[2]==int(mesh.v.size()));
        people::Mesh digits;
        show.glyphs(digits,beast,tide::rig::Pose(beast,.42),show.at(beast,.42),tide::approach+tide::up);
        assert(digits.indices.size()>6000);
        const auto saved=digits.vertices;
        show.glyphs(digits,beast,tide::rig::Pose(beast,5.),show.at(beast,5.),tide::approach+tide::up);
        assert(digits.indices.empty());
        show.glyphs(digits,beast,tide::rig::Pose(beast,.42),show.at(beast,.42),tide::approach+tide::up);
        assert(saved.size()==digits.vertices.size());
        for(size_t i=0;i<saved.size();i++)assert(length(saved[i].position-digits.vertices[i].position)<1.e-8);
        beast.flinch=1.;
        assert(show.at(beast,1.).light==1.);
        std::cout<<"PASS G0"<<j+1<<" height "<<show.top<<" groups "<<groups[0]<<" "<<groups[1]<<" "<<groups[2]<<" glyphs "<<digits.indices.size()/3<<std::endl;
    }
}
}
int main(){
    World w;build(w);
    for(int hz:{30,60,90,120})restart(w,hz);
    creek();
}
