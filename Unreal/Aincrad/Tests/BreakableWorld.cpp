#include "Tide/FirstFloor.h"
#include "Spatial/Geography.h"
#include <cassert>
#include "Spatial/Finish.h"
#include "Play/Draw.h"
#include <map>
#include <fstream>
#include <iostream>
using namespace ain;
using namespace ain::play;
using K=breakage::Kind;
int main(){
    std::ifstream f("LocalProof/Stream/Field.regions",std::ios::binary|std::ios::ate);
    const auto bytes=f.tellg();
    Regions grid;
    auto read=[&](uint64_t offset,void* dst,size_t n){return bool(f.seekg(offset).read(static_cast<char*>(dst),n));};
    assert(grid.open(bytes,read));
    Session s;s.mode=Entry::Field;s.page=Page::Hidden;
    s.catalogue=grid.objects();const auto& index=*s.catalogue;
    // Audit every baked ID, not just one hand-chosen prop in each class.
    // Check reachability, page references and a low hit followed by a hard hit.
    {
        namespace rf=ain::play::region_file;
        rf::Header h;assert(read(0,&h,sizeof(h)));
        std::vector<rf::RegionPage> pages(h.count);
        assert(read(sizeof(h),pages.data(),pages.size()*sizeof(rf::RegionPage)));
        std::vector<uint8_t> seen(index.plantBase);
        std::vector<rf::Paint> paint;std::vector<rf::Facet> solids;
        auto check=[&](const rf::RegionPage& page,auto& faces,int bit){
            faces.resize(page.count);
            const auto size=faces.size()*sizeof(faces.front());
            assert(read(page.offset,faces.data(),size) && rf::digest(faces.data(),size)==page.checksum);
            for(const auto& face:faces)if(face.piece){
                assert(face.piece<index.plantBase);
                seen[face.piece]|=bit;
            }
        };
        // The display finish is independent of the v6 destructible kind.
        // Check every page so a different prop never borrows the peel palette.
        size_t sheetCount=0,deepCount=0;
        std::map<uint32_t,K> produce;
        std::array<int,int(orchard::Finish::Count)> bands{};
        for(const auto& page:pages){
            if(page.kind==rf::Solid){check(page,solids,2);continue;}
            check(page,paint,1);
            // A page has one water slot. A shallow sheet and a river
            // must stay in different pages in the cooked world.
            bool thin=false,deep=false;
            for(const auto& t:paint)if(t.shade==dye::Pond){
                if(trainingPond(t.shade,t.tone)){
                    assert(inPond(t.a.vec()) && std::abs(t.a.z-.0227)<1.e-6);
                    thin=true;++sheetCount;
                }else{deep=true;++deepCount;}
            }
            assert(!(thin&&deep));
            for(const auto& t:paint){
                if(!orchard::fruit(t.tone))continue;
                const Finish id=Finish(t.shade);
                if(id!=Finish::Timber && id!=Finish::Berry && id!=Finish::Leaves)continue;
                const auto ink=orchard::band(t.tone);
                const V p=t.a.vec()+origin;
                assert(std::abs(p.x-71.)<1.8 && std::abs(p.y+4771.5)<3.2);
                // Keep the top of the display below the customer's wrist.
                assert(std::max({t.a.z,t.b.z,t.c.z})+origin.z<1.);
                assert(t.piece && index.find(t.piece));
                const K kind=index.find(t.piece)->kind;
                assert(kind==K::Stone || kind==K::Fabric);
                ++bands[int(ink)];
                produce[t.piece]=kind;
            }
        }
        assert(sheetCount && deepCount);
        assert(produce.size()==150);
        assert(std::count_if(produce.begin(),produce.end(),[](auto p){return p.second==K::Fabric;})==30);
        for(auto n:bands)assert(n>0);
        size_t painted=0,solid=0;
        for(uint32_t id=1;id<=index.entries.size();++id){
            const auto& part=*index.find(id);
            const auto centre=part.centre();
            const auto key=index.key(index.cell(centre.x),index.cell(centre.y));
            const auto slot=index.cells.find(key);
            assert((slot!=index.cells.end() && std::binary_search(slot->second.begin(),slot->second.end(),id))
                || std::binary_search(index.large.begin(),index.large.end(),id));
            if(id<index.plantBase){
                painted+=bool(seen[id]&1);solid+=bool(seen[id]&2);
            }
            const double resistance=breakage::resistance(part.kind);
            assert(resistance>0.);
            breakage::State probe;
            assert(!probe.damage(id,.20,false) && probe.damage(id,1.,false) && probe.broken(id));
            assert(!probe.damage(id,1.,false));
        }
        std::cerr<<"Audit IDs="<<index.entries.size()<<" draw="<<painted<<"/"<<index.plantBase-1
            <<" solid="<<solid<<" plants="<<index.entries.size()+1-index.plantBase<<"\n";
        assert(painted==index.plantBase-1);
    }
    const V pie{land::bridgeCenterX+.58,land::bridgeCenterY+.5,land::bridgeDeckZ(land::bridgeCenterY+.5)+.045};
    V here=pie;World world;
    assert(grid.collision(world,here) && groundFoot(world,here));
    s.player={here,0.,0.,here.z+eyeHeight};
    std::map<int,int> sets;
    std::map<int,std::vector<uint32_t>> live;
    int reloads=0;
    auto add=[&](int id,bool,const std::vector<RegionTri>& ts){
        assert(!live.count(id));auto& items=live[id];
        for(auto& face:ts)if(face.piece){
            assert(index.find(face.piece));
            assert(!s.sim.breakage.broken(face.piece));
            items.push_back(face.piece);sets[face.piece]++;
        }
    };
    auto drop=[&](int id){assert(live.count(id));for(auto key:live[id])--sets[key];live.erase(id);++reloads;};
    auto load=[&](V foot){
        for(int j=0;j<160;j++){
            assert(grid.tick(foot+Z*eyeHeight,Y,1./60.,add,drop,24000,true));
            if(grid.viewReady())return;
        }
        assert(false);
    };
    load(here);
    uint32_t top=0;
    for(uint32_t id=1;id<index.plantBase;id++){
        auto& q=*index.find(id);
        if(q.kind==K::Bridge && q.band==16){top=id;break;}
    }
    std::cerr<<"Catalogue "<<index.entries.size()<<" top "<<top<<" z="<<here.z<<" faces "<<sets[top]<<"\n";
    assert(top && sets[top]>0);
    const int oldFaces=sets[top];
    const auto down=index.trace(s.sim.breakage,s.head(),-Z,4.);
    assert(down.id==top && std::abs(down.distance-eyeHeight)<.015);
    const auto through=index.trace(s.sim.breakage,V{land::bridgeCenterX-9.,land::bridgeCenterY+.2,4.98}-origin,X,18.);
    assert(through.id!=top);
    // No damage in the clear air below the central arch.
    s.impactWorld(V{land::bridgeCenterX,land::bridgeCenterY+.2,4.98}-origin,X,.30,5.);
    assert(!s.sim.breakage.broken(top));
    const auto clean=s.sim;
    {
        Session dropped;dropped.mode=Entry::Field;dropped.page=Page::Hidden;
        dropped.catalogue=s.catalogue;
        auto& fruit=dropped.kept.fruit;
        fruit.hand=-1;fruit.stowed=false;fruit.settled=false;
        fruit.pose.p=here-origin+Z*.51;
        auto advance=[&](int ticks){
            for(int k=0;k<ticks;k++){
                dropped.sim.now+=1./90.;dropped.stepObjects({},1./90.,false);
                dropped.touchWater({});
            }
        };
        advance(130);
        std::cerr<<"Apple above intact deck, error mm "<<1000.*(fruit.pose.p.z+origin.z-here.z-appleRadius)<<"\n";
        assert(fruit.settled && std::abs(fruit.pose.p.z+origin.z-here.z-appleRadius)<.005);
        assert(dropped.sim.waterMotion.active.empty());
        dropped.impactWorld(here-origin+X*3.4,Y,1.,5.2);
        assert(dropped.sim.breakage.broken(top) && !dropped.sim.breakage.broken(breakage::fruitId));
        advance(130);
        assert(fruit.pose.p.z+origin.z<here.z-2. && !dropped.sim.waterMotion.active.empty());
        dropped.history.push_back({dropped.sim,fruit.pose,fruit.v,true,false});
        tide::Encounter round;tide::Visit::reset(dropped,round);
        assert(dropped.history.empty() && !dropped.sim.breakage.broken(top));
        const auto low=fruit.pose.p;
        advance(3);assert(length(fruit.pose.p-low)<.32);
    }
    s.impactWorld(s.feet(),Y,2.45,.32);
    assert(!s.sim.breakage.broken(top));
    s.impactWorld(s.feet(),Y,2.45,6.2);
    assert(s.sim.breakage.broken(top) && s.sim.breakage.spans);
    const auto ruined=s.sim;
    assert(grid.sync(s.sim.breakage));
    assert(grid.collision(world,here));s.supportChanged(world);
    V point=here;
    assert(!groundFoot(world,point) && s.unsupported);
    load(here);
    assert(sets[top]==0 && reloads>0 && !grid.sync(s.sim.breakage));
    std::cerr<<"Bridge dropped pages "<<reloads<<" fragments "<<s.sim.breakage.pieces.size()<<" span mask "<<s.sim.breakage.spans<<"\n";
    auto fragments=[&](){return std::count_if(s.sim.breakage.pieces.begin(),s.sim.breakage.pieces.end(),
        [&](auto& shard){return shard.owner==top;});};
    const auto initialPieces=fragments();assert(initialPieces>0);
    s.impactWorld(s.feet(),Y,2.45,6.2);
    assert(fragments()==initialPieces);
    grid.sync(s.sim.breakage);
    assert(grid.collision(world,here));load(here);
    bool hitWater=false,bodyWet=false;
    for(int i=0;i<210;i++){
        s.sim.now+=1./90.;
        if(s.unsupported)s.fall(world,1./90.);
        s.stepFragments(1./90.);
        for(auto& w:s.sim.waterMotion.active){
            hitWater|=w.cause==ain::water::Cause::Stone;
            bodyWet|=w.cause==ain::water::Cause::Person;
        }
    }
    std::cerr<<"Feet after drop "<<s.player.foot.z<<" hitWater "<<hitWater<<" bodyWet "<<bodyWet<<" unsupported "<<s.unsupported<<"\n";
    assert(!s.unsupported && s.player.foot.z<here.z-1. && hitWater && bodyWet);
    load(origin);load(here);assert(!sets[top]);
    s.sim=clean;assert(grid.sync(s.sim.breakage) && grid.collision(world,here));
    load(here);
    point=here;
    assert(groundFoot(world,point) && sets[top]==oldFaces);
    assert(!s.sim.breakage.broken(top) && ruined.breakage.broken(top));
    tide::Encounter model;
    auto over=here-tide::site;
    assert(model.s.stand(over)>tide::bed(over)+1.);
    model.s.brokenSpans=ruined.breakage.spans;
    assert(std::abs(model.s.stand(over)-tide::bed(over))<1.e-6);
    auto stoneHitsWater=[&](uint32_t mask){
        tide::Encounter crossing;crossing.s.brokenSpans=mask;
        const auto target=over+Z*(std::max(crossing.s.stand(over),tide::water(over))-over.z+.11);
        auto& rock=crossing.s.pebble;rock.from=over+Z*2.;rock.to=target;rock.span=.42;
        tide::Order input;input.foot=over+Y*8.;input.eye=input.foot+Z*eyeHeight;
        for(int i=0;i<32;++i)crossing.advance(input);
        assert(crossing.s.lureIndex==-2);
        return std::any_of(crossing.s.swell.active.begin(),crossing.s.swell.active.end(),[&](const auto& w){
            return w.cause==ain::water::Cause::Stone && tide::gap(w.at,over)<.25;
        });
    };
    assert(!stoneHitsWater(0) && stoneHitsWater(ruined.breakage.spans));
    s.sim=clean;
    const auto topHalf=(*index.find(top)).half();
    assert(topHalf.x>5.);
    // Every registered material must be reachable by damage, independently
    // of how many draw calls or streamed pages refer to it.
    size_t types[10]={};std::array<uint32_t,10> first{};
    for(uint32_t i=1;i<=index.entries.size();++i){
        auto& a=*index.find(i);
        ++types[int(a.kind)];
        if(!first[int(a.kind)] && length(a.half())<18)first[int(a.kind)]=i;
    }
    int tested=0;
    for(int i=0;i<10;i++)if(first[i]){
        auto id=first[i];auto target=index.find(id)->centre();
        if(auto it=index.surfaces.find(id);it!=index.surfaces.end())target=it->second.front().a;
        s.sim=clean;s.impactWorld(target,X,.35,5.);
        assert(s.sim.breakage.broken(id));++tested;
    }
    assert(tested>=9);
    {
        Session growth;growth.mode=Entry::Field;growth.page=Page::Hidden;
        const auto root=V{-9.,-9.,0.};
        flora::LivingTreeState tree;tree.treeId=8;tree.rootPos=root;
        tree.genome=flora::makeGenome(22,flora::TreeSpecies::Ginkgo,24.);
        growth.sim.trees.push_back(tree);
        destruct::GrowthVine vine;vine.hostTreeId=8;vine.rootPos=root;vine.growth=.88;
        growth.sim.vines.push_back(vine);
        const auto target=root+Z*.88;
        auto hit=growth.trace(target-Y*1.6,Y,3.);
        assert(hit.kind==Species::Solid);
        growth.physicalHit(target-Y*.88,target+Y*.24,6.9);
        assert(growth.sim.trees.front().severed && growth.sim.vines.empty());
        destruct::RockCluster rock;rock.center=root+X*4.;rock.rockId=75;
        growth.sim.rocks.push_back(rock);
        const auto start=rock.center-Y*4.+Z*.89;
        auto ledge=growth.trace(start,Y,6.);
        assert(ledge.kind==Species::Solid);
        growth.impactWorld(ledge.at,Y,.73,3.5,true);
        assert(growth.sim.rocks.front().damage>=1. && growth.trace(start,Y,6.).kind!=Species::Solid);
    }
    s.sim=clean;
    s.impactWorld(tray,Y,.41,4.);
    assert(s.sim.breakage.broken(breakage::trayId)&&s.sim.breakage.broken(breakage::fruitId));
    s.kept.chest.available=s.kept.chest.claimed=true;s.kept.chest.p={5,3,0};
    s.impactWorld(s.kept.chest.p,Y,.71,4.);
    assert(!s.chestReady());
    s.impactWorld(firewood,Y,.34,4.);assert(s.sim.breakage.broken(breakage::stumpId));
    assert(s.sim.logs.front().falling && !s.sim.logs.front().settled);
    auto initial=s.sim.logs.front().p.z;
    for(int frame=0;frame<48;frame++)s.stepBody(1./90.);
    assert(s.sim.logs.front().p.z<initial-.11);
    s.kept.chest.available=true;s.kept.chest.claimed=false;s.kept.earned=true;
    s.kept.noticed=0;s.kept.worldTime=3.;s.kept.chest.p={10,7,0};
    s.player.foot=origin+s.kept.chest.p-Y*.72;s.player.eyeZ=s.player.foot.z+eyeHeight;
    assert(s.spilled() && s.chestReady() && !s.chestSolid());
    assert(s.treasureTarget(s.droppedLoot(1))==1);
    assert(s.claim(1) && s.kept.ore==1 && !s.claim(1) && s.claim(2));
    assert(s.kept.coins==28 && s.grants==1 && !s.claim(3));
    s.sim=ruined;s.player.foot=origin;s.player.eyeZ=origin.z+eyeHeight;
    std::vector<uint8_t> base,record;
    assert(s.save(base) && s.saveMatter(base,record));
    Session restored;restored.catalogue=s.catalogue;
    assert(restored.load(base) && restored.loadMatter(base,record));
    assert(restored.sim.breakage.broken(top) && restored.sim.breakage.spans==ruined.breakage.spans);
    if(index.signature==638820228u){
        // The old v6 release and a re-bake of the lowered counter share
        // this exact object order. A third layout must still be refused.
        auto current=s.catalogue->signature;
        s.catalogue->signature=1832751367u;
        assert(restored.loadMatter(base,record));
        std::vector<uint8_t> legacy;
        assert(s.saveMatter(base,legacy) && legacy==record);
        s.catalogue->signature=current+1;
        assert(!restored.loadMatter(base,legacy));
        s.catalogue->signature=current;
        assert(restored.loadMatter(base,legacy));
    }
    auto unchanged=restored.sim.breakage.loss;
    record[12]^=1;assert(!restored.loadMatter(base,record));record[12]^=1;
    base[9]^=1;assert(!restored.loadMatter(base,record));base[9]^=1;
    assert(restored.sim.breakage.loss==unchanged);
    s.sim=clean;s.impactWorld(here-origin,Y,2.45,6.2,true);
    assert(s.sim.breakage.broken(top));tide::Visit::reset(s,model);
    assert(!s.sim.breakage.broken(top) && !s.sim.breakage.spans);
    for(size_t i=0;i<model.s.objects.size();i++){
        auto& obj=model.s.objects[i];
        if(!obj.intact())continue;
        model.strike(obj.p+Z*.21,Y,.44,4.);
        assert(!obj.intact());
    }
    assert(model.s.broken==int(model.s.objects.size()));
    {
        auto checkPool=[&](V p,bool deep){
            const auto layer=ain::water::level(p-origin);
            assert(layer.wet());
            const double top=layer.z+origin.z;
            const double draft=std::min(layer.depth,ain::water::wadeLimit);
            p.z=top-draft;
            assert(grid.collision(world,p));
            V probe=p;
            const bool placed=groundFoot(world,probe);
            std::cerr<<"Pool "<<p.x<<","<<p.y<<" level="<<top<<" depth="<<layer.depth
                     <<" foot="<<probe.z<<" ready="<<placed<<"\n";
            assert(placed && std::abs(probe.z-p.z)<.012);
            assert(!deep || layer.depth>ain::water::wadeLimit);
            Session swimmer;swimmer.mode=Entry::Field;swimmer.page=Page::Hidden;
            swimmer.player={probe,0.,0.,probe.z+eyeHeight};
            Command move;move.drive=1.;
            for(int k=0;k<24;++k)swimmer.advance(world,move,1./60.);
            assert(swimmer.player.foot.y>p.y+.4);
            assert(swimmer.player.eyeZ>top+.39);
            assert(!swimmer.sim.waterMotion.active.empty());
            if(deep)assert(swimmer.player.foot.y<p.y+.85);
        };
        checkPool({190.,-4763.,0.},false);
        checkPool({1040.,-2488.,3.},true);
        checkPool({-41.,-2851.3,8.2},true);
    }
    std::cout<<"PASS "<<tested<<" materials, 8 local props, fruit/tray/stump/chest, bridge render and collision, return, restore, debris and player water entry\n";
}
