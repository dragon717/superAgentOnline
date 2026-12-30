// Render the same world-space return component at deterministic simulation
// ticks. Never take pixels from a game window or use a baked performance.
#include "ResidentSurface.h"
#include "People/ResidentReturn.h"
#include "People/SaurianMotion.h"
#include "Play/BoarReturn.h"
#include "Tide/Return.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
using namespace studioPhoto;
namespace birth=ain::people::rebuild;
namespace biped=ain::people::saurian;

namespace {
struct Scene {
    std::unique_ptr<Portrait> room;
    Boar pig;
    biped::Skin skin;
    biped::Motion gait;
    Mesh rawSkin,formed,script;
    double last=0.,lastFoot=0.;
    tide::rig::Mesh giant;
    tide::rig::Trim trim;
    tide::arrival::Sequence sequence;
    std::unique_ptr<tide::Encounter> encounter;
    town::ResidentHeads heads;
    birth::FormLibrary forms;
    portrait::Controls controls=portrait::Controls::field();
    Person actor;
    WindLoad breeze{};
    int role=-1;
    double scale=1.;
    explicit Scene(const std::string& data,const std::string& code){
        if(code=="M01"){role=10;return;}
        if(code=="M02"){
            std::ifstream in(data+"/People/Saurian.bin",std::ios::binary|std::ios::ate);
            if(!in || in.tellg()<60 || in.tellg()>16*1024*1024)throw std::runtime_error("Missing saurian cache.");
            std::vector<uint8_t> buffer(size_t(in.tellg()));
            if(!in.seekg(0).read(reinterpret_cast<char*>(buffer.data()),buffer.size())||
               !skin.load(buffer.data(),buffer.size()))throw std::runtime_error("Invalid AFS1 skin.");
            role=11;scale=skin.height;
            return;
        }
        if(code=="G01"||code=="G02"){
            role=code=="G01"?8:9;
            std::ifstream in(data+(role==8?"/Tide/A.mesh":"/Tide/B.mesh"),std::ios::binary);
            std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(in),{});
            if(!giant.load(bytes.data(),bytes.size()))throw std::runtime_error("Run the AF giant cache first.");
            sequence.bind(giant);trim.bind(giant);
            encounter=std::make_unique<tide::Encounter>();encounter->recordHistory=false;
            return;
        }
        room=std::make_unique<Portrait>(data+"/People");
        for(int i=0;i<8;i++)if(code==afedit::residents[i].id)role=i;
        if(role<0)throw std::runtime_error("Unsupported AF subject "+code);
        if(!room->read("ResidentHeads",heads)||!room->read("ResidentForms",forms))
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
    void bristleback(Geometry& geo,Camera& c,double time,const birth::Frame& f,double duration,double yaw,bool moving){
        const double travel=moving?std::max(0.,time-duration*.76):0.;
        const double distance=travel>0.?3.48*(travel-.17*(1.-std::exp(-travel/.17))):0.;
        const double now=3.+time;
        pig.p=Y*distance;pig.facing=Y;pig.stride=distance;
        pig.assembledAt=now-f.t*boarReturn::cut.duration;
        pig.fur.advance(Y*(distance-lastFoot),0.,{},0.,time-last);
        last=time;lastFoot=distance;
        c.base=pig.p;c.center=pig.p+Y*.077+Z*.534;c.span=1.45;
        c.eye=c.center+(heading(yaw+.24)+Z*.133)*3.16;
        c.radius=.071;c.stageSize=1.27;c.shadowSpan=1.65;
        Model model;
        boarPose(model,pig,now,c.eye,travel>.015?int(Pace::Trot):0);
        for(const auto& group:model.w.parts)for(const auto& face:group.tris){
            const auto rgb=pigment(int(face.tone));
            const bool spark=int(face.tone)==dye::Flare;
            const auto level=std::clamp((face.tone-int(face.tone))*1.455,.142,1.25);
            auto byte=[&](double linear){return unsigned(255.*std::pow(sat(linear*level),.455));};
            const auto color=(byte(rgb.r)<<16)|(byte(rgb.g)<<8)|byte(rgb.b);
            const auto n=unit(cross(face.b-face.a,face.c-face.a));
            for(auto pt:{face.a,face.b,face.c}){
                geo.indices.push_back(uint32_t(geo.points.size()));
                Portrait::add(geo,pt,n,color,spark?-.5f:.72f);
                if(spark)geo.points.back().tone=2.f;
            }
        }
    }
    void lizard(Geometry& geo,Camera& camera,double time,const birth::Frame& cue,
                double duration,double yaw,bool run,double aspect){
        const auto pose=biped::MotionSample::enter(skin,{},time,duration,run?1.e6:scale);
        const auto foot=pose.base.p;
        gait.sample(skin,pose,time,{.72,-.41,.03});
        camera.center=foot+Z*(scale*.51)-Y*(scale*.132);
        camera.eye=camera.center+(heading(yaw)+Z*.116)*(scale*2.86);
        camera.base=foot;camera.span=scale*std::max(1.35,1.55/aspect);camera.radius=.11*scale;
        camera.shadowSpan=scale*1.74;camera.stageSize=scale*1.08;camera.light=-.46;
        if(cue.form>0.){
            gait.surface(skin,camera.eye,cue,rawSkin,formed);
            append(formed,geo);
        }
        if(cue.code>0.){
            gait.letters(skin,camera.eye,cue,script);
            append(script,geo);
        }
    }
    void colossus(Geometry& geo,Camera& c,double time,const birth::Frame& cue,double yaw,double aspect){
        // Advance the actual creek encounter at its fixed step. No growth,
        // pose or foot position is inferred from the target frame rate.
        while(encounter->s.time()+.5*tide::dt<time)encounter->advance({});
        const auto& b=encounter->s.beasts[role-8];
        const double now=encounter->s.time();
        const tide::rig::Pose rig(b,now);
        trim.advance(rig,now,{},0.);
        const double factor=1.9/(sequence.top-sequence.low);
        auto direction=[&](V p){return V{-dot(p,b.side()),dot(p,b.axis),p.z};};
        auto local=[&](V p){return direction(p-b.p)*factor;};
        auto world=[&](V p){return b.p+(-b.side()*p.x+b.axis*p.y+Z*p.z)/factor;};
        c.base={};
        c.center=Y*((sequence.front+sequence.back)*.49*factor)+Z*.97;
        c.span=std::max(2.74,(sequence.front-sequence.back)*factor*1.19/aspect);
        c.eye=c.center+(heading(yaw+.42)+Z*.32)*5.9;
        c.radius=.094;c.shadowSpan=4.21;c.stageSize=2.9;
        Mesh raw;
        raw.vertices.reserve(giant.v.size());
        for(const auto& point:giant.v){
            V p,n;point.evaluate(rig,p,n);
            raw.add({local(p),direction(n),0.,0.,point.ink&0xffffffu,.75f});
        }
        raw.indices=giant.indices;
        for(const auto& sheet:trim.cloth)sheet.transfer([&](unsigned i,const tide::rig::Trim::Output& delta){
            auto& vertex=raw.vertices[i];
            vertex.position=vertex.position+direction(delta.offset)*factor;
            vertex.normal=unit(vertex.normal+cross(direction(delta.spin),vertex.normal));
        });
        if(cue.light>=1.){append(raw,geo);return;}
        const birth::Subject anchor{{},c.eye,1.9,0,""};
        Mesh posed;
        birth::Pattern cut(anchor,cue,posed);
        cut.draw(raw,[&](size_t i){
            auto mark=sequence.mark(giant.v[i]);
            return birth::Surface{mark.layer,false,cue.front(mark.layer)-mark.order};
        });
        append(posed,geo);
        Mesh code;sequence.glyphs(code,b,rig,cue,world(c.eye));
        for(auto& v:code.vertices){v.position=local(v.position);v.normal=direction(v.normal);}
        append(code,geo);
    }
    void sample(Geometry& geo,Camera& c,double seconds,double duration,bool run,double angle,bool orbit,double aspect){
        const birth::Timeline tape{duration};
        const auto frame0=birth::Frame::sample(seconds,tape);
        const double extra=std::max(0.,seconds-duration);
        const double now=seconds+3.;
        const birth::Route path{{},Y*(scale*1.54)};
        const auto at=run?path.through(frame0,extra,duration):path.position(frame0);
        const double yaw=angle+(orbit?(-.57+1.10*smooth(frame0.t/.68)+.71*smooth((frame0.t-.68)/.25)):0.);
        if(role==11){lizard(geo,c,seconds,frame0,duration,yaw,run,aspect);return;}
        if(role==10){bristleback(geo,c,seconds,frame0,duration,yaw,run);return;}
        if(role>=8){colossus(geo,c,seconds,frame0,yaw,aspect);return;}
        c.center=at+Z*(scale*.536);
        c.eye=c.center+(heading(yaw)+Z*.068)*(scale*2.61);
        c.base=at;c.span=scale*1.306;c.radius=.098*scale;
        c.shadowSpan=scale*1.41;c.stageSize=scale*.94;c.light=-.724;
        const auto id=town::Local(role);
        birth::Performance shot{room->cast,actor,heads.models[role],id,0.,now*.87,now,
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
            scene.clear();stage->sample(scene,camera,t,duration,through,angle,orbit,double(w)/h);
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
