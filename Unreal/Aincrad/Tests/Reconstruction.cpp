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
void assembly(){
    Cast library;
    assert(library.load([](const char* name,auto& obj){auto bytes=read(name);return obj.load(bytes.data(),bytes.size());}));
    town::ResidentHeads heads;
    auto data=read("ResidentHeads");assert(heads.load(data.data(),data.size()));
    birth::FormLibrary templates;
    auto bind=read("ResidentForms");
    assert(templates.load(bind.data(),bind.size()));
    assert(!templates.load(bind.data(),bind.size()-1)&&templates.forms[0].ready());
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
int main(){timeline();assembly();}
