#include "Waypoints.h"
#include "Play.h"
#include "PlaneCut.h"
#include <sstream>
#include <iomanip>

namespace ain::play {
const Skill& spell(int i){
    static const Skill list[]={
        {"流火","IGNIS",0xff722d,27,1.25,{},0,Element::Fire},
        {"霜凝","FROST",0x9cecff,22,.16,{},0,Element::Frost},
        {"风压","GALE",0xb0f5ed,26,1.25,{},0,Element::Gust},
        {"繁花","BLOOM",0x94da64,24,.16,{},0,Element::Bloom},
        {"炎爆","NOVA",0xff5624,31,1.65,{},0,Element::Meteor},
        {"奇点","UMBRA",0x9769fb,25,.10,{},0,Element::Vortex},
        {"龙卷","TEMPEST",0x68d4cc,25,.85,{},0,Element::Tornado},
        {"时溯","CHRONOS",0xf1c263,0,.32,{},0,Element::Time},
        {"雷闪","CLEAVE",0xffebbc,36,.15,{},0,Element::Cleave},
        {"凝水","AQUA",0x3fbdf4,25,.93,{},0,Element::Water}};
    return list[std::clamp(i,0,9)];
}
const Skill& art(int i){
    static const Skill list[]={
        {"挥剑","EDGE",0xd1f5f6,2.8,.42,{.157},1,Element::Physical},
        {"流金回旋","ORBIT",0xffb640,1.34,2.25,{.56,.874,1.188},3,Element::Gust},
        {"穿星","LANCE",0xffcc52,6.91,2.13,{.89},1,Element::Gust},
        {"天幕坠光","DAWN",0xffb846,3.31,2.82,{1.32},1,Element::Gust},
        {"赤月震地","RIFT",0xff5526,1.95,3.04,{1.09,1.80},2,Element::Meteor},
        {"绯弧","SCARLET",0xf33324,7.41,2.27,{.926},1,Element::Fire},
        {"月潮","TIDE",0x3fd2ff,2.09,2.22,{.53,.961},2,Element::Water},
        {"霜华","RIME",0x86e1ff,2.61,2.83,{1.416,1.493,1.57,1.647,1.724},5,Element::Frost},
        {"雷闪","CLEAVE",0xffeabb,36,.15,{},0,Element::Cleave}};
    return list[std::clamp(i,0,8)];
}
const char* cueName(Sound cue){
    static const char* keys[]={
        "enter","reveal","touch","dismiss","grip","release","bite","drop","handoff",
        "start","alert","rush","block","hurt","miss","edge","hit","victory","unlock","loot","denied","defeat",
        "charge","swipe","ignition","steam","ice","flower","splash","wind","arc","rumble","stone","timber","split",
        "stop","rewind","restore","cancel","rain","thunder","resident","foot"};
    static_assert(sizeof(keys)/sizeof(keys[0])==size_t(Sound::Foot)+1);
    return keys[static_cast<int>(cue)];
}
V closest(V p,V a,V b){
    V d=b-a;
    return a+d*sat(dot(p-a,d)/std::max(1.e-12,dot(d,d)));
}
int Sim::cell(V p)const{
    if(!std::isfinite(dot(p,p)) || std::abs(p.x)>extent*patch || std::abs(p.y-4)>extent*patch)return -1;
    return (int(std::round((p.y-4)/patch))+extent)*width+int(std::round(p.x/patch))+extent;
}
bool inPond(V p){
    V q=p-V{-5.54,3.9,0};
    return std::hypot(q.x/2.61,q.y/5.28)<1.;
}
bool Sim::water(V p)const{return inPond(p) && at(p)!=Surface::Frost;}
Surface Sim::at(V p)const{
    int k=cell(p);
    if(k<0)return Surface::Turf;
    Surface v=ground[k].type;
    if(inPond(p)&&v!=Surface::Frost)return Surface::Pond;
    return v==Surface::Pond?Surface::Turf:v;
}
void initialState(Sim& s){
    s=Sim{};
    // Each voussoir has its own support relationship. A collapsing
    // keystone can strike the next intact column without a scripted cue.
    auto add=[&](V p,V half,Material material,int column,int tier,int from=-1,int to=-1){
        Block a;
        a.base=a.position=p;a.half=half;a.material=material;
        a.column=column;a.tier=tier;a.from=from;a.to=to;
        a.mass=material==Material::Oak?.43:(material==Material::Clay?.19:1.);
        if(material==Material::Base)a.mass=1.71;
        s.blocks.push_back(a);
        return int(s.blocks.size()-1);
    };
    int tops[4]={-1,-1,-1,-1};
    for(int i=0;i<4;i++){
        V p=shrine+X*((i-1.5)*4.26);
        int last=add(p+Z*.232,{.65,.63,.232},Material::Base,i,0);
        for(int j=0;j<5;j++)last=add(p+Z*(.804+j*.68),{.39,.39,.34},Material::Stone,i,j+1,last);
        tops[i]=add(p+Z*4.064,{.578,.58,.20},Material::Stone,i,6,last);
    }
    for(int i=0;i<3;i++){
        V p=shrine+X*((i-1)*4.26);
        int l=tops[i],r=tops[i+1];
        for(int k=0;k<4;k++)for(int sign:{-1,1}){
            auto& old=sign<0?l:r;
            double a=(k+.5)*pi/9.;
            V v=p+X*(sign*2.13*std::cos(a))+Z*(4.272+2.13*std::sin(a));
            int id=add(v,{.375,.51,.328},Material::Stone,4+i,7+k,old);
            s.blocks[id].angle.y=sign*(a-pi/2.);
            old=id;
        }
        add(p+Z*6.408,{.38,.54,.438},Material::Stone,4+i,11,l,r);
    }
    for(int i=0;i<5;i++){
        double x=3.82+1.07*(i%3);
        int k=add({x,4.75,.50},{.501,.481,.5},Material::Oak,7+i,0);
        if(i<2)add({x,4.75,1.45},{.449,.436,.451},Material::Oak,7+i,1,k);
        else if(i==2)add({x,4.75,1.361},{.294,.294,.36},Material::Clay,7+i,1,k);
        if(i==2)break;
    }
    Log l;
    l.n=24;l.p=firewood+Z*.259;
    for(int j=0;j<l.n;j++)l.contour[j]=radial(2*pi*j/l.n)*.207;
    s.logs.push_back(l);
    for(int y=-Sim::extent;y<=Sim::extent;y++)for(int x=-Sim::extent;x<=Sim::extent;x++){
        V p{x*Sim::patch,4.+y*Sim::patch,0};
        s.ground[(y+Sim::extent)*Sim::width+x+Sim::extent].type=
            inPond(p)?Surface::Pond:(std::abs(p.x-.42*std::sin(p.y))<1.37?Surface::Sand:Surface::Turf);
    }
}
Session::Session(){initialState(sim);}
void Session::emit(Sound cue,V where,double gain,int id,Element e,V direction){
    if(events.size()>=256)events.pop_front();
    events.push_back({cue,where,direction,elapsed,gain,id,e,++serial});
}
V Session::mouth()const{
    // Interaction proxy kept in front of the visor. A button / explicit
    // confirmation is required while held here. Proximity never consumes.
    return head()+heading(player.yaw)*.263-Z*.125;
}
V Session::chestHandle()const{return spilled()?kept.chest.p+Z*.095:kept.chest.p+V{0,-.367,.463};}
V Session::weaponTip()const{
    const auto& h=hand[dominant];
    if(h.valid && length(h.bladeEnd-h.grasp.p)>.26)return h.bladeEnd;
    return head()+axes(player.yaw,player.pitch).world({.4,.8,.32});
}
namespace {
double boxHit(V c,V h,V o,V d,double cap){
    double lo=.0001,hi=cap;
    auto slab=[&](double a,double b,double e){
        if(std::abs(b)<1e-9)return std::abs(a)<=e+1e-8; // include a previously traced face after the world-to-local round trip
        double t=(-e-a)/b,u=(e-a)/b;
        lo=std::max(lo,std::min(t,u));hi=std::min(hi,std::max(t,u));
        return lo<=hi;
    };
    V q=o-c;
    return slab(q.x,d.x,h.x)&&slab(q.y,d.y,h.y)&&slab(q.z,d.z,h.z)?lo:1.e8;
}
bool insideLog(const Log& log,V p){
    p=turn(p-log.p,-log.angle);
    for(int j=0;j<log.n;j++)if(cross(log.contour[(j+1)%log.n]-log.contour[j],p-log.contour[j]).z<0)return false;
    return true;
}
}
Hit Session::trace(V o,V dir,double limit,bool ignoreChest)const{
    V d=unit(dir);
    Hit best;
    best.at=o+d*limit;best.distance=limit;
    auto check=[&](double t,Species k,int id=-1){
        if(t>.00001 && t<best.distance){best.at=o+d*t;best.distance=t;best.id=id;best.kind=k;}
    };
    if(catalogue){
        check(catalogue->hitSheet(o,d,limit),Species::Water);
        const auto part=catalogue->trace(sim.breakage,o,d,limit);
        if(part.id)check(part.distance,Species::Solid,int(part.id));
        for(size_t i=0;i<markers.size();++i){
            const auto& shape=markers[i];
            if(!shape.valid() || shape.hi[2]<=shape.lo[2])continue;
            check(boxHit(shape.centre(),shape.half(),o,d,best.distance),Species::Solid,int(breakage::markerBase+i));
        }
        if(!sim.breakage.broken(breakage::trayId))check(boxHit(tray-Z*.07,{.32,.253,.08},o,d,best.distance),Species::Solid,int(breakage::trayId));
        if(!sim.breakage.broken(breakage::stumpId))check(boxHit(firewood-Z*.2,{.36,.36,.20},o,d,best.distance),Species::Solid,int(breakage::stumpId));
    }
    for(const auto& f:sim.breakage.sections)
        check(slice::ray(f,o,d,best.distance),Species::Solid,int(f.owner));
    // Growth magic and the sculpted rock demonstration spawn outside the
    // streamed catalogue. They must still intercept a blade or a spell.
    for(const auto& tree:sim.trees){
        const double height=tree.severed?tree.cutHeight:flora::treeHeightOf(tree.genome);
        const double r=flora::trunkBaseRadius(tree.genome);
        check(boxHit(tree.rootPos+Z*(height*.5),{r,r,height*.5},o,d,best.distance),Species::Solid);
    }
    for(const auto& rock:sim.rocks)if(rock.damage<1.){
        const auto basis=axes(rock.yaw);
        check(boxHit({},rock.halfSize,basis.local(o-rock.center-Z*(rock.halfSize.z*.56)),
                     basis.local(d),best.distance),Species::Solid);
    }
    for(const auto& vine:sim.vines)if(vine.growth>.02){
        const double h=vine.climbHeight*vine.growth;
        const double r=vine.hostRadius+.08;
        check(boxHit(vine.rootPos+Z*(h*.5),{r,r,h*.5},o,d,best.distance),Species::Solid);
    }
    for(const auto& trunk:sim.breakage.logs)if(trunk.landed && !trunk.cut){
        const auto delta=trunk.tip-trunk.root;
        const auto f=dot(delta,d);
        const auto denom=std::max(.00001,dot(delta,delta)-f*f);
        const auto u=sat((dot(delta,o-trunk.root)-f*dot(d,o-trunk.root))/denom);
        const auto mid=trunk.root+delta*u;
        const double t=dot(mid-o,d);
        if(length(o+d*t-mid)<trunk.radius+.03)check(t,Species::Solid,int(trunk.id));
    }
    if(length(flat(o))<32.){
        if(d.z<-.00001){
            const double t=-o.z/d.z;
            check(t,inPond(o+d*t)?Species::Water:Species::Grass);
        }
    }else if(d.z<-.00001 && length(o)<1.e5){
        // The trial plane is not the elevation of the creek, lake or water court.
        const double finish=std::min(best.distance,96.);
        for(double a=0;a<finish;){
            const auto p=o+d*a;
            const auto waterline=ain::water::level(p);
            const double z=waterline.wet()?waterline.z:ain::water::floorAt(p);
            if(p.z<=z && a>0.){
                double l=std::max(0.,a-.65),h=a;
                for(int k=0;k<8;k++){
                    const double t=(l+h)*.5;const V m=o+d*t;
                    const auto surface=ain::water::level(m);
                    if(m.z>(surface.wet()?surface.z:ain::water::floorAt(m)))l=t;else h=t;
                }
                check(h,ain::water::level(o+d*h).wet()?Species::Water:Species::Grass);
                break;
            }
            if(p.z<z)break;
            if(finish-a<.00001)break;
            a=std::min(finish-.000001,a+.65);
        }
    }
    for(size_t i=0;i<sim.blocks.size();i++){
        const auto& b=sim.blocks[i];
        Basis frame=b.basis();
        V u=frame.local(o-b.position)/b.scale,v=frame.local(d)/b.scale;
        double t=boxHit({},b.half,u,v,best.distance);
        if(const auto* solid=b.geometry();solid && t<best.distance){
            t=best.distance;
            for(const auto& f:*solid)t=std::min(t,breakage::Face{f.a,f.b,f.c}.ray(u,v));
            check(t,b.material==Material::Oak?Species::Wood:Species::Ruin,int(i));
            continue;
        }
        if(t<best.distance && dot(b.cut,u+v*t)>b.cutOffset+.0001){
            if(dot(v,b.cut)>=-.0001)continue;
            t=(b.cutOffset-dot(b.cut,u))/dot(v,b.cut);
            V a=u+v*t;
            if(std::abs(a.x)>b.half.x || std::abs(a.y)>b.half.y || std::abs(a.z)>b.half.z)continue;
        }
        check(t,b.material==Material::Oak?Species::Wood:Species::Ruin,int(i));
    }
    if(sim.boar.active() || sim.boar.phase==Phase::Graze)
        check(boxHit(sim.boar.p+Z*.63,{.59,.77,.578},o,d,best.distance),Species::Boar);
    if(!ignoreChest && chestSolid())check(boxHit(kept.chest.p+Z*.381,{.521,.349,.38},o,d,best.distance),Species::Box);
    if(!sim.breakage.broken(breakage::fruitId) && !kept.fruit.stowed && kept.fruit.hand<0)check(boxHit(kept.fruit.pose.p,{.05,.05,.05},o,d,best.distance),Species::Fruit);
    for(size_t i=0;i<sim.logs.size();i++){
        const auto& l=sim.logs[i];
        double t=boxHit(l.p,{.24,.24,.254},o,d,best.distance);
        if(t>=best.distance)continue;
        for(;t<best.distance && t<limit && std::abs((o+d*t-l.p).z)<.255;t+=.008){
            if(insideLog(l,o+d*t)){check(t,Species::Splint,int(i));break;}
            if(length(flat(o+d*t-l.p))>.367)break;
        }
    }
    return best;
}
namespace {
// Exact distance between the upright player's capsule and a clipped shell.
// Endpoints, interior edge pairs and a through-face crossing cover the
// possible closest features. The mesh and capsule are in the same space.
bool touchesShell(const slice::Mesh& mesh,V low,V high,double radius){
    const auto axis=high-low;
    const double aa=dot(axis,axis),rr=radius*radius;
    auto near=[&](V d){return dot(d,d)<rr;};
    auto edge=[&](V a,V b){
        const V v=b-a,w=low-a;
        const double av=dot(axis,v),vv=dot(v,v),det=aa*vv-av*av;
        const double t=det>1.e-14?sat((aa*dot(v,w)-av*dot(axis,w))/det):0.;
        const auto q=a+v*t;
        return near(q-closest(q,low,high));
    };
    for(const auto& f:mesh){
        const breakage::Face face{f.a,f.b,f.c};
        if(face.ray(low,axis)<=1. || near(face.nearest(low)-low) || near(face.nearest(high)-high) ||
           edge(f.a,f.b) || edge(f.b,f.c) || edge(f.c,f.a))return true;
    }
    return false;
}
}
bool Session::permitted(V p)const{
    for(const auto& landmark:waypoint::sites){
        const auto d=p+origin-landmark.statue();
        if(std::abs(d.z)<1. && dot(flat(d),flat(d))<1.58*1.58 &&
           length(flat(d))<length(flat(player.foot-landmark.statue())))return false;
    }
    for(const auto& part:sim.breakage.sections){
        if(length(p+Z*.86-part.p)>part.radius+1.2)continue;
        auto frame=slice::pose(part);
        const auto from=frame.local(p+Z*.24),to=frame.local(p+Z*1.64);
        if(touchesShell(*part.faces,from,to,bodyRadius))return false;
    }
    for(const auto& tree:sim.trees){
        if(tree.severed || tree.rootPos.z>p.z+bodyHeight || tree.rootPos.z+flora::treeHeightOf(tree.genome)<p.z)continue;
        const double clearance=flora::trunkBaseRadius(tree.genome)+bodyRadius;
        if(length(flat(p-tree.rootPos))<clearance && length(flat(p-tree.rootPos))<length(flat(feet()-tree.rootPos)))return false;
    }
    for(const auto& rock:sim.rocks)if(rock.damage<1.){
        const V center=rock.center+Z*(rock.halfSize.z*.56);
        if(center.z-rock.halfSize.z>p.z+bodyHeight || center.z+rock.halfSize.z<p.z+.22)continue;
        const auto delta=axes(rock.yaw).local(p-center);
        if(std::abs(delta.x)<rock.halfSize.x+bodyRadius && std::abs(delta.y)<rock.halfSize.y+bodyRadius &&
           length(flat(p-center))<length(flat(feet()-center)))return false;
    }
    for(const auto& trunk:sim.breakage.logs)if(trunk.landed && !trunk.cut){
        const V point=closest(p,trunk.root,trunk.tip);
        if(trunk.radius>.115 && point.z+trunk.radius>p.z+.19 &&
           point.z-trunk.radius<p.z+bodyHeight && length(flat(p-point))<trunk.radius+bodyRadius)return false;
    }
    if(length(flat(p))>42)return true;
    // The northern training pond is crossed by freezing it. Its banks
    // remain reachable by the hands, sword and movable objects.
    if(sim.water(p) && sim.at(feet())!=Surface::Pond)return false;
    auto near=[p](V a,double r){return length(flat(a-p))<r;};
    if((!sim.breakage.broken(breakage::trayId) && near(tray,.623))||
       (!sim.breakage.broken(breakage::stumpId) && near(firewood,.609))||
       (chestSolid() && near(kept.chest.p,.791)))return false;
    for(const auto& b:sim.blocks){
        V h=b.extent();
        if(const auto* mesh=b.geometry()){
            if(length(p+Z*.86-b.position)>length(h)+1.2)continue;
            const Pose pose{b.position,b.basis()};
            const auto from=pose.local(p+Z*.24)/b.scale,to=pose.local(p+Z*1.64)/b.scale;
            if(touchesShell(*mesh,from,to,bodyRadius/b.scale))return false;
            continue;
        }
        if(b.position.z+h.z<p.z+.21 || b.position.z-h.z>p.z+bodyHeight)continue;
        V q=b.basis().local(p+Z*std::clamp(b.position.z-p.z,.21,1.7)-b.position);
        if(std::abs(q.x)<h.x+.3 && std::abs(q.y)<h.y+.3 &&
           std::abs(q.z)<h.z+.30 && dot(q,b.cut)<b.cutOffset*b.scale+.3)return false;
    }
    return true;
}
std::string Session::summary()const{
    std::ostringstream o;
    int gone=0;
    for(const auto& b:sim.blocks)gone+=b.free;
    o<<std::fixed<<std::setprecision(2)<<"time="<<elapsed<<" local="<<feet().x<<","<<feet().y
     <<" hp="<<sim.health<<" boar="<<sim.boar.hp<<" phase="<<int(sim.boar.phase)
     <<" ruins="<<gone<<" apple="<<kept.fruit.bites<<" owner="<<kept.fruit.hand
     <<" chest="<<kept.chest.available<<"/"<<kept.chest.claimed
     <<" ore="<<kept.ore<<" gold="<<kept.coins<<" action="<<serial;
    return o.str();
}
} // namespace ain::play
