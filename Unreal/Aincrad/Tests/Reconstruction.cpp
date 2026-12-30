#include "People/ResidentReturn.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace ain;
using namespace ain::people;
namespace birth=ain::people::rebuild;
namespace {
std::vector<char> read(const char* name){
    std::ifstream in(std::string("Art/People/")+name+".bin",std::ios::binary);
    assert(in);return std::vector<char>(std::istreambuf_iterator<char>(in),{});
}
void timeline(){
    using birth::Frame;using birth::Stage;
    birth::Timeline cut;
    assert(cut.valid()&&Frame::sample(-.1).stage==Stage::Waiting);
    assert(Frame::sample(0.).stage==Stage::Code);
    assert(Frame::sample(cut.duration).stage==Stage::Live);
    Frame before{};
    for(int i=0;i<=1000;i++){
        const auto f=Frame::sample(i*.001*cut.duration);
        assert(f.t>=before.t&&f.form>=before.form&&f.feature>=before.feature);
        assert(f.garment>=before.garment&&f.dye>=before.dye&&f.light>=before.light);
        assert(f.enter>=before.enter);
        assert(f.form>=f.feature&&f.feature>=f.garment&&f.garment>=f.dye&&f.dye>=f.light);
        if(f.enter>0.)assert(f.light==1.);
        before=f;
    }
    auto slow=cut;slow.duration*=4.;
    for(int i=0;i<=97;++i)assert(Frame::sample(i*.04,cut).t==Frame::sample(i*.16,slow).t);
    slow.form=slow.dye;
    assert(!slow.valid()&&Frame::sample(1.,slow).stage==Stage::Waiting);
}
struct Sample {
    size_t trace=0,hair=0,textile=0,clay=0;
    V min{1.e6,1.e6,1.e6},max{-1.e6,-1.e6,-1.e6};
    explicit Sample(const Mesh& m){
        assert(m.indices.size()%3==0);
        for(auto k:m.indices){
            assert(k<m.vertices.size());
            const auto& v=m.vertices[k];
            auto q=v.position;
            assert(std::isfinite(length(q)+length(v.normal)+v.u+v.v+v.metal+v.rough));
            assert(length(q)<1.e5);
            if(v.surface==SurfaceGroup::Trace){++trace;continue;}
            if(v.surface==SurfaceGroup::Hair)++hair;
            if(v.finish!=ClothFinish::None)++textile;
            if(v.color==birth::porcelain)++clay;
            min={std::min(min.x,q.x),std::min(min.y,q.y),std::min(min.z,q.z)};
            max={std::max(max.x,q.x),std::max(max.y,q.y),std::max(max.z,q.z)};
        }
    }
};
void movement(const MotionLibrary& clips){
    int count=0;
    for(const auto clip:{Motion::Walk,Motion::Carry,Motion::Jog,Motion::Run}){
        const auto& keys=clips.tracks[size_t(clip)].keys;
        for(size_t k=0;k<keys.size();++k){
            const auto sample=clips.sample(clip,double(k)/(keys.size()-1),{},0.,1.,false);
            for(int j:{0,1}){
                const auto at=[&](int i){return keys[k].joint[7+j*12+i].value();};
                assert(length(sample.thigh[j]-at(0))<1.e-6&&length(sample.ankle[j]-at(2))<1.e-6);
                assert(length(sample.wrist[j]-at(7))<1.e-6&&length(sample.elbow[j]-at(6))<1.e-6);
                if(k+1==keys.size())continue;
                const auto midpoint=clips.sample(clip,(k+.5)/(keys.size()-1),{},0.,1.,false);
                assert(std::abs(length(midpoint.knee[j]-midpoint.thigh[j])-length(at(1)-at(0)))<.000005);
                assert(std::abs(length(midpoint.ankle[j]-midpoint.knee[j])-length(at(2)-at(1)))<.000005);
                assert(std::abs(length(midpoint.wrist[j]-midpoint.elbow[j])-length(at(7)-at(6)))<.000005);
                ++count;
            }
        }
    }
    std::cout<<"PASS "<<count<<" moving key intervals and their source endpoints"<<std::endl;
}
void stride(const Cast& cast,const town::ResidentHeads& heads,const birth::FormLibrary& forms){
    auto gm=portrait::Controls::field();
    int total=0;
    for(int id=0;id<8;id++){
        const auto role=town::Local(id);
        const double extent=afedit::residents[id].fit.height*.001;
        const birth::Route path{{},Y*(extent*1.54)};
        const auto neutral=cast.clips.sample(Motion::Idle,0.,{},0.,town::height(role),false);
        const double duration=4.16;
        double maxHeight=0.,minHeight=1.;
        for(int hz:{30,60}){
            Person actor;
            V prior[2]{};bool planted[2]{};
            int checks=0;
            for(int n=int(.74*duration*hz);n<=(duration+.81)*hz;n++){
                const double t=(n+.5)/hz;
                const auto frame0=birth::Frame::sample(t);
                const auto extra=std::max(0.,t-duration);
                const auto at=path.through(frame0,extra,duration),eye=at+Y*3.+Z*1.44;
                const birth::Performance run{cast,actor,heads.models[id],role,0.,t*.87,t,Motion::Idle,eye,
                                             hz==30,&gm.actors[id],nullptr,forms.forms[id]};
                run.show(frame0,path,eye,true,extra,duration);
                const auto& pose=actor.pose;
                double floor=1.;
                for(const auto& v:actor.parts[Fabric].vertices)if(v.surface!=SurfaceGroup::Trace)
                    floor=std::min(floor,v.position.z);
                if(frame0.light>=1.){
                    minHeight=std::min(minHeight,floor);
                    maxHeight=std::max(maxHeight,floor);
                }
                for(int j:{0,1}){
                    const V ankle=pose.ankle[j];
                    const double thigh=length(pose.thigh[j]-pose.knee[j]);
                    const double shin=length(ankle-pose.knee[j]);
                    assert(std::abs(thigh-length(neutral.thigh[j]-neutral.knee[j]))<.000005);
                    assert(std::abs(shin-length(neutral.ankle[j]-neutral.knee[j]))<.000005);
                    // Both heel strike and toe-off are fixed supports.
                    // Undo the in-plane shift to compare the ground station
                    // across the change of contact during a single stance.
                    const V toe=unit(pose.toe[j]-ankle);
                    const double sinPitch=toe.z,cosPitch=length(flat(toe));
                    const double edge=sinPitch<0.?.189:-.079;
                    const double height=(.087*cosPitch-edge*sinPitch)*pose.scale+.00045;
                    const bool on=frame0.t>.82&&std::abs(ankle.z-height)<1.e-8;
                    const V contact=flat(ankle)-unit(flat(toe))*(((1.-cosPitch)*edge-.087*sinPitch)*pose.scale);
                    if(on&&planted[j]){
                        assert(length(contact-prior[j])<.00001);++checks;
                    }
                    planted[j]=on;prior[j]=contact;
                }
            }
            assert(checks>10);total+=checks;
        }
        std::cout<<afedit::residents[id].id<<" foot range mm "<<minHeight*1000.<<".."<<maxHeight*1000.<<std::endl;
        assert(minHeight>=-.0001&&maxHeight<.04);
    }
    std::cout<<"PASS "<<total<<" consecutive stance samples without support drift"<<std::endl;
}
// Stream only the posed game surfaces selected by the cutting table.
// The caller keeps NeDO history through the entire gait and changes LOD
// only between takes. No re-meshing, quantisation or disposable proxies.
void streamContacts(int ticks){
    if(ticks<30||ticks>1800)throw std::invalid_argument("expected 30 to 1800 frames");
    Cast library;
    assert(library.load([](const char* name,auto& obj){auto bytes=read(name);return obj.load(bytes.data(),bytes.size());}));
    town::ResidentHeads heads;
    auto data=read("ResidentHeads");assert(heads.load(data.data(),data.size()));
    birth::FormLibrary forms;
    auto bind=read("ResidentForms");assert(forms.load(bind.data(),bind.size()));
    auto gm=portrait::Controls::field();
    constexpr double duration=8.;
    constexpr int first=360;
    for(int id=0;id<8;id++)for(bool fine:{true,false}){
        Person actor;
        const auto role=town::Local(id);
        const birth::Route route{{},Y*(afedit::residents[id].fit.height*.00154)};
        tailoring::CutList cuts;
        std::array<std::vector<float>,int(tailoring::Cut::Count)> triangles;
        for(int index=first-16;index<first+ticks;index++){
            const double t=(index+.5)/60.;
            const auto cue=birth::Frame::sample(t,{duration});
            const double extra=std::max(0.,t-duration);
            const V eye=route.through(cue,extra,duration)+Y*3.4+Z*1.43;
            const birth::Performance shot{library,actor,heads.models[id],role,0.,(t+3.)*.87,t+3.,
                                           Motion::Idle,eye,fine,&gm.actors[id],nullptr,forms.forms[id],&cuts};
            cuts.clear();
            shot.show(cue,route,eye,true,extra,duration);
            if(index<first)continue;
            assert(cue.light==1.);
            const auto& m=actor.parts[Fabric];
            for(auto& list:triangles)list.clear();
            for(const auto& part:cuts){
                assert(part.first<=part.end&&part.end<=m.indices.size()&&part.first%3==0&&part.end%3==0);
                auto& out=triangles[size_t(part.cut)];
                for(size_t j=part.first;j<part.end;j++){
                    const auto p=m.vertices[m.indices[j]].position;
                    out.insert(out.end(),{float(p.x),float(p.y),float(p.z)});
                }
            }
            const uint32_t header[]={uint32_t(id),uint32_t(fine),uint32_t(index-first)};
            std::cout.write(reinterpret_cast<const char*>(header),sizeof(header));
            for(const auto& list:triangles){
                const uint32_t count=uint32_t(list.size());
                std::cout.write(reinterpret_cast<const char*>(&count),sizeof(count));
                std::cout.write(reinterpret_cast<const char*>(list.data()),count*sizeof(float));
            }
            assert(std::cout.good());
        }
    }
}
void assembly(){
    Cast library;
    assert(library.load([](const char* name,auto& obj){auto bytes=read(name);return obj.load(bytes.data(),bytes.size());}));
    town::ResidentHeads heads;
    auto data=read("ResidentHeads");assert(heads.load(data.data(),data.size()));
    birth::FormLibrary templates;
    auto bind=read("ResidentForms");
    assert(templates.load(bind.data(),bind.size()));
    assert(!templates.load(bind.data(),bind.size()-1)&&templates.forms[0].ready());
    movement(library.clips);stride(library,heads,templates);
    bind[0]=0;assert(!templates.load(bind.data(),bind.size()));
    auto gm=portrait::Controls::field();
    for(int slot=0;slot<8;slot++){
        Session s;s.mode=Entry::Field;
        const auto route=birth::Return::route(s,slot);
        const auto home=town::home(s,slot);
        assert(length(route.to-home)<1.e-8);
        const auto id=town::castOrder[slot];
        const auto role=int(id);
        const auto& form=templates.forms[role];
        const double yaw=std::atan2(route.direction().x,route.direction().y);
        auto& body=s.sim.residents[slot];
        s.hurtResident(slot,101.,home+Y,{},Element::Cleave);
        const auto when=body.lastHit;
        assert(body.dead()&&birth::Return::sample(s,slot).stage==birth::Stage::Waiting);
        for(bool fine:{false,true}){
            Person actor;
            for(double t:{.092,.21,.302,.442,.548,.611,.66,.708,.76,.832,.921,.980,1.}){
                s.sim.now=when+birth::Return::start+t*birth::Return::clock.duration;
                const auto f=birth::Return::sample(s,slot);
                const auto at=route.position(f),eye=at+Y*2.8+Z*1.6;
                const auto& head=heads.models[role];
                birth::Performance take{library,actor,head,id,yaw,s.sim.now*.87,s.sim.now,Motion::Idle,eye,
                                        fine,&gm.actors[role],&body.wind,form};
                take.show(f,route,eye);
                const Mesh& m=actor.parts[Fabric];
                assert(!m.indices.empty());
                const Sample seen(m);
                assert(valid(actor.pose.chest)&&valid(actor.pose.skull));
                assert(length(actor.pose.hip-at)<1.25);
                if(t<.12)assert(seen.trace==m.indices.size());
                if(t==.21)assert(seen.trace&&seen.clay&&seen.max.z-at.z<1.56);
                if(t==.302||t==.442){
                    const auto& pose=actor.pose;
                    for(int j:{0,1})assert(pose.wrist[j].z<pose.shoulder[j].z-.14);
                    assert(seen.clay>9000&&seen.textile==0&&seen.max.z-at.z>1.38);
                }
                if(t==.611)assert(seen.clay&&seen.textile==0);
                if(t==.66)assert(seen.clay>50);
                if(t>=.832){
                    assert(seen.textile&&seen.hair);
                    if(t<.94||t>=1.)assert(!seen.trace);
                    if(t==.980)assert(seen.trace);
                }
                if(t==.548){
                    auto saved=m;
                    take.show(f,route,eye);
                    assert(saved.indices==m.indices&&saved.vertices.size()==m.vertices.size());
                    for(auto k:m.indices)assert(length(saved.vertices[k].position-m.vertices[k].position)<1.e-8);
                }
                if(t==1.){
                    assert(length(at-home)<1.e-8);
                    assert(body.dead()&&body.lastHit==when);
                }
            }
        }
        std::cout<<"PASS "<<afedit::residents[role].id<<" bind "<<form.skin.size()
                 <<" route "<<route.distance()<<" m, both levels and repeated views"<<std::endl;
    }
}
}
int main(int argc,char** argv){
    if(argc==3&&std::string(argv[1])=="--run-contacts"){
        streamContacts(std::stoi(argv[2]));return 0;
    }
    timeline();assembly();
}
