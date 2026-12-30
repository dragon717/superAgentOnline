#include "Play/Pelt.h"
#include <cassert>
#include <cstdio>
using namespace ain;
using namespace ain::play;
namespace {
using DirectionSet=std::array<V,26>;
DirectionSet directions(){
    DirectionSet result{};
    unsigned n=0;
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++)for(int k=-1;k<=1;k++)
        if(i||j||k)result[n++]=unit(V{double(i),double(j),double(k)});
    assert(n==result.size());
    return result;
}
struct Envelope {
    std::array<double,26> support{};
    size_t count=0;
    Envelope(int gait,double t,double range,const nedo::Undercoat* coat=nullptr){
        static const auto axesToCheck=directions();
        support.fill(-100.);
        Boar a;a.p={};a.facing={0.,1.,0.};a.stride=gait?1.61*t:0.;
        if(coat)a.fur=*coat;
        Model g;
        boarPose(g,a,t,{0.,range,1.1},gait);
        for(const auto& part:g.w.parts)for(const auto& face:part.tris){
            for(V p:{face.a,face.b,face.c}){
                assert(std::isfinite(p.x+p.y+p.z));
                for(size_t i=0;i<support.size();i++)
                    support[i]=std::max(support[i],dot(p,axesToCheck[i]));
            }
            ++count;
        }
        assert(count>0);
    }
};
void visibleBody(){
    const auto& head=afedit::boarFace;
    auto rib=profile(head.eyeY);
    assert(head.valid() && head.eyeX(rib)<rib.width && head.eyeZ(rib)<rib.top);
    double worst=0.;
    for(int gait=0;gait<4;++gait)for(int k=0;k<31;k++){
        const double stamp=k*.136;
        const Envelope close(gait,stamp,.8),distant(gait,stamp,9.);
#if AINCRAD_VISIONOS
        assert(distant.count<close.count);
#endif
        for(size_t dir=0;dir<close.support.size();dir++)
            worst=std::max(worst,std::abs(close.support[dir]-distant.support[dir]));
    }
    assert(worst<=.005);
    std::printf("PASS boar envelope at 26 directions, 124 paired poses, worst %.4f mm\n",1000*worst);
}
}
static void peltMotion(){
    using Hair=nedo::Undercoat;
    const V wind{3.4,-1.12,.21};
    auto run=[&](int hz,double wet){
        Hair fibre;
        for(int k=0;k<hz;k++)fibre.advance({},0.,wind,wet,1./hz);
        assert(fibre.steps==60);
        return fibre;
    };
    const auto strong=run(60,0.),rain=run(60,1.);
    auto settled=strong;
    for(int k=0;k<120;k++)settled.advance({},0.,{},0.,1./60.);
    for(int j=0;j<Hair::Count;j++){
        double accepted=0.;
        for(const auto& sample:strong.guides[j].history)accepted+=length(sample.applied);
        assert(accepted>1.e-8);
        const V a=strong.guides[j].bend(),b=settled.guides[j].bend();
        std::printf("fur %d displacement %.3f mm, rest %.3f mm\n",j,length(a),length(b));
        assert(length(a)>.5&&length(a)<22.&&length(b)<length(a)*.5);
        assert(length(rain.guides[j].bend()-a)>.05);
        const double span=length(Hair::lay[j])/(Hair::nodes-1);
        V last{};
        for(int k=1;k<Hair::nodes;k++){
            V q=strong.guides[j].offset[k-1]+Hair::lay[j]*(k/double(Hair::nodes-1));
            assert(std::abs(length(q-last)-span)<1.e-7);last=q;
        }
    }
    for(int rate:{30,90,120}){
        const auto same=run(rate,0.);
        for(int j=0;j<Hair::Count;j++)assert(length(same.swing(j)-strong.swing(j))<1.e-9);
    }
    // Keep the posed hide and eye fixed. Every region has to reach actual
    // triangles. Omit one rod per copy and count changed rendered vertices.
    auto shape=[](Hair coat,double distance){
        Boar animal;animal.fur=coat;animal.p={};animal.facing=Y;
        Model model;boarPose(model,animal,.362,{0.,distance,1.});
        std::vector<V> points;
        for(auto& part:model.w.parts)for(auto& tri:part.tris)
            for(V point:{tri.a,tri.b,tri.c})points.push_back(point);
        return points;
    };
    for(double distance:{1.,9.}){
        const auto base=shape(strong,distance);
        for(int j=0;j<Hair::Count;j++){
            auto copy=strong;copy.guides[j]={};
            const auto changed=shape(copy,distance);
            assert(changed.size()==base.size());
            unsigned moved=0;
            for(size_t i=0;i<base.size();i++)if(length(changed[i]-base[i])>.00001)++moved;
            assert(moved>100);
        }
    }
    double worst=0.;
    for(int j=0;j<12;++j){
        Envelope near(j%4,j*.168,.6,&strong),far(j%4,j*.168,9.,&strong);
        for(size_t i=0;i<near.support.size();++i)worst=std::max(worst,std::abs(near.support[i]-far.support[i]));
    }
    assert(worst<=.005);
    std::printf("PASS eight NeDO fur regions on both levels, worst %.4f mm\n",1000*worst);
}

int main(){
    visibleBody();peltMotion();
    assert(afedit::boarBack.valid() && afedit::boarLegs.valid());
    // A second, tall, narrower profile is independent of the authored boar.
    constexpr af::animal::Profile<5> ungulate{{{
        {-1.01,.033,1.02,.93},{-.60,.261,1.27,.68},{-.012,.25,1.29,.65},
        {.51,.23,1.34,.82},{.96,.092,1.51,1.27}
    }}};
    auto probe=afedit::boarLegs;
    probe.fore={.137,.48,1.08,.147,.52,.41,.38,.20,.155};
    probe.hind={.134,-.55,1.12,.15,-.57,.47,.38,.19,.148};
    probe.gait[0].span=1.26;
    assert(ungulate.valid() && probe.valid());
    for(const auto& key:ungulate.sections){
        auto p=ungulate.sample(key.y);
        assert(std::abs(key.top-p.top)<1.e-9 && std::abs(key.width-p.width)<1.e-9);
    }
    for(int k=0;k<=500;k++){
        auto p=ungulate.sample(-1.01+k*(1.97/500.));
        assert(p.top>p.bottom && p.width>0.);
    }
    int contacts=0;
    for(auto profile:{afedit::boarLegs,probe})for(auto pace:{Pace::Walk,Pace::Trot,Pace::Bound}){
        for(bool fore:{true,false})for(int side:{-1,1}){
            double prior=0.;bool last=false;
            for(int i=0;i<1000;++i){
                const double distance=i*.003;
                auto step=profile.step(pace,fore,side,distance);
                double world=profile.leg(fore).footY+distance+step.reach;
                if(step.planted && last){assert(std::abs(world-prior)<1.e-9);++contacts;}
                if(step.planted)assert(step.lift==0.);
                last=step.planted;prior=world;
            }
        }
    }
    auto invalid=ungulate;invalid.sections[1].y=invalid.sections[0].y;assert(!invalid.valid());
    probe.gait[0].frontDuty=1.;assert(!probe.valid());
    std::printf("PASS two independent AF profiles, four supports, three gaits, %d planted intervals without slip\n",contacts);
}
