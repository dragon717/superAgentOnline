#include "Tide/FirstFloor.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace ain;
using namespace ain::play;
using Cause=ain::water::Cause;
int main(){
    const V pond{-5.54,3.90,.0227};
    const auto surface=ain::water::level(pond);
    assert(surface.wet() && std::abs(surface.z-pond.z)<1.e-6);
    const auto river=tide::creekOffset+V{-4.85,-3.63,3.88};
    const auto layer=ain::water::level(river);
    assert(layer.wet() && layer.depth>1.);
    assert(!ain::water::level(tray).wet());
    assert(ain::water::level(V{190,-4763,0}-origin).wet());
    assert(ain::water::level(V{674,-2503,3}-origin).wet());
    water::Contact sweep;
    water::Ripples thin;
    assert(!thin.track(sweep,pond+Z*.15,surface,.05,1.,Cause::Blade,0.));
    assert(thin.track(sweep,pond-Z*.28,surface,.05,1.,Cause::Blade,.026));
    assert(thin.active.size()==1 && std::abs(thin.active.front().at.z-pond.z)<1.e-6);
    water::Contact interface;
    water::Ripples waves;
    auto hand=[&](double t,double h){return waves.track(interface,pond+Z*h,surface,.035,.5,Cause::Hand,t);};
    assert(!hand(0.,.08) && !hand(.05,.02));
    assert(hand(.1,-.004) && waves.active.size()==1);
    const auto first=waves.active.front();
    assert(first.born==.1 && std::abs(first.at.z-pond.z)<1.e-8);
    for(int k=1;k<13;k++)assert(!hand(.1+k*.02,-.004));
    assert(waves.active.size()==1);
    assert(hand(.4,.03));
    assert(!hand(.405,-15.));
    assert(!hand(.45,.08));
    waves.age(7.);
    assert(waves.active.empty());
    waves.strike(pond,{},-Z*3.,.6,1.,Cause::Stone,8.);
    assert(waves.active.empty());
    waves.strike(river,layer,-Z*9.,1.3,1.2,Cause::Step,9.);
    const auto light=waves.active.back();
    waves.strike(river,layer,-Z*16.,4.41,6.,Cause::Stomp,9.);
    const auto heavy=waves.active.back();
    assert(heavy.lift>light.lift*2. && heavy.spray>4. && heavy.lift>1.);
    const double near=water::height(heavy,heavy.radius*.84,0.);
    const double travel=water::height(heavy,heavy.radius*.84+heavy.speed*.7,.7);
    assert(near>travel && travel>.31 && water::height(heavy,20.,heavy.life+.1)==0.);
    water::Map pixels;
    assert(pixels.build(river,waves,9.1));
    int bright=0,raised=0,trough=0;
    for(auto p:pixels.pixels){bright+=p.a>120;raised+=p.b>140;trough+=p.b<118;}
    assert(bright>10 && raised>10 && trough>10);
    auto saved=pixels.pixels;
    assert(pixels.build(river,waves,9.1));
    assert(std::memcmp(saved.data(),pixels.pixels.data(),saved.size()*sizeof(water::Texel))==0);
    for(int i=0;i<120;++i)waves.strike(river,layer,X,.03,.3,Cause::Hand,9.12);
    assert(waves.active.size()<=48 && std::any_of(waves.active.begin(),waves.active.end(),[](auto& p){return p.cause==Cause::Stomp;}));
    assert(!pixels.build(river+X*120,waves,9.2));
    waves.age(15.);
    assert(!pixels.build(river,waves,15.));
    Session g;g.mode=Entry::Field;g.page=Page::Hidden;
    g.kept.fruit.stowed=true;
    auto move=[&](double time,double h){
        g.sim.now=time;auto& finger=g.hand[0];
        finger.valid=true;finger.grasp.p=pond+Z*.2;finger.tip=pond+Z*h;
        g.touchWater({});
    };
    move(1.,.06);move(1.05,.025);
    assert(g.sim.waterMotion.active.empty());
    move(1.1,-.016);
    assert(g.sim.waterMotion.active.size()==1 && g.sim.waterMotion.active[0].cause==Cause::Hand);
    g.hand[0].valid=false;g.sim.now=1.13;g.touchWater({});
    move(1.16,-.013);
    assert(g.sim.waterMotion.active.size()==1);
    g.sim.now=2.;g.area(Element::Water,river,.85,.88,-Z,-1);
    assert(g.sim.waterMotion.active.back().cause==Cause::Magic);
    {
        Session loose;loose.mode=Entry::Field;loose.page=Page::Hidden;
        loose.player.foot=river+origin;loose.player.eyeZ=loose.player.foot.z+eyeHeight;
        loose.sim.blocks.clear();
        for(int i=0;i<2;++i){
            Block block;block.free=true;block.half={.17,.14,.14};block.burn=1.;
            block.material=i?Material::Oak:Material::Stone;
            block.position=river+X*(i?1.:-1.)+Z*.84;block.velocity=-Z*2.6;
            loose.sim.blocks.push_back(block);
        }
        auto& log=loose.sim.logs.front();log.p=river+Y*1.3+Z*.88;
        log.falling=true;log.settled=false;log.v=-Z*2.6;
        auto& fruit=loose.kept.fruit;
        fruit.stowed=false;fruit.hand=-1;fruit.settled=false;
        fruit.pose.p=river-Y*.7+Z*.91;fruit.v=-Z*2.6;
        auto initial=fruit.pose.p;
        loose.stopped=true;loose.stepObjects({},.04,true);
        assert(length(fruit.pose.p-initial)<1.e-7);
        loose.stopped=false;
        bool apple=false,wood=false,stone=false;
        for(int i=0;i<360;++i){
            loose.sim.now+=1./90.;loose.stepBody(1./90.);
            loose.stepObjects({},1./90.,false);loose.touchWater({});
            for(const auto& wave:loose.sim.waterMotion.active){
                wood|=wave.cause==Cause::Timber;
                stone|=wave.cause==Cause::Stone;
                apple|=wave.cause==Cause::Fruit;
            }
        }
        auto immersion=[](V at){return ain::water::level(at).z-at.z;};
        const auto& rock=loose.sim.blocks[0];const auto& timber=loose.sim.blocks[1];
        std::fprintf(stderr,"impact sinks %.3f oak %.3f log %.3f fruit %.3f seen %d%d%d\n",
            immersion(rock.position),immersion(timber.position),immersion(log.p),immersion(fruit.pose.p),int(apple),int(wood),int(stone));
        assert(apple && wood && stone);
        assert(rock.resting && immersion(rock.position)>.6 && rock.burn<=0. && timber.burn<=0.);
        assert(std::abs(immersion(timber.position))<.13 && std::abs(immersion(log.p))<.19);
        assert(std::abs(immersion(fruit.pose.p))<appleRadius);
        const auto old=fruit.pose.p;
        auto sub=ain::water::level(old);const V source=old-X*1.08;
        loose.sim.waterMotion.strike(source,sub,X*4.-Z*9.,1.12,3.,Cause::Step,loose.sim.now);
        for(int i=0;i<28;++i){loose.sim.now+=1./90.;loose.stepObjects({},1./90.,false);}
        assert(fruit.pose.p.x>old.x+.005);
        loose.equipped=Tool::Sword;
        loose.physicalHit(river+Z*.53,river-Z*.49,4.);
        assert(loose.sim.waterMotion.active.back().cause==Cause::Blade);
        loose.sim.waterMotion.strike(pond,surface,-Z*2.,.12,1.,Cause::Hand,loose.sim.now);
        tide::Encounter reset;tide::Visit::reset(loose,reset);
        assert(loose.sim.waterMotion.active.size()==1 && loose.sim.waterMotion.active[0].cause==Cause::Hand);
    }
    {
        // Two sloping curtains with air between the lanes. The component
        // under test receives the same vertex layout as the game renderer.
        Session falls;falls.mode=Entry::Field;falls.page=Page::Hidden;
        falls.catalogue=std::make_shared<breakage::Catalog>();
        const V centre{192.,94.,32.};
        for(double x:{-2.,2.}){
            const auto p=centre+X*x;
            V a=p-X-Y+Z,b=p+X-Y+Z,c=p-X+Y-Z,d=p+X+Y-Z;
            falls.catalogue->bindSheet(a,b,c);
            falls.catalogue->bindSheet(c,b,d);
            const auto surface=falls.surfaceAt(p);
            assert(surface.falling() && std::abs(surface.z-p.z)<.0001);
            assert(surface.stream.y>0. && surface.immersion(p.z-2.,.12)==0.);
            const auto cross=falls.trace(p+Y*3.,-Y,5.);
            assert(cross.kind==Species::Water && length(cross.at-p)<.0001);
            auto& palm=falls.hand[0];palm.valid=true;
            palm.grasp.p=p+Z*.58;palm.tip=p+Z*.06;
            falls.sim.now+=.5;falls.touchWater({});
            palm.tip=p-Z*.075;falls.sim.now+=.05;falls.touchWater({});
            assert(!falls.sim.waterMotion.active.empty() && falls.sim.waterMotion.active.back().stream.z<0.);
        }
        assert(!falls.surfaceAt(centre).falling() && falls.trace(centre+Y*3.,-Y,5.).kind!=Species::Water);
        const auto force=falls.current(centre);assert(force.rise==0. && length(force.velocity)==0.);
    }
    tide::Encounter e;tide::Order o;o.foot={16,-10,4.079};o.eye=o.foot+Z*eyeHeight;
    int stamps=0;
    for(int i=0;i<12*60;i++){
        e.advance(o);
        for(auto& event:e.events)if(event.kind==tide::Kind::Stamp){
            ++stamps;
            assert(std::any_of(e.s.swell.active.begin(),e.s.swell.active.end(),[&](auto& w){
                return w.cause==Cause::Stomp && w.spray>4. && std::abs(w.born-event.time)<.0001;
            }));
        }
    }
    assert(stamps==1);
    for(int i=0;i<180;i++)assert(e.reverse());
    for(auto& w:e.s.swell.active)assert(w.cause!=Cause::Stomp && w.born<=e.s.time());
    e.reset();assert(e.s.swell.active.empty());
    printf("PASS above / entry / hold / lift / lost tracking / pond / court / river / lake / magic / reverse. Ordinary %.2fm, stomp %.2fm, spray %.2fm, foam %d\n",light.lift,heavy.lift,heavy.spray,bright);
}
