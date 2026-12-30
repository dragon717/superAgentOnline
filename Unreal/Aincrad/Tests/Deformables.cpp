// Replay production meshes and motion at their authored rate. No display / UE required.
// Cloth depth uses a separate capsule probe. Hair clearance is the residual of its contact projection.
#include "People/TownLife.h"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <numeric>
using namespace ain;
using namespace ain::people;
namespace {
using Clock=std::chrono::steady_clock;
constexpr double tick=1./60.;
bool verify=true;
template<class T> void load(const char* name,T& value){
    std::ifstream f(std::string("Art/People/")+name+".bin",std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),{});
    assert(f && value.load(data.data(),data.size()));
}
struct Samples{
    double peak=0,sum=0,sq=0;
    size_t n=0,hits=0;
    void put(double v){
        assert(std::isfinite(v));
        peak=std::max(peak,v);sum+=v;sq+=v*v;++n;
        if(v>1.e-5)++hits;
    }
    double rms()const{return std::sqrt(sq/std::max(size_t(1),n));}
    double mean()const{return sum/std::max(size_t(1),n);}
};
double depth(V x,const wear::Support& frame,double scale){
    double result=std::max(0.,frame.floorZ-x.z);
    // Legs, feet, seat and torso. Forearms are intentional soft pushers.
    for(unsigned i=0;i<std::min(frame.n,8u);i++){
        const auto& c=frame.links[i];
        V ray=c.b-c.a;
        double t=std::clamp(dot(x-c.a,ray)/std::max(1.e-12,dot(ray,ray)),0.,1.);
        double radius=c.base+(c.end-c.base)*t;
        if(i==1 || i==4){
            // Independent upper envelope from Tailor::boots, measured from
            // the ankle. Include the same leather allowance in the old run.
            double v=1.-t;
            radius=std::max(radius,scale*(.051+.021*std::exp(-16.*(v-.617)*(v-.617))+.008*smooth(v/.29)));
        }
        result=std::max(result,radius-length(x-c.a-ray*t));
    }
    return result*1000;
}
void cloth(const Traveler& model,int id,int layer,bool learned,V wind={3.4,-.8,0},double rain=0.){
    using namespace ain::wear;
    const bool lady=model.info.role;
    Cloth c;assert(c.cut(Tailoring::fitted(lady)));c.trained=learned;
    Harness kit{Layer(layer)};
    Samples node,inside,warp,weft,sleeve,step,pin,seam,travel,late,belt;
    std::vector<V> prev;
    const auto& p=c.pattern;
    const int take=id?id:1;
    int duration=id?int(std::ceil(model.bank.find(take).duration()*60)):90;
    // Static -> coast -> brake -> hold. Same mesh, drag, rain and timestamps in A/B.
    for(int i=-12;i<=duration+(id?0:120);++i){
        Traveler::SkinFrame frame;
        double t=std::clamp(i/double(duration),0.,1.);
        V foot=id?V{}:V{1.12*t,1.8*t,0};
        assert(model.sample(take,id?t:0.,foot,id?.23:1.15*t,frame));
        auto b=frame.pose;articulate(b,kit);
        auto cage=Support::forPose(b,lady,kit);
        auto start=Clock::now();
        c.step(cage,i<duration&&i>=0?wind:V{},id==34?.86:rain);
        step.put(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
        if(i<0)continue;
        c.measure(cage);pin.put(c.anchorError*1000.);seam.put(c.seamGap*1000.);
        for(unsigned k=0;k<c.x.size();++k){
            const auto& v=p.vertices[k];
            assert(std::isfinite(length(c.x[k]-b.hip))&&length(c.x[k]-b.hip)<2.);
            node.put(depth(c.x[k],cage,b.scale));
            if(!v.mobile){belt.put(1000.*length(c.x[k]-cage.world(v.initial)));continue;}
            if(v.u>0.){
                auto w=p.cut.guides;
                auto a=c.x[k],u=c.x[k-1],h=c.x[k-w],d=c.x[k-w-1];
                inside.put(depth((a+u+h+d)*.25,cage,b.scale));
                inside.put(depth((a+h+u)/3.,cage,b.scale));
                inside.put(depth((d+h+u)/3.,cage,b.scale));
            }
            if(i>duration && v.v>.98){
                double speed=length(c.x[k]-prev[k])*1000.;
                (i>duration+90?late:travel).put(speed);
            }
        }
        prev=c.x;
        for(const auto& e:p.links){
            if(e.type!=EdgeKind::Warp&&e.type!=EdgeKind::Weft)continue;
            if(!p.vertices[e.a].mobile&&!p.vertices[e.b].mobile)continue;
            (e.type==EdgeKind::Warp?warp:weft).put(100.*std::max(0.,length(c.x[e.a]-c.x[e.b])/e.natural-1.));
        }
        for(auto& arm:c.sleeves)for(auto& panel:arm)for(auto& e:panel.paper.links){
            if(e.type!=EdgeKind::Warp&&e.type!=EdgeKind::Weft)continue;
            if(!panel.paper.vertices[e.a].mobile&&!panel.paper.vertices[e.b].mobile)continue;
            sleeve.put(100.*std::max(0.,length(panel.xyz[e.a]-panel.xyz[e.b])/e.natural-1.));
        }
    }
    assert(pin.peak<1.e-6 && seam.peak<1.e-6 && (learned?c.optimizer.accepted>0:!c.optimizer.trials));
    std::cout<<"cloth "<<lady<<" "<<id<<" "<<layer<<" "<<learned
        <<" stepMs="<<step.mean()<<" nodeMm="<<node.peak<<" interiorMm="<<inside.peak
        <<" hits="<<inside.hits<<" n="<<inside.n<<" weftPct="<<weft.peak<<" warpPct="<<warp.peak
        <<" weftRms="<<weft.rms()<<" warpRms="<<warp.rms()<<" sleevePct="<<sleeve.peak
        <<" sleeveRms="<<sleeve.rms()<<" moveMm="<<travel.peak<<" lateRms="<<late.rms()
        <<" saved="<<c.optimizer.energySaved<<" accepted="<<c.optimizer.accepted
        <<" nodeHits="<<node.hits<<" nodes="<<node.n<<" steps="<<step.n<<" beltMm="<<belt.peak<<" wind="<<wind.x<<","<<wind.y<<" wet="<<(id==34?.86:rain)<<'\n';
    if(verify && learned){
        assert(node.peak<.05 && inside.peak<.1);
        assert(warp.peak<26. && weft.peak<25. && sleeve.peak<12.);
        if(!id)assert(travel.peak>2. && late.rms()<.01);
    }
}
void hair(const town::FaceBase& face,const BodyPose& neutral,int id,int style,bool gust){
    using namespace portrait;
    State s;s.hairstyle(style);s.set(Wind,gust?95:0);
    auto reference=face.guides;State still=s;still.value[Wind]=still.value[Gravity]=0;
    solveGuides(reference.data(),int(reference.size()),still,0.,tick,true);
    Mesh mesh;HairFrame hair;Samples angle,span,contact,root,response,release,late,tipSpeed,ms;
    std::vector<Point> previous;
    HairFrame calm;
    for(int i=0;i<=156;i++){
        auto pose=neutral;
        // A silent, still-air, 52 degree turn and lateral step, then stop.
        double phase=std::clamp((i-12)/24.,0.,1.);
        if(!gust){
            pose.skull=axes(.91*phase);
            const V shift{.36*phase,0.,0.};
            pose.head=pose.head+shift;pose.neck=pose.neck+shift;
            for(auto& shoulder:pose.shoulder)shoulder=shoulder+shift;
            pose.eyes=pose.head+pose.skull.world(neutral.skull.local(neutral.eyes-neutral.head));
        }else if(i==36)s.value[Wind]=0;
        if(i<=36){
            State off=s;off.value[Wind]=0;
            calm.clear();mesh.clear();
            town::coiffure(mesh,face,pose,tick*i,false,&off,calm);
        }
        mesh.clear();
        auto start=Clock::now();
        town::coiffure(mesh,face,pose,tick*i,false,&s,hair);
        ms.put(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
        assert(hair.curves.size()==reference.size());
        for(size_t j=0;j<reference.size();j++){
            const auto& g=hair.curves[j];
            const auto& rest=reference[j];
            const auto anchor=g.parent<0?g.rest[0]:onGuide(hair.curves.at(g.parent),g.attach,g.rest[0]);
            root.put(mag(g.q[0]-anchor));
            if(g.zone==Tied)root.put(mag(g.q[8]-g.rest[8]));
            for(int k=1;k<knots;k++){
                const auto v=g.q[k]-g.q[k-1];
                double expected=mag(rest.q[k]-rest.q[k-1]);
                span.put(std::abs(mag(v)-expected));
                contact.put(mag(g.q[k]-g.collision(g.q[k],g.rest[k],k/8.)));
                if(k>1)angle.put(1.-dot3(axis(v),axis(g.q[k-1]-g.q[k-2])));
            }
            if(!i)previous.push_back(g.q[8]);
            double x=mag(g.q[8]-calm.curves[j].q[8]),speed=mag(g.q[8]-previous[j]);
            previous[j]=g.q[8];
            if(i<36)response.put(x);
            else if(i<66){release.put(x);tipSpeed.put(speed);}
            else if(i>=126)late.put(x);
        }
    }
    assert(root.peak<1.e-9);
    std::cout<<"hair "<<id<<" "<<style<<" "<<gust<<" ms="<<ms.mean()<<" guides="<<reference.size()
        <<" segmentMm="<<span.peak<<" segmentRms="<<span.rms()<<" scalpMm="<<contact.peak
        <<" turnMm="<<response.peak<<" releaseMm="<<release.peak<<" tipStepMm="<<tipSpeed.peak
        <<" lateMm="<<late.peak<<" lateRms="<<late.rms()<<" bend="<<angle.peak<<'\n';
    if(verify){
        assert(span.peak<.05 && contact.peak<.01 && late.peak<.05);
        assert(response.peak>1. && release.peak>1. && tipSpeed.peak<20.);
    }
}
}
int main(int argc,char** argv){
    const std::string mode=argc>1?argv[1]:"full";
    verify=argc<3 || std::string(argv[2])!="--measure-only";
    std::cout<<std::setprecision(8)<<std::unitbuf;
    if(mode!="hair")for(int who:{0,1}){
        Traveler t;load(who?"Traveler1":"Traveler0",t);
        if(mode=="stress"){
            for(int id:{51,10,55})for(int layer:{0,2})for(double rain:{0.,1.})
                for(auto wind:{V{},V{3.4,-.8,0},V{-3.4,.8,0},V{0,3.4,0},V{0,-4.,0}})
                    cloth(t,id,layer,true,wind,rain);
            continue;
        }
        std::vector<int> actions={0,7,8,10,12,34,35,51,52,53,54,55};
        if(mode=="bank"){
            actions.resize(61);
            std::iota(actions.begin(),actions.end(),1);
        }
        for(int id:actions){
            if(mode=="quick"&&id!=0&&id!=10&&id!=34&&id!=51&&id!=52)continue;
            for(int layer:{0,1,2}){
                if(layer==1 && mode!="bank")continue;
                if(mode=="quick"&&layer==2)continue;
                cloth(t,id,layer,mode!="plain");
            }
        }
    }
    if(mode!="plain"&&mode!="cloth"&&mode!="bank"&&mode!="stress"){
        town::ResidentHeads heads;MotionLibrary poses;
        load("Motion",poses);load("ResidentHeads",heads);
        for(int i=0;i<8;i++){
            auto id=town::Local(i);
            if(mode=="quick"&&id!=town::Local::Courier)continue;
            auto b=poses.sample(Motion::Idle,0.,{},0.,town::height(id),false);
            town::stature(b,id,0,0);town::orientHead(b,id,axes(0.));
            for(int style:{portrait::Airy,portrait::Soft})for(bool gust:{true,false})
                hair(heads.models[i],b,i,style,gust);
        }
    }
}
