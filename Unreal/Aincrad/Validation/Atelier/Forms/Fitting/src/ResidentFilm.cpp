#include "FieldPortrait.h"
#include "People/TownLife.h"
#include "Play/AF/ResidentCards.h"
#include <cstdio>
using namespace studioPhoto;
using namespace ain::people;
using namespace ain::studio;

namespace {
constexpr int count=180,w=960,h=908;
const char* activity[]={"端壶与围裙","递信与皮包","举瓶与垂袖","抬镜与披肩",
                        "锻打与背带","递果与背心","胸甲与披风","拨弦与长袍"};
// Revisions predating cut-specific finishes have no finish or damp byte.
template<class T>auto stamp(const T& v,int)->decltype(float(v.finish)){
    return unsigned(v.finish)?-1.f-float(v.finish)-float(v.damp)/1020.f:0.f;
}
template<class T>float stamp(const T&,long){return 0.f;}
void actorSurface(const Mesh& mesh,Geometry& g){
    const auto first=unsigned(g.points.size());
    for(const auto& v:mesh.vertices){
        const auto& p=v.position;
        const auto& n=v.normal;
        const bool eye=v.surface==SurfaceGroup::Globe;
        const float kind=eye?-1.f:stamp(v,0);
        g.points.push_back({float(p.x),float(p.y),float(p.z),kind<-1.5f?-1.f-v.metal:.63f,
            float(n.x),float(n.y),float(n.z),eye?.48f:v.rough,float(v.u),float(v.v),kind,float(v.color&0xffffff)});
    }
    for(auto k:mesh.indices){assert(k<mesh.vertices.size());g.indices.push_back(first+k);}
}
}
// Produce one half-width movie per source revision. Use identical input
// clips, AFH4, hair settings, illumination and camera for the two halves.
int main(int argc,char** argv){
    if(argc<3||argc>4){std::cerr<<"ResidentFilm <Art/People> <caption> [neck|tailoring|hands|wind|full]\n";return 1;}
    const bool close=argc==4&&std::string(argv[3])=="neck";
    const bool fitting=argc==4&&std::string(argv[3])=="tailoring";
    const bool hands=argc==4&&std::string(argv[3])=="hands";
    const bool wind=argc==4&&std::string(argv[3])=="wind";
    Portrait room(argv[1]);town::ResidentHeads heads;
    if(!room.read("ResidentHeads",heads))return 2;
    const auto controls=portrait::Controls::field();
    Workshop camera(w,h,2,2048);
    Plate tile(w,h),frame(w,1080);
    Geometry g;
    const double d=room.cast.clips.duration(Motion::Idle);
    for(int i=0;i<int(heads.models.size());i++){
        Person person;
        const auto id=town::Local(i);
        const auto& card=afedit::residents[i];
        const auto& head=heads.models.at(i);
        assert(head.ready());
        frame.rectangle(0,0,w,1080,0xf0f3ee);
        frame.rectangle(0,0,w,95,0x15343c);
        frame.rectangle(38,25,5,42,0xeabc72);
        frame.type(argv[2],65,61,32,0xf4f6f2,.22,false,true);
        frame.type(card.id,345,61,29,0xeabc72,1.4,false,true);
        frame.type(card.name,442,62,34,0xffffff,.2,false,true);
        frame.type(close?"肩颈与转头":activity[i],702,60,25,0xd1e1dc,.12);
        frame.type("AF     /     第一层居民",43,1052,23,0x1c5151,.41,false,true);
        frame.type(close?"肩线跟拍     ·     30 fps":hands?"手与道具     ·     30 fps":
                   wind?"无风／阵风／停风     ·     30 fps":"同机位环视     ·     30 fps",547,1052,22,0x435d61,.37);
        size_t peak=0;
        for(int n=-12;n<count;n++){
            const double t=n/30.,at=1.07+.283*(i%4)+t;
            // Keep the work cycle intact while wind rises and drops.

            auto b=room.cast.clips.sample(Motion::Idle,std::fmod(at/d,1.),{},0.,town::height(id),false);
            town::stature(b,id,0.,at);
            if(wind){
                const double gust=smooth((t-.9)/.25)*(1.-smooth((t-3.36)/.21));
                person.hairFrame.wind=V{3.35,-3.94,.17}*gust;
            }else person.hairFrame.wind={.7*std::sin(2.4*t),-.42,.03};
            town::Life(room.cast,person,head,id,b,at,true).play(Motion::Idle,b.eyes+play::Y*1.9,&controls.actors[i]);
            if(n<0)continue;
            g.clear();
            for(const auto& mesh:person.parts)actorSurface(mesh,g);
            peak=std::max(peak,g.indices.size()/3);
            const double height=town::dimensions[i].crownZ;
            const double phase=n/double(count-1);
            const double yaw=2.*pi*(phase-.089*std::sin(phase*2.*pi));
            Camera c;
            c.span=height*1.198;c.center={0.,.025,height*.521};
            c.eye=c.center+V{std::sin(yaw),std::cos(yaw),.072}*5.2;
            c.shadowSpan=height*1.12;c.radius=.083;c.backdrop=.42;c.floor=2;
            c.stageSize=1.05;c.light=-.674;
            if(close){
                const auto& actual=person.pose;
                const auto midpoint=(actual.shoulder[0]+actual.shoulder[1])*.5;
                const double angle=.262+1.291*std::sin(phase*2.*pi);
                c.span=.514;
                c.center=midpoint+actual.chest.z*(town::dimensions[i].eyeZ-town::dimensions[i].shoulderZ-.073);
                c.eye=c.center+V{std::sin(angle),std::cos(angle),.013}*4.2;
                c.shadowSpan=.671;c.floor=0;c.radius=.034;
            }
            if(fitting){
                const double detail=smooth(phase/.16)*(1.-smooth((phase-.62)/.25));
                const double angle=.049+2.*pi*(phase-.051*std::sin(2.*pi*phase));
                c.span=height*(1.186-detail*.576);
                c.center={0.,.054,height*(.524+.197*detail)};
                c.eye=c.center+V{std::sin(angle),std::cos(angle),.073}*4.65;
                c.shadowSpan=c.span*.99;c.radius=.069-detail*.018;
            }
            if(hands){
                const auto& actual=person.pose;
                const auto hold=[&](int j){
                    const auto& f=person.fingers[j].joints;
                    return f[0]*.20+f[9]*.48+f[8]*.32;
                };
                const bool single=i==1||i==5;
                const V center=single?hold(1):(hold(0)+hold(1))*.5;
                const double zoom=smooth(phase/.23)*(1.-smooth((phase-.79)/.21));
                const double span=single?.45:i==4?.84:i==2||i==7?.745:.562;
                const double angle=(i==7||i==2?-1.:1.)*(.34-1.25*std::sin(phase*pi*1.27));
                const V upper=actual.neck-actual.chest.z*.14+actual.chest.y*.17;
                c.center=upper+(center-upper)*zoom;
                c.span=1.24+(span-1.24)*zoom;
                c.eye=c.center+V{std::sin(angle),std::cos(angle),.087+.14*zoom}*4.45;
                c.shadowSpan=c.span*1.15;c.floor=0;c.radius=.042;
            }
            if(wind){
                const bool rear=i==0||i==1||i==3||i==4||i==6;
                const double angle=(rear?pi:0.)+(i==2?.79:i==6?-.54:.31);
                c.span=i==2||i==6?1.64:1.48;
                c.center={0.,.026,height*.632};
                c.eye=c.center+V{std::sin(angle),std::cos(angle),.065}*4.35;
                c.shadowSpan=height*1.09;c.floor=0;c.radius=.055;
            }
            camera.paint(g,c,tile);
            frame.insert(tile,0,95);
            frame.rectangle(0,95,2,h,0xe3e9e6);frame.rectangle(w-2,95,2,h,0xe3e9e6);
            frame.rectangle(0,91,w,4,0x426165);
            frame.rectangle(0,91,int(w*(i+phase)/heads.models.size()),4,0xeabc72);
            if(std::fwrite(frame.pixels.data(),1,frame.pixels.size(),stdout)!=frame.pixels.size())return 3;
        }
        std::fprintf(stderr,"%s peak %zu triangles\n",card.id,peak);
    }
}
