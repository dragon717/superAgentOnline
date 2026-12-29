#include "Play.h"
#include "FieldSound.h"
#include "../Spatial/Geography.h"

namespace ain::breakage {
double Face::ray(V o,V d)const{
    const auto u=b-a,v=c-a,q=cross(d,v);
    const double det=dot(u,q);
    if(std::abs(det)<1.e-11)return 1.e8;
    const V w=o-a;
    const double x=dot(w,q)/det;
    if(x< -1.e-6 || x>1.000001)return 1.e8;
    const auto h=cross(w,u);
    const double y=dot(d,h)/det;
    if(y< -1.e-6 || x+y>1.000001)return 1.e8;
    const double t=dot(v,h)/det;
    return t>.00001?t:1.e8;
}
V Face::nearest(V p)const{
    const auto n=cross(b-a,c-a);
    const double nn=dot(n,n);
    if(nn>1.e-16){
        const auto projected=p-n*(dot(p-a,n)/nn);
        if(dot(cross(b-a,projected-a),n)>=0. && dot(cross(c-b,projected-b),n)>=0. &&
           dot(cross(a-c,projected-c),n)>=0.)return projected;
    }
    auto q=play::closest(p,a,b);
    for(auto next:{play::closest(p,b,c),play::closest(p,c,a)})
        if(dot(next-p,next-p)<dot(q-p,q-p))q=next;
    return q;
}
void Catalog::bindSheet(V a,V b,V c){
    const V lo{std::min({a.x,b.x,c.x}),std::min({a.y,b.y,c.y}),std::min({a.z,b.z,c.z})};
    const V hi{std::max({a.x,b.x,c.x}),std::max({a.y,b.y,c.y}),std::max({a.z,b.z,c.z})};
    sheetLo={std::min(sheetLo.x,lo.x),std::min(sheetLo.y,lo.y),std::min(sheetLo.z,lo.z)};
    sheetHi={std::max(sheetHi.x,hi.x),std::max(sheetHi.y,hi.y),std::max(sheetHi.z,hi.z)};
    for(int x=cell(lo.x*6.);x<=cell(hi.x*6.);++x)
        for(int y=cell(lo.y*6.);y<=cell(hi.y*6.);++y)sheets[key(x,y)].push_back({a,b,c});
}
water::Surface Catalog::sheetAt(V p)const{
    if(p.x<sheetLo.x || p.y<sheetLo.y || p.x>sheetHi.x || p.y>sheetHi.y || p.z<sheetLo.z-1.)return {};
    const auto it=sheets.find(key(cell(p.x*6.),cell(p.y*6.)));
    if(it==sheets.end())return {};
    const V top{p.x,p.y,sheetHi.z+1.},down{0,0,-1};
    water::Surface chosen;
    for(const auto& face:it->second){
        const double z=top.z-face.ray(top,down);
        if(z<=chosen.z || z>p.z+1.)continue;
        const auto n=unit(cross(face.b-face.a,face.c-face.a));
        chosen={z,.32,unit(down+n*n.z)*5.6+down*1.1};
    }
    return chosen;
}
double Catalog::hitSheet(V p,V ray,double limit)const{
    if(sheets.empty() || !std::isfinite(limit) || limit<=0.)return limit;
    const auto end=p+ray*std::min(120.,limit);
    if(std::max(end.z,p.z)<sheetLo.z || std::min(end.z,p.z)>sheetHi.z)return limit;
    const int x0=cell(std::max(sheetLo.x,std::min(p.x,end.x))*6.);
    const int y0=cell(std::max(sheetLo.y,std::min(p.y,end.y))*6.);
    const int x1=cell(std::min(sheetHi.x,std::max(p.x,end.x))*6.);
    const int y1=cell(std::min(sheetHi.y,std::max(p.y,end.y))*6.);
    double best=limit;
    for(int i=x0;i<=x1;++i)for(int j=y0;j<=y1;++j){
        const auto h=sheets.find(key(i,j));if(h==sheets.end())continue;
        for(const auto& face:h->second)best=std::min(best,face.ray(p,ray));
    }
    return best;
}
Hit Catalog::trace(const State& state,V o,V dir,double range)const{
    Hit best;
    if(!(length(o)<1.e5 && length(dir)>.5 && range>0.))return best;
    best.distance=std::min(120.,range);
    const auto e=o+dir*best.distance;
    V low{std::min(o.x,e.x),std::min(o.y,e.y),std::min(o.z,e.z)};
    V high{std::max(o.x,e.x),std::max(o.y,e.y),std::max(o.z,e.z)};
    visit(low,high,[&](Id id,const Piece& p){
        if(state.broken(id) || p.kind==Kind::Grass || p.hi[2]<low.z-.01 || p.lo[2]>high.z+.01)return;
        double a=0.,b=best.distance;
        const auto clip=[&](double v,double d,double l,double h){
            if(std::abs(d)<1.e-7)return v>=l && v<=h;
            double near=(l-v)/d,far=(h-v)/d;
            if(near>far)std::swap(near,far);
            a=std::max(a,near);b=std::min(b,far);return a<=b;
        };
        if(clip(o.x,dir.x,p.lo[0],p.hi[0]) && clip(o.y,dir.y,p.lo[1],p.hi[1]) &&
           clip(o.z,dir.z,p.lo[2],p.hi[2]) && a<best.distance){
            if(id<plantBase){
                const auto it=surfaces.find(id);
                if(it==surfaces.end())return;
                for(const auto& face:it->second){
                    const double t=face.ray(o,dir);
                    if(t<best.distance)best={id,t,o+dir*t};
                }
            }else if(a>.001)best={id,a,o+dir*a};
        }
    });
    return best;
}
}
namespace ain::play {
namespace {
using K=breakage::Kind;
inline double variation(uint32_t k){
    k^=k>>16;k*=0x7feb352dU;k^=k>>15;k*=0x846ca68bU;k^=k>>16;
    return double(k&0xffffffu)/16777215.;
}
bool floats(K k){return k==K::Tree || k==K::Wood || k==K::Shrub || k==K::Fabric || k==K::Grass;}
// Terrain never moves with a fracture. Cache only that immutable column,
// never the time-dependent wave or a bridge. Fall back to exact samples at
// the shoreline so a dry fragment cannot create a splash across the bank.
struct Column { double bottom;ain::water::Surface pool; };
Column column(V p){
    struct Cell {int x=-100000000,y=0;Column value{};};
    static thread_local std::array<Cell,16384> cache{};
    const int x=int(std::floor(p.x*4.)),y=int(std::floor(p.y*4.));
    auto exact=[](V q){
        const auto pool=ain::water::level(q);
        return Column{pool.wet() && pool.depth>.15?pool.z-pool.depth:ain::water::floorAt(q),pool};
    };
    auto at=[&](int i,int j){
        auto& c=cache[(uint32_t(i)*257u+uint32_t(j))&(cache.size()-1)];
        if(c.x!=i || c.y!=j){c={i,j,exact({i*.25,j*.25,0.})};}
        return c.value;
    };
    const auto a=at(x,y),b=at(x+1,y),c=at(x,y+1),d=at(x+1,y+1);
    const bool wet=a.pool.wet();
    if(wet!=b.pool.wet() || wet!=c.pool.wet() || wet!=d.pool.wet())return exact(p);
    const double u=p.x*4.-x,v=p.y*4.-y;
    auto sample=[&](double s,double t,double l,double r){return (s+(t-s)*u)*(1.-v)+(l+(r-l)*u)*v;};
    const double bottom=sample(a.bottom,b.bottom,c.bottom,d.bottom);
    if(!wet)return {bottom,{}};
    return {bottom,{sample(a.pool.z,b.pool.z,c.pool.z,d.pool.z),
                    sample(a.pool.depth,b.pool.depth,c.pool.depth,d.pool.depth)}};
}
}
void Session::scatter(V p,V outward,double radius,K kind,uint32_t key,bool giant){
    auto& out=sim.breakage.pieces;
    const double size=std::clamp(radius,.06,2.25);
    const bool plant=kind==K::Grass || kind==K::Shrub;
    if(plant && (out.size()>72 || variation(key)>.21))return;
    const int n=plant?2:std::clamp(4+int(size*4.),4,13);
    for(int i=0;i<n;i++){
        if(out.size()>=176){
            auto remove=std::find_if(out.begin(),out.end(),[](const auto& item){return item.still || item.age>2.5;});
            if(remove==out.end()){
                if(plant)return;
                remove=std::max_element(out.begin(),out.end(),[](auto& a,auto& b){return a.age<b.age;});
                if(remove->age<.12)return;
            }
            *remove=out.back();out.pop_back();
        }
        const auto rnd=[&](int off){return variation(key*67231u+uint32_t(311*i+off));};
        auto d=heading(rnd(1)*2*pi);
        auto direction=unit(d+unit(flat(outward))*.92);
        const double w=size*(.059+.101*rnd(2))*(kind==K::Bridge?.68:1.);
        const double h=(floats(kind)?2.5:1.15)*w;
        const auto loc=p+d*(size*.49*rnd(3))+Z*(w+rnd(4)*size*.30);
        const double drive=(giant?7.2:4.)*std::clamp(size,.45,1.25)*(kind==K::Bridge?.76:1.);
        auto vel=direction*(drive*(.23+.77*rnd(5)))+Z*(drive*(.32+.74*rnd(6)));
        out.push_back({loc,vel,{w*(.6+rnd(7)),h,w*(.49+.68*rnd(8))},
            {12.*rnd(9)-6.,11.*rnd(10)-5.,9.*rnd(11)-4.},d,0.,kind,key,false,false,giant});
    }
}
void Session::impactWorld(V p,V dir,double radius,double power,bool giant,bool inward){
    if(!(power>.001 && radius>0. && length(p)<1.e5 && length(dir)<1.e4))return;
    radius=std::min(radius,26.);
    auto& change=sim.breakage;
    const bool local=giant || (std::abs(p.x-310.)<170. && std::abs(p.y-1507.)<170.);
    bool snapped=false,lumber=false;
    auto collapse=[&](uint32_t id,int band){
        change.spans|=uint32_t(1)<<band;
        const double y=land::bridgeCenterY-20.2+(band+.5)*(40.4/32.);
        const V mid=V{land::bridgeCenterX,y,land::bridgeDeckZ(y)}-origin;
        // One course breaks into separately falling voussoirs across the whole
        // width of the missing span. Keep the broken surface below the tread.
        for(int i=0;i<8;i++){
            if(change.pieces.size()>=176){
                auto drop=std::max_element(change.pieces.begin(),change.pieces.end(),[](auto& a,auto& b){return a.age<b.age;});
                *drop=change.pieces.back();change.pieces.pop_back();
            }
            const auto seed=uint32_t(31*band+i+743);
            const auto a=mid+X*((i-3.5)*1.525)-Z*.28;
            const auto impulse=unit(flat(a-p)+flat(dir)*.47)*(1.1+variation(seed)*1.88);
            const V rot{variation(seed+3)*1.1-.55,variation(seed+99)*3.1-1.55,variation(seed+11)*3.8-1.9};
            const V size{.57+.18*variation(seed+93),.49+.13*variation(seed+7),.21+.15*variation(seed+31)};
            change.pieces.push_back({a,impulse-Z*(.71+1.32*variation(seed+4)),size,rot,{},0.,K::Bridge,id,false,false,local});
        }
    };
    auto hit=[&](uint32_t id,const breakage::Piece& part){
        if(change.broken(id))return;
        if(inward && (part.kind==K::Bridge || part.kind==K::Grass ||
           destruct::isProtectedLocalAnchor(part.centre())))return;
        auto point=part.closest(p);
        double dist=length(point-p);
        if(dist>radius)return;
        if(catalogue && id<catalogue->plantBase){
            const auto it=catalogue->surfaces.find(id);
            if(it!=catalogue->surfaces.end()){
                double actual=radius+.00001;
                for(const auto& face:it->second){
                    const auto q=face.nearest(p);
                    const auto d=length(q-p);
                    if(d<actual){actual=d;point=q;}
                }
                if(actual>radius)return;
                dist=actual;
            }else if(part.kind==K::Bridge)return;
        }
        const auto k=part.kind;
        const double load=power*(1.-.82*smooth(dist/radius));
        if(!change.damage(id,load/breakage::resistance(k),local))return;
        auto& wound=change.loss->at(id);
        wound.at=sim.now;
        const auto push=part.centre()-p+dir*.48;
        wound.azimuth=float(std::atan2(push.x,push.y));
        if(k==K::Tree){
            V root=part.centre()-Z*part.half().z;
            const double r=std::clamp(part.half().x*.72,.105,.69);
            auto tip=root+heading(wound.azimuth)*(part.half().z*1.78);
            const auto layer=ain::water::level(tip);
            tip.z=std::max(ain::water::floorAt(tip)+r*.82,layer.z+r*.21);
            root.z+=r*.82;
            change.logs.push_back({root,tip,r,sim.now,id,local});
        }
        if(k==K::Bridge && part.band<32)collapse(id,part.band);
        if(!snapped && k!=K::Grass){snapped=true;lumber=floats(k);}
        const double size=k==K::Tree?std::clamp(part.half().z*.34,.31,1.8):std::clamp(length(part.half())*.62,.14,1.8);
        auto originPoint=k==K::Tree?part.centre():point;
        if(k==K::Bridge)originPoint.z=part.high().z-.16;
        scatter(originPoint,point-p+dir*.44,size,k,id,local);
        if(inward)for(auto& piece:change.pieces)if(piece.owner==id && piece.age==0.){
            const auto toCore=unit(p-piece.p);
            piece.v=toCore*3.2+unit(cross(toCore,Z))*1.35;
        }
    };
    if(catalogue){
        const V extent{radius,radius,radius};
        const auto preceding=change.spans;
        catalogue->visit(p-extent,p+extent,hit);
        if(preceding!=change.spans){
            // A detached strip between two breaches cannot remain floating.
            auto intact=[&](int j){return j<32 && (change.spans&(uint32_t(1)<<j))==0;};
            for(int i=0;i<32;){
                if(!intact(i)){++i;continue;}
                const int start=i;bool anchored=false;
                for(;intact(i);++i)anchored|=i<=5 || i>=26 || i==10 || i==11 || i==20 || i==21;
                if(anchored)continue;
                for(int j=start;j<i;++j){
                    const auto id=catalogue->bridge[j];
                    if(id && change.damage(id,2.,true))collapse(id,j);
                }
            }
        }
    }
    if(change.spans){
        auto unsupportedItem=[&](V q){
            const double top=land::bridgeSupport(q.x+origin.x,q.y+origin.y,0)-origin.z;
            return std::abs(top-q.z)<1.1 && ((change.spans>>land::bridgeBand(q.y+origin.y))&1u);
        };
        if(kept.fruit.hand<0 && !kept.fruit.stowed && unsupportedItem(kept.fruit.pose.p))kept.fruit.settled=false;
        for(auto& l:sim.logs)if(unsupportedItem(l.p)){l.falling=true;l.settled=false;}
        for(auto& b:sim.blocks)if(unsupportedItem(b.position)){b.free=true;b.resting=false;}
        for(auto& f:change.pieces)if(f.still && unsupportedItem(f.p))f.still=false;
    }
    auto solid=[&](uint32_t id,V c,V h,K k){hit(id,breakage::box(c-h,c+h,k));};
    solid(breakage::trayId,tray-Z*.48,{.32,.25,.55},K::Wood);
    const bool supported=!change.broken(breakage::stumpId);
    solid(breakage::stumpId,firewood-Z*.20,{.38,.38,.22},K::Wood);
    if(supported && change.broken(breakage::stumpId)){
        for(auto& log:sim.logs)if(length(flat(log.p-firewood))<.57 && log.p.z>=firewood.z-.025){
            log.falling=true;log.settled=false;log.omega=.8;
        }
    }
    if(chestSolid())solid(breakage::chestId,kept.chest.p+Z*.38,{.54,.36,.39},K::Metal);
    if(!kept.fruit.stowed && kept.fruit.hand<0){
        const bool whole=!change.broken(breakage::fruitId);
        solid(breakage::fruitId,kept.fruit.pose.p,{appleRadius,appleRadius,appleRadius},K::Fabric);
        if(whole && change.broken(breakage::fruitId))kept.fruit.settled=true;
    }
    for(auto& trunk:change.logs)if(trunk.landed && !trunk.cut){
        const auto q=closest(p,trunk.root,trunk.tip);
        if(length(q-p)<radius+trunk.radius && power>.38){
            trunk.cut=true;
            // A split trunk changes the saved state even if no new object ID broke.
            if(change.loss && change.loss.use_count()>1)change.loss=std::make_shared<breakage::Damage>(*change.loss);
            for(double fraction:{.14,.46,.81})
                scatter(trunk.root+(trunk.tip-trunk.root)*fraction,dir,trunk.radius*1.76,K::Wood,trunk.id,trunk.creek);
            snapped=true;lumber=true;
        }
    }
    for(auto& tree:sim.trees)if(!tree.severed){
        const auto q=closest(p,tree.rootPos,tree.rootPos+Z*flora::treeHeightOf(tree.genome));
        const double r=flora::trunkBaseRadius(tree.genome);
        if(length(q-p)>radius+r || power<.18)continue;
        ++tree.hitCount;
        if(power<.54+r && tree.hitCount<3)continue;
        if(flora::chopTree(tree,q.z-tree.rootPos.z,Z,dir+q-p)){
            snapped=lumber=true;
            scatter(q,dir,r*2.5,K::Wood,tree.treeId,local);
        }
    }
    for(auto& rock:sim.rocks)if(rock.damage<1.){
        const auto basis=axes(rock.yaw);
        const V centre=rock.center+Z*(rock.halfSize.z*.56);
        const auto relative=basis.local(p-centre);
        const auto q=centre+basis.world(breakage::box(-rock.halfSize,rock.halfSize,K::LooseRock).closest(relative));
        if(length(q-p)>radius)continue;
        rock.damage=std::min(1.,rock.damage+power*.47);
        if(rock.damage>=1.){
            snapped=true;
            scatter(q,dir,length(rock.halfSize)*.61,K::LooseRock,rock.rockId,local);
        }
    }
    auto cutVine=[&](const auto& vine){
        const auto q=closest(p,vine.rootPos,vine.rootPos+Z*(vine.growth*vine.climbHeight));
        const bool cut=power>=.19 && length(q-p)<=radius+vine.hostRadius+.08;
        const bool lostSupport=vine.hostTreeId && std::any_of(sim.trees.begin(),sim.trees.end(),
            [&](const auto& tree){return tree.treeId==vine.hostTreeId && tree.severed;});
        if(!cut && !lostSupport)return false;
        scatter(q,dir,.35,K::Shrub,vine.vineId,local);
        return true;
    };
    sim.vines.erase(std::remove_if(sim.vines.begin(),sim.vines.end(),cutVine),sim.vines.end());
    if(giant){
        for(auto& b:sim.blocks){
            if(length(b.position-p)>radius+length(b.half))continue;
            b.free=true;b.resting=false;b.integrity-=power;
            b.velocity=clampLength(b.velocity+unit(b.position-p+Z*.55)*power*2.14,18.);
        }
        for(auto& log:sim.logs){
            if(length(log.p-p)>radius+.41)continue;
            log.falling=true;log.settled=false;
            log.v=clampLength(log.v+unit(log.p-p+Z*.52)*power*2.32,18.);
        }
    }
    if(!giant && !inward && !markers.empty() && change.blows.size()<20)
        change.blows.push_back({p,dir,radius,power});
    if(snapped && !giant && sim.now-change.lastFracture>.23){
        emit(lumber?Sound::Timber:Sound::Stone,p,.35,-1,inward?Element::Vortex:Element::Physical);
        change.lastFracture=sim.now;
    }
}
ain::water::Surface Session::surfaceAt(V p)const{
    const auto pool=ain::water::level(p);
    if(!catalogue || catalogue->sheets.empty() || !(length(p)<1.e5))return pool;
    const auto sheet=catalogue->sheetAt(p);
    return sheet.wet() && sheet.z>pool.z+.05?sheet:pool;
}
double Session::itemFloor(V p)const{
    const double bed=ain::water::floorAt(p);
    double deck=land::bridgeSupport(p.x+origin.x,p.y+origin.y,sim.breakage.spans)-origin.z;
    // Under the arch, restoring a bridge must not teleport a floating item.
    if(deck<=bed || p.z<deck-.33)return bed;
    // The top of an arch stone can stand just above the curved paving.
    // Query the same streamed triangles as feet at the actual XY location.
    if(catalogue){
        const V above{p.x,p.y,deck+.34};
        const int band=land::bridgeBand(p.y+origin.y);
        for(int i=std::max(0,band-1);i<=std::min(31,band+1);++i){
            const auto id=catalogue->bridge[i];
            if(!id || sim.breakage.broken(id))continue;
            const auto it=catalogue->surfaces.find(id);
            if(it==catalogue->surfaces.end())continue;
            for(const auto& face:it->second){
                if(std::max({face.a.z,face.b.z,face.c.z})<=deck)continue;
                const auto t=face.ray(above,-Z);
                if(t>0. && t<.34)deck=std::max(deck,above.z-t);
            }
        }
    }
    return deck;
}
void Session::stepFragments(double dt){
    for(auto& tree:sim.breakage.logs){
        if(tree.cut || tree.landed || sim.now<tree.born+1.08)continue;
        tree.landed=true;
        for(double f:{.38,.72,1.}){
            const auto q=tree.root+(tree.tip-tree.root)*f;
            const auto pool=ain::water::level(q);
            if(pool.wet() && q.z-pool.z<tree.radius+.28)
                sim.waterMotion.strike(q,pool,unit(flat(tree.tip-tree.root))*4.6-Z*(4.+4.*f),
                    tree.radius*(1.+f),1.74,ain::water::Cause::Timber,sim.now);
        }
    }
    auto& shards=sim.breakage.pieces;
    const bool movingWater=!sim.waterMotion.active.empty() || !nearbySwell.active.empty();
    double loudest=0.;V contact{};
    for(auto& f:shards){
        f.age+=dt;
        if(f.still && (!f.wet || !movingWater))continue;
        const auto cell=column(f.p);
        const auto sheet=catalogue?catalogue->sheetAt(f.p):ain::water::Surface{};
        const auto wet=sheet.wet() && sheet.z>cell.pool.z+.05?sheet:cell.pool;
        const auto motion=movingWater && wet.wet()?current(f.p):ain::water::Flow{};
        if(f.still && length(motion.velocity)<.04 && std::abs(motion.rise)<.04)continue;
        f.still=false;
        const double extent=std::min({f.half.x,f.half.y,f.half.z});
        const double submerged=wet.immersion(f.p.z,extent,motion.rise);
        const bool wood=floats(f.kind);
        if(submerged>0. && !f.wet){
            if(f.v.z<-.32)sim.waterMotion.strike(f.p,wet,f.v,length(f.half)*.62,wood?.96:1.31,
                wood?ain::water::Cause::Timber:ain::water::Cause::Stone,sim.now);
            const double distance=length(f.p-head());
            if(distance<15. && f.v.z<-2. && length(f.half)>.24){
                const double strength=sat(length(f.half)*(-f.v.z)*.13)*(.35+.65*(1.-distance/15.));
                if(strength>loudest){loudest=strength;contact=f.p;}
            }
            f.wet=true;
        }
        if(!submerged && f.p.z>wet.z+extent+.045)f.wet=false;
        f.v=f.v+(motion.velocity+wet.stream)*(dt*submerged*(wood?4.1:1.17));
        f.v.z+=(submerged*(wood?17.3:3.82)-9.81)*dt;
        f.v=f.v*std::exp(-dt*(.14+submerged*(wood?4.1:2.7)));
        f.p=f.p+f.v*dt;f.rotation=f.rotation+f.spin*dt;
        f.spin=f.spin*std::exp(-dt*(.52+submerged*3.1));
        const double deck=land::bridgeSupport(f.p.x+origin.x,f.p.y+origin.y,sim.breakage.spans)-origin.z;
        const double floor=std::max(column(f.p).bottom,f.p.z>deck-.33?deck:-1.e6)+extent;
        if(f.p.z<floor){
            f.p.z=floor;f.v.z=std::abs(f.v.z)*.205;
            f.v.x*=.78;f.v.y*=.78;f.spin=f.spin*.57;
            if(length(f.v)<.17)f.still=true;
        }else if(wood && f.wet && length(f.v)<.035 && f.age>2.)f.still=true;
    }
    // Record one close crash for the whole falling course. Do not layer
    // hundreds of splashes over the animals' warnings or a player's steps.
    if(loudest>.18 && sim.now-sim.breakage.lastSplash>.84){
        const bool masked=std::any_of(events.rbegin(),events.rend(),[&](const auto& e){
            return elapsed-e.time<.20 && (e.cue==Sound::Charge || e.cue==Sound::Thunder ||
                   (e.cue==Sound::Splash && e.level>.11));
        });
        if(!masked){
            emit(Sound::Splash,contact,.10+.19*loudest,audio::creekFoley);
            sim.breakage.lastSplash=sim.now;
        }
    }
    shards.erase(std::remove_if(shards.begin(),shards.end(),[](const auto& f){
        return f.age>(f.kind==K::Grass?2.5:18.);
    }),shards.end());
}
} // namespace ain::play

namespace ain::play {
void Session::supportChanged(const World& world){
    if(!canPlay())return;
    auto probe=player.foot;
    if(groundFoot(world,probe)){
        player.foot=probe;unsupported=false;fallSpeed=0.;return;
    }
    // Only a loss of physical support starts a fall. A stationary observer
    // must not remain suspended over a deleted deck.
    unsupported=true;
}
void Session::fall(const World& world,double dt){
    if(!canPlay() || !hasTracking || stopped || dt<=0.)return;
    const auto waterline=ain::water::level(feet());
    const auto start=player.foot;
    const double prior=feet().z;
    fallSpeed=std::min(19.,(fallSpeed+9.81*dt)*
        (waterline.wet() && prior<waterline.z?std::exp(-5.1*dt):1.));
    const double delta=fallSpeed*dt;
    V below=start-Z*delta;
    V probe=below;
    if(groundFoot(world,probe) && probe.z<=start.z+.012 && probe.z>=below.z-.035){
        below=probe;unsupported=false;fallSpeed=0.;
    }else if(below.z<0. && start.z<2.){
        below.z=0.;unsupported=false;fallSpeed=0.;
    }
    player.foot=below;
    player.eyeZ+=below.z-start.z;
    if(waterline.wet() && prior>waterline.z && feet().z<=waterline.z)
        sim.waterMotion.strike(feet(),waterline,-Z*std::max(2.,fallSpeed),.43,2.,ain::water::Cause::Person,sim.now);
}
}
