// Render the same world-space return component at deterministic simulation
// ticks. Never take pixels from a game window or use a baked performance.
#include "ResidentSurface.h"
#include "People/ResidentReturn.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
using namespace studioPhoto;
namespace birth=ain::people::rebuild;

namespace {
struct Scene {
    Portrait room;
    town::ResidentHeads heads;
    birth::FormLibrary forms;
    portrait::Controls controls=portrait::Controls::field();
    Person actor;
    WindLoad breeze{};
    int role=-1;
    double scale=1.;
    explicit Scene(const std::string& data,const std::string& code):room(data+"/People"){
        for(int i=0;i<8;i++)if(code==afedit::residents[i].id)role=i;
        if(role<0)throw std::runtime_error("Unsupported AF subject "+code);
        if(!room.read("ResidentHeads",heads)||!room.read("ResidentForms",forms))
            throw std::runtime_error("Build the AF resident cache before rendering.");
        scale=afedit::residents[role].fit.height*.001;
    }
    static void append(const Mesh& surface,Geometry& g){
        const size_t start=g.points.size();
        actorSurface(surface,g);
        for(size_t i=0;i<surface.vertices.size();i++)if(surface.vertices[i].surface==SurfaceGroup::Trace){
            auto& q=g.points[start+i];q.pad=-.5f;q.tone=2.f;
        }
    }
    void sample(Geometry& geo,Camera& c,double seconds,double duration,bool run,double angle,bool orbit){
        const birth::Timeline tape{duration};
        const auto frame0=birth::Frame::sample(seconds,tape);
        const double extra=std::max(0.,seconds-duration);
        const double now=seconds+3.;
        const birth::Route path{{},Y*(scale*1.54)};
        const auto at=run?path.through(frame0,extra,duration):path.position(frame0);
        const double yaw=angle+(orbit?(-.57+1.10*smooth(frame0.t/.68)+.71*smooth((frame0.t-.68)/.25)):0.);
        c.center=at+Z*(scale*.536);
        c.eye=c.center+(heading(yaw)+Z*.068)*(scale*2.61);
        c.base=at;c.span=scale*1.306;c.radius=.098*scale;
        c.shadowSpan=scale*1.41;c.stageSize=scale*.94;c.light=-.724;
        const auto id=town::Local(role);
        birth::Performance shot{room.cast,actor,heads.models[role],id,0.,now*.87,now,
                                Motion::Idle,at+Y*2.+Z*(scale*.91),true,&controls.actors[role],
                                &breeze,forms.forms[role]};
        shot.show(frame0,path,c.eye,run,extra,duration);
        append(actor.parts[Fabric],geo);
    }
};
}
int main(int argc,char** argv){
    if(argc==2&&std::string(argv[1])=="--stages"){
        const auto& cut=birth::Return::clock;
        std::cout<<"code 0\nform "<<cut.form<<"\nfeature "<<cut.feature<<"\ngarment "<<cut.garment
                 <<"\ndye "<<cut.dye<<"\nlight "<<cut.light<<"\nenter "<<cut.enter<<"\nlive 1\n";
        return 0;
    }
    if(argc!=15)return 2;
    try{
        const int w=std::stoi(argv[3]),h=std::stoi(argv[4]),fps=std::stoi(argv[5]);
        const double duration=std::stod(argv[6]),speed=std::stod(argv[14]);
        const int first=std::stoi(argv[7]),end=std::stoi(argv[8]);
        const bool alpha=std::string(argv[9])=="alpha";
        const bool through=std::string(argv[10])=="run";
        const double angle=std::stod(argv[11])*pi/180.;
        const bool orbit=std::string(argv[12])=="orbit";
        const int samples=std::stoi(argv[13]);
        if(w<=0||w>4096||h<=0||h>4096||samples<1||samples>3||duration<=0.||
           !std::isfinite(duration+angle+speed)||speed<=0.||first<0||first>=end||fps<1||fps>120)return 2;
        auto stage=std::make_unique<Scene>(argv[1],argv[2]);
        Workshop studio(w,h,samples,w>2500?4096:2048);
        Plate out(w,h);Geometry scene;Camera camera;camera.floor=alpha?-3:-4;
        size_t partial=0,solid=0,empty=0;
        for(int k=0;k<end;++k){
            // Pre-roll on a ranged export produces the same solver history
            // as the uninterrupted take. No hidden reset at an edit point.
            const double t=(k+.5)*speed/fps;
            scene.clear();stage->sample(scene,camera,t,duration,through,angle,orbit);
            if(k<first)continue;
            if(scene.indices.empty()){
                // A fully transparent start still has the same dimensions
                // and time base as any other exported frame.
                scene.points.push_back({0,0,-200.,0.,0,0,1,0});
                scene.indices={0,0,0};
            }
            studio.paint(scene,camera,out);
            if(alpha)for(size_t i=3;i<out.pixels.size();i+=4){
                const auto a=out.pixels[i];
                if(!a)++empty;else if(a==255)++solid;else ++partial;
            }
            if(std::fwrite(out.pixels.data(),1,out.pixels.size(),stdout)!=out.pixels.size())return 3;
        }
        std::fprintf(stderr,"%s %d frames, transparent %zu, partial %zu, solid %zu\n",argv[2],end-first,empty,partial,solid);
        if(alpha&&(!empty||!partial))return 4;
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 5;}
}
