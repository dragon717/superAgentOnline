#include "Play/Draw.h"
#include "Tide/FirstFloor.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace ain;
using namespace ain::play;
static size_t count(const Model& m){
    size_t tris=0;
    for(const auto& part:m.w.parts)tris+=part.tris.size();
    return tris;
}
static size_t draw(const Session& s){
    Model m;encounter(m,s);return count(m);
}
static size_t original(const Session& s){
    Model m;objects(m,s);boar(m,s);heldEquipment(m,s);drawArts(m,s);drawWeather(m,s);return count(m);
}
int main(){
    Session s;s.mode=Entry::Field;s.page=Page::Hidden;
    const auto first=s.player;
    const auto home=original(s);
    assert(draw(s)==home && home>0);
    s.player={tide::site+V{16,-10.,4.079},-.73,.292,4.079+eyeHeight};
    const auto old=original(s);
    const auto base=draw(s);
    assert(base<old/10);
    assert(nearTrialProp(s.head(),s.head()+X*128.) && !nearTrialProp(s.head(),s.head()+X*128.01));
    auto& fruit=s.kept.fruit;
    const auto prior=fruit;
    fruit.stowed=false;fruit.hand=1;fruit.pose.p=s.head()+Y*.44;
    assert(draw(s)>base);
    fruit.hand=-1;assert(draw(s)>base);
    fruit=prior;
    auto& b=s.sim.boar;const auto from=b.p;
    b.p=s.feet()+Y*4;
    assert(draw(s)>base);b.p=from;
    auto& block=s.sim.blocks.front();auto at=block.position;
    block.position=s.feet()+Y*5;
    const auto moved=draw(s);assert(moved>base && moved<old);
    block.position=at;
    const auto chest=s.kept.chest;
    s.kept.chest.p=s.feet()+Y*3;s.kept.chest.available=s.kept.chest.claimed=true;
    assert(draw(s)>base && draw(s)<old);s.kept.chest=chest;
    assert(!s.sim.logs.empty());
    auto& log=s.sim.logs.front();auto wood=log.p;
    log.p=s.feet()+Y*4;assert(draw(s)>base && draw(s)<old);log.p=wood;
    assert(draw(s)==base);
    s.player=first;assert(draw(s)==home);
    std::printf("PASS off-site: %zu to %zu actor triangles, home: %zu, carried/released fruit, moved boar, block, chest and log visible\n",old,base,home);
}
