#include "People/TownLife.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <string>
// Real-time scheduling, motion discontinuities and reaction to work from outside.
using namespace ain;
using namespace ain::people;
using namespace ain::wear;
namespace {
template<class T> bool load(const char* name,T& model){
    std::ifstream f(std::string("Art/People/")+name+".bin",std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(f)),{});
    return f && model.load(bytes.data(),bytes.size());
}
void direction(){
    nedo::History<V> h{{.001,-.0012,.0008},{-.44,.27,.96}};
    V g{-.001,.00016,.0013},near{.00193,-.00056,.00019};
    auto response=h.propose(g,near,.00087,.0026);
    assert(length(response)>1.e-5 && dot(response,g)<0.);
    for(double scale:{.001,1.,1000.}){
        auto r=axes(1.98,-.67,.316);
        auto move=[&](V q){return r.world(q)*scale;};
        nedo::History<V> other{move(h.last),r.world(h.applied)};
        auto x=other.propose(move(g),move(near),.00087*scale,.0026*scale);
        assert(length(x-move(response))<1.e-11*scale);
    }
}
void clothClock(const Traveler& actor){
    const bool lady=actor.info.role;
    std::vector<V> expected;
    for(int hz:{60,30,90,120}){
        Cloth c;assert(c.cut(Tailoring::fitted(lady)));
        Mesh m;double worst=0.;
        for(int i=0;i<=hz;++i){
            Traveler::SkinFrame frame;
            assert(actor.sample(1,0.,X*(i*1.5/hz),.3,frame));
            const auto& b=frame.pose;
            auto support=Support::forPose(b,lady,{});
            c.advance(support,i?1./hz:Cloth::dt);
            Tailor view(m,b,c,{},true);
            for(int panel=0;panel<4;panel++)for(int j=0;j<c.pattern.cut.guides;j++){
                auto k=c.pattern.at(panel,j,0);
                auto rest=c.pattern.vertices[k].initial;
                auto visual=view.hemSample(panel,j/double(c.pattern.cut.guides-1),0);
                worst=std::max(worst,length(support.world(rest+c.belt.offset(rest))-visual));
            }
            unsigned steps=c.steps;
            c.advance(support,0.);assert(c.steps==steps);
        }
        assert(c.steps==61 && worst<1.e-8);
        double delta=0.;
        if(expected.empty())expected=c.x;
        for(unsigned i=0;i<expected.size();i++)delta=std::max(delta,length(expected[i]-c.x[i]));
        std::cout<<"cloth "<<lady<<" "<<hz<<" Hz attachment mm "<<worst*1000<<" endpoint mm "<<delta*1000<<std::endl;
        assert(delta<.003);
        auto warp=c.input;warp.hip.x+=3.;
        for(auto& link:warp.links){link.a.x+=3.;link.b.x+=3.;}
        c.advance(warp,1./hz);assert(c.steps==1 && c.resets==1 && !c.clock);
    }
}
void wake(const Traveler& actor){
    Traveler::SkinFrame frame;assert(actor.sample(1,0.,{},0.,frame));
    for(auto layer:{Layer::Cloth,Layer::Plate}){
        Cloth c;assert(c.cut(Tailoring::fitted(actor.info.role)));
        auto pose=Support::forPose(frame.pose,actor.info.role,Harness{layer});
        for(int i=0;i<160;i++)c.step(pose);
        double last=0.;
        for(double wind:{.15,.5,1.5,4.}){
            auto right=c,left=c;
            for(int i=0;i<60;i++){right.step(pose,X*wind);left.step(pose,-X*wind);}
            double shift=0.;int hem=0;
            for(unsigned i=0;i<c.x.size();i++)if(c.pattern.vertices[i].v>.99){
                shift+=500.*(right.x[i].x-left.x[i].x);++hem;
            }
            shift/=hem;
            std::cout<<"wake "<<actor.info.role<<" "<<int(layer)<<" wind "<<wind<<" m/s signed mm "<<shift<<std::endl;
            assert(shift>last && shift>.05);
            last=shift;
        }
    }
}
void hairClock(const town::FaceBase& face,BodyPose p){
    using namespace portrait;
    State s;s.hairstyle(Soft);s.set(Wind,0);
    std::vector<Guide> reference;
    for(int hz:{60,24,30,90,120}){
        Mesh m;HairFrame h;
        auto sample=[&](double time,bool fine){
            double u=std::min(1.,time*2.);
            auto b=p;b.skull=axes(.91*u);
            b.eyes.x+=.26*u;b.neck.x+=.26*u;
            b.neck.z+=.032*u;
            m.clear();town::coiffure(m,face,b,time,fine,&s,h);
            for(auto& v:m.vertices)assert(std::isfinite(length(v.position-b.eyes)));
        };
        for(int i=0;i<=hz/2;i++)sample(double(i)/hz,(i%3)==0);
        if(reference.empty())reference=h.curves;
        double error=0;
        for(size_t i=0;i<reference.size();i++)
            error=std::max(error,mag(h.curves[i].q[8]-reference[i].q[8]));
        std::cout<<"hair "<<hz<<" Hz peak tip delta "<<error<<" mm"<<std::endl;
        assert(error<2.);
        auto before=h.curves;
        s.pose(Neutral);
        sample(.5,true);sample(.5,false);
        for(size_t j=0;j<h.curves.size();++j)for(int k=0;k<knots;k++)
            assert(mag(h.curves[j].q[k]-before[j].q[k])==0.);
        sample(.1,true);
        for(auto& g:h.curves)for(auto& v:g.vel)assert(mag(v)==0.);
        sample(.8,true);
        for(auto& g:h.curves)for(auto& v:g.vel)assert(mag(v)==0.);
    }
    State live=Controls::field().actors[1];
    HairFrame fresh,wet;
    Mesh m;
    wet.wind=X*4.1;wet.rain=1.;
    double delta=0.;
    for(auto* cache:{&fresh,&wet}){
        m.clear();town::coiffure(m,face,p,0.,true,&live,*cache);
    }
    assert(!fresh.curves.empty() && fresh.curves.size()==wet.curves.size());
    for(size_t j=0;j<fresh.curves.size();++j){
        auto& g=wet.curves[j];
        delta=std::max(delta,mag(g.q[8]-fresh.curves[j].q[8]));
        const auto anchor=g.parent<0?g.rest[0]:onGuide(wet.curves.at(g.parent),g.attach,g.rest[0]);
        assert(mag(g.q[0]-anchor)<1.e-9);
    }
    std::cout<<"rain and wind peak tip response "<<delta<<" mm"<<std::endl;
    assert(delta>2. && delta<180.);
    live.set(Dynamics,0);
    m.clear();town::coiffure(m,face,p,.016,true,&live,wet);
    assert(wet.curves.empty()&&!m.vertices.empty());
}
}
int main(){
    direction();
    for(int id:{0,1}){
        Traveler actor;assert(load(id?"Traveler1":"Traveler0",actor));
        clothClock(actor);wake(actor);
    }
    town::ResidentHeads heads;MotionLibrary clips;
    assert(load("Motion",clips)&&load("ResidentHeads",heads));
    auto id=town::Local::Courier;
    auto p=clips.sample(Motion::Idle,0.,{},0.,town::height(id),false);
    town::stature(p,id,0.,0.);
    hairClock(heads.models[int(id)],p);
    std::cout<<"PASS motion clocks, repeated eyes, rollback, wake and equivariance\n";
}
