// Hold one authored pose. Advance only the actual garment and grooming
// clocks, with two independent histories and one locked orthographic camera.
#include "ResidentSurface.h"
#include "People/TownLife.h"
#include "Tide/Trim.h"
#include "Play/Pelt.h"
#include <cstdio>
#include <memory>
using namespace studioPhoto;

namespace {
constexpr int fps=30,frames=6*fps,width=953,height=866;
struct Shot { const char* id;const char* label;V eye,wind;double span; };
constexpr Shot shots[]={
    {"A03","药师   /   垂袖",{-.98,.29,.06},{-.12,.97,0.},.89},
    {"K03","卫队长   /   披风",{.24,-1.,.02},{-.974,-.23,0.},1.34},
    {"A02","信使   /   发尾与披肩",{.65,-1.,.07},{-.88,-.47,0.},.68},
    {"P01","主角一   /   额发",{.35,1.,.10},{-.92,.39,0.},.292},
    {"P02","主角二   /   长发",{.36,-1.,.10},{-.97,-.21,0.},.92},
    {"M01","北门野猪   /   背鬃",{.88,.5,.04},{-.30,.95,0.},.68},
    {"G01","巡行者   /   须束",{.88,.89,.015},{-.61,.79,0.},.94},
    {"G01","巡行者   /   经幡",{.05,-.58,.87},{.30,.95,0.},.70}
};
struct Response {
    Person person;
    Boar pig;
    tide::rig::Trim trim;
};
struct Set {
    Portrait studio;
    town::ResidentHeads heads;
    Traveler travelers[2];
    tide::rig::Mesh giant;
    std::unique_ptr<tide::Encounter> field;
    portrait::Controls gm=portrait::Controls::field();
    Set(const std::string& source,const std::string& creature):studio(source){
        assert(studio.read("ResidentHeads",heads));
        assert(studio.read("Traveler0",travelers[0])&&studio.read("Traveler1",travelers[1]));
        std::ifstream in(creature+"/A.mesh",std::ios::binary);
        std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(in),{});
        assert(giant.load(bytes.data(),bytes.size()));
        field=std::make_unique<tide::Encounter>();
    }
    V resident(Response& sample,int which,double at,V wind,Geometry& geometry){
        const int number=which==0?2:which==1?6:1;
        const auto role=town::Local(number);
        const auto& head=heads.models[number];
        auto& actor=sample.person;
        actor.clear();actor.hairFrame.wind=wind;
        constexpr double clip=1.83;
        auto pose=studio.cast.clips.sample(Motion::Idle,.28,{},0.,town::height(role),false);
        town::stature(pose,role,0.,clip);
        town::Life gesture(studio.cast,actor,head,role,pose,clip,true);
        gesture.act(Motion::Idle);actor.pose=gesture.b;
        gesture.time=at;gesture.dress();gesture.time=clip;
        gesture.hands();auto& cloth=actor.parts[Fabric];
        head.apply(cloth,role,actor.pose,clip,gesture.mood,actor.pose.eyes+Y*1.8,
                   gesture.observation,&gm.actors[number],true);
        town::coiffure(cloth,head,actor.pose,at,true,&gm.actors[number],actor.hairFrame,
                       which==2?&actor.mantle:nullptr);
        gesture.props(Motion::Idle);
        actorSurface(cloth,geometry);
        if(which==2)return actor.pose.eyes-actor.pose.skull.y*.144-Z*.091;
        const auto key=which==0?wear::Piece::LeftDrop:wear::Piece::Cape;
        const auto& surface=actor.wardrobe.panels.cuts[size_t(key)];
        return surface.field[surface.at(surface.fit.columns/2,surface.fit.rows/2)].target-Z*(which==0?.023:.087);
    }
    V frame(Response& sample,int which,double at,V wind,Geometry& geometry){
        geometry.clear();
        if(which<3)return resident(sample,which,at,wind,geometry);
        if(which<5){
            auto& actor=sample.person;auto& wardrobe=actor.wardrobe;
            wardrobe.enabled=true;wardrobe.wind=wind;
            assert(studio.cast.player(actor,travelers[which-3],1,.37,{},.0,at,true));
            for(auto& mesh:actor.parts)actorSurface(mesh,geometry);
            return actor.pose.eyes+actor.pose.skull.world(which==3?V{0.,-.06,.034}:V{0.,-.168,-.211});
        }
        if(which==5){
            sample.pig.p={};sample.pig.facing=Y;
            sample.pig.fur.advance({},0.,wind,0.,1./fps);
            Model body;boarPose(body,sample.pig,.363,{0.,1.5,1.1},0);
            Portrait::prop(geometry,body);
            return {.0,.21,.81};
        }
        const auto& beast=field->s.beasts[0];
        tide::rig::Pose pose(beast,0.);
        if(sample.trim.cloth.empty())sample.trim.bind(giant);
        sample.trim.advance(pose,at,beast.axis*wind.x+beast.side()*wind.y,0.);
        constexpr double scale=.085;
        auto axis=[&](V v){return V{dot(v,beast.axis),dot(v,beast.side()),v.z};};
        auto local=[&](V p){return axis(p-beast.p)*scale;};
        geometry.points.reserve(giant.v.size());
        for(const auto& p:giant.v){
            V q,n;p.evaluate(pose,q,n);Portrait::add(geometry,local(q),axis(n),p.ink&0xffffff,.73f);
        }
        for(const auto& sheet:sample.trim.cloth)sheet.transfer([&](unsigned i,tide::rig::Trim::Output d){
            auto& q=geometry.points[i];
            const V delta=axis(d.offset)*scale;
            q.x+=float(delta.x);q.y+=float(delta.y);q.z+=float(delta.z);
            const V normal{q.nx,q.ny,q.nz};
            const V spun=unit(normal+cross(axis(d.spin),normal));
            q.nx=float(spun.x);q.ny=float(spun.y);q.nz=float(spun.z);
        });
        geometry.indices=giant.indices;
        return which==6?local(tide::rig::point(pose.maps[1],{18.45,.0,6.81})):
                        local(tide::rig::point(pose.maps[0],{-10.84,-3.1,24.92}));
    }
};
}
int main(int argc,char** argv){
    if(argc!=3&&argc!=4)return 2;
    auto set=std::make_unique<Set>(argv[1],argv[2]);
    Workshop room(width,height,2,2048);
    Plate tile(width,height),out(1920,1080);
    Geometry geometry;
    for(int i=0;i<int(std::size(shots));++i){
        const auto& shot=shots[i];
        auto samples=std::make_unique<Response[]>(2);
        Camera camera;camera.span=shot.span;camera.radius=shot.span*.049;
        camera.shadowSpan=shot.span*1.32;camera.backdrop=.43;camera.floor=0;camera.light=-.695;
        out.rectangle(0,0,1920,1080,0xf2f0e9);
        out.rectangle(0,0,1920,102,0x10353b);
        out.rectangle(47,26,6,50,0xeeb775);
        out.type(shot.id,78,66,35,0xf0bd82,1.15,false,true);
        out.type(shot.label,211,65,36,0xfffaf1,.3,false,true);
        out.type("AF    /    NeDO     ·     固定姿势",1321,63,25,0xc9deda,.16);
        out.type("无风",45,1044,28,0x173f3e,.3,false,true);
        out.type("同一机位    /    30 fps",618,1042,23,0x41615e,.23);
        for(int n=-30;n<frames;++n){
            const double t=n/double(fps),now=t+1.;
            const double speed=4.1*smooth((t-.8)/.35)*(1.-smooth((t-3.15)/.29));
            const bool still=argc==4;
            for(int side=0;side<2;++side){
                const V centre=set->frame(samples[side],i,now,unit(shot.wind)*(side?speed:0.),geometry);
                if(n==0&&!side){camera.center=centre;camera.eye=centre+unit(shot.eye)*4.25;}
                if(n<0||(still&&n!=70))continue;
                room.paint(geometry,camera,tile);out.insert(tile,side?967:0,102);
            }
            if(n<0||(still&&n!=70))continue;
            out.rectangle(967,969,953,111,0xf2f0e9);
            out.type(t<.8?"无风":t<3.44?"横风":"停风后",1014,1044,28,0x173f3e,.3,false,true);
            out.rectangle(1172,1023,360,8,0xd7ddd6);
            out.rectangle(1172,1023,int(360*speed/4.1),8,0x237a76);
            char label[96];std::snprintf(label,sizeof(label),"%.1f m/s      %02d / %02d",speed,i+1,int(std::size(shots)));
            out.type(label,1571,1042,25,0x1b4544,.41);
            out.rectangle(0,99,1920,3,0x376566);
            out.rectangle(0,99,int(1920.*(n+1)/frames),3,0xeeb775);
            if(still){out.png(std::string(argv[3])+"/Gust-"+std::to_string(i)+".png");break;}
            if(std::fwrite(out.pixels.data(),1,out.pixels.size(),stdout)!=out.pixels.size())return 3;
        }
        std::fprintf(stderr,"NeDO %02d %s\n",i+1,shot.id);
    }
}
