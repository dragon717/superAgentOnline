#include "Courier.h"
#include "af/FeatherWing.h"
#include "af/CharacterAdjuster.h"
#include "Sensation.h"
#include "af/CourierWeave.h"
#include "af/Expression.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace af;
using Clock=std::chrono::steady_clock;
#define EXPECT(condition) do{if(!(condition)){std::fprintf(stderr,"FAIL %d %s\n",__LINE__,#condition);std::exit(1);}}while(false)
namespace {
double elapsed(Clock::time_point from){return std::chrono::duration<double,std::micro>(Clock::now()-from).count();}
double median(std::vector<double> a){std::sort(a.begin(),a.end());return a[a.size()/2];}
void garment(){
    courier::Twill cloth(8),same(8),other(9);
    int changed=0;
    for(int i=0;i<128;++i){
        float u=i/128.f,v=((i*31)%128)/128.f;
        auto a=cloth.sample(u,v),b=same.sample(u,v);
        EXPECT(a.height==b.height&&a.rough==b.rough&&length(a.dye-b.dye)==0);
        EXPECT(a.rough>=0&&a.rough<=1&&finite(a.dye));
        for(auto shift:{V3{1,0,0},V3{0,-1,0},V3{-1,1,0}}){
            auto c=cloth.sample(u+shift.x,v+shift.y);
            EXPECT(length(a.dye-c.dye)<.0001f&&std::abs(a.height-c.height)<1.e-5f&&std::abs(a.rough-c.rough)<1.e-6f);
            EXPECT(length(cloth.normal(u,v,1.f/512)-cloth.normal(u+shift.x,v+shift.y,1.f/512))<1.e-5f);
        }
        changed+=other.sample(u,v).height!=a.height;
    }
    EXPECT(changed>110);
}
void adjust(){
    CharacterAdjuster a;
    EXPECT(a.valid()&&!a.body.dressed);
    EXPECT(!a.apply({{"height-mm",1850},{"span-mm",1420}}));
    EXPECT(a.body.heightMm==1623&&a.body.spanMm==1622);
    EXPECT(!a.apply({{"ear-out",2}})&&!a.apply({{"unknown",1}}));
    EXPECT(a.apply({{"height-mm",1820},{"span-mm",1820},{"brow-peak",1.5f},{"ear-out",.86f}}));
    EXPECT(a.body.browPeakMm==1.5f&&a.body.earProjection==.86f);
    example::Courier c;c.body=a.body;
    auto recipe=c.build();
    EXPECT(recipe.valid());
    GeoRecipe read;EXPECT(decode(encode(recipe),read));
    const auto f=Figure::from(read.parts.back());
    EXPECT(f.earProjection==.86f&&f.browPeakMm==1.5f);
    EXPECT(read.parts.front().d.x==1.5f);
}
void testBody(){
    example::Courier c;
    Geometry hot;Jobs jobs(5),one(1);

    for(int test=0;test<24;++test){
        c={};auto& f=c.body;
        switch(test){
            case 1:f.heightMm=1708;break;
            case 2:f.spanMm=1716;break;
            case 3:f.hipRatio=.555f;break;
            case 4:f.frame=1.083f;break;
            case 5:c.ponytail=.72f;break;
            case 6:f.subcutis=1.36f;break;
            case 7:f.chest=1.22f;break;
            case 8:c.hair=false;break;
            case 9:case 10:f.dressed=false;c.hair=test==10;break;
            case 11:f={1490,1490,.48f,.88f,true,.62f,.66f};break;
            case 12:f={1850,1910,.565f,1.15f,true,1.3f,1.41f};break;
            case 13:f={1840,1740,.545f,.96f,false};break;
            case 14:f={1510,1520,.55f,1.1f,false};break;
            case 15:c.ponytail=1.28f;break;
            case 16:c.seed=1;break;
            case 18:f.jaw=.86f;f.pupilMm=53;break;
            case 19:f.jaw=1.14f;f.pupilMm=65;break;
            case 20:f.dressed=false;c.hair=false;f.pupilMm=53;break;
            case 21:f.dressed=false;c.hair=false;f.jaw=.88f;break;
            case 22:f.dressed=false;c.hair=false;f.frame=1.13f;break;
        }
        float tier=example::Courier::preview;
        auto r=c.build(tier);
        auto pkt=encode(r);GeoRecipe restored;
        EXPECT(r.valid()&&!pkt.empty()&&pkt.size()<32768&&decode(pkt,restored)&&encode(restored)==pkt);
        EXPECT(hot.build(r,jobs));
        Geometry cold;EXPECT(cold.build(restored,one));
        auto& m=hot.mesh;EXPECT(m.digest()==cold.mesh.digest());EXPECT(audit(m).closed());
        if(!test)EXPECT(m.faces()>=250000&&m.faces()<260000);
        const auto& head=r.parts.front();
        size_t headCount=head.sides*((head.sections.size()-1)*head.steps+1)+2-size_t(r.joinedNeck());
        EXPECT(r.joinedNeck()==!f.dressed);
        auto read=Figure::from(restored.parts.back());
        EXPECT(read.jaw==f.jaw&&read.pupilMm==f.pupilMm);
        EXPECT(std::abs(head.profile[2].radius*20-f.pupilMm)<.01f);
        EXPECT(r.parts[1].shape==Shape::Oval&&r.parts[1].a.x==-head.profile[2].radius);
        if(!f.dressed){
            bool sewn=false;
            for(size_t j=m.indices.size()-3*(head.sides+128);j<m.indices.size();j+=3){
                auto low=std::min({m.indices[j],m.indices[j+1],m.indices[j+2]});
                auto high=std::max({m.indices[j],m.indices[j+1],m.indices[j+2]});
                if(low<head.sides&&high>=headCount)sewn=true;
            }
            EXPECT(sewn);
        }
        float heel=100000,crown=-100000,span=0;
        float tipL=1.e6f,tipR=-1.e6f;
        for(size_t i=0;i<m.size();++i){
            V3 q=f.worldCm(m.pos(i))*10;
            if(i<headCount)crown=std::max(crown,q.z);
            heel=std::min(heel,q.z);tipL=std::min(tipL,q.x);tipR=std::max(tipR,q.x);
            if(!f.dressed){
                // No dress or display suit can survive in a base body packet.
                // A bald study has only face/skin, eyes, iris, pupils,
                // nostril recesses, lashes and nails. Optional hair has its own pin.
                const auto id=m.material[i];
                if(!c.hair)EXPECT(id==0||id==3||(id>=4&&id<=7)||id==13||id==14||id==15||id==21||id==43);
                EXPECT(id<29||id==43);
            }
        }
        span=tipR-tipL;
        EXPECT(std::abs(crown-f.heightMm)<.5f&&std::abs(heel)<.5f&&std::abs(span-f.spanMm)<.5f);
        using ain::wear::ContactAtlas;
        using ain::wear::Side;
        using ain::wear::Zone;
        EXPECT(ContactAtlas::locate(f,-f.elbow(),0,f.shoulder()).zone==Zone::Elbow);
        EXPECT(ContactAtlas::locate(f,f.wrist()+45,0,f.shoulder()).zone==Zone::Hand);
        EXPECT(ContactAtlas::locate(f,-90,45,f.knee()).side==Side::Left);
        EXPECT(ContactAtlas::locate(f,90,45,f.knee()).zone==Zone::Knee);
        EXPECT(ContactAtlas::locate(f,20,85,f.heightMm-100).zone==Zone::Head);
        EXPECT(ContactAtlas::locate(f,0,-65,f.shoulder()-97).zone==Zone::Back);
        EXPECT(ContactAtlas::locate(f,0,91,f.shoulder()-97).zone==Zone::Chest);
        EXPECT(ContactAtlas::locate(f,127*f.frame,8,f.shoulder()-141).zone==Zone::Flank);
        EXPECT(f.knee()<f.hip()&&f.hip()<f.shoulder()&&f.elbow()<f.wrist());
        EXPECT(std::abs(f.anteriorReference(1).centre.x+f.anteriorReference(-1).centre.x)<.001f);
        std::printf("sample=%d faces=%zu height=%.3f span=%.3f floor=%.3f parts=%zu packet=%zu\n",test,m.faces(),crown,span,heel,hot.stats.rebuilt,pkt.size());
    }
    for(float h:{0.f,-1.f,2000.f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}){
        c.body.heightMm=h;EXPECT(!c.build().valid());
    }
    c={};c.body.pupilMm=99;EXPECT(!c.build().valid());
    c={};c.body.jaw=0;EXPECT(!c.build().valid());
    c={};auto r=c.build();r.owner=AssetKind::Monster;EXPECT(!r.valid());
}
void liveActor(){
    // Compare the same eleven posed studio meshes. Full builds include
    // binding. The steady-state path excludes the one-time prepare. I/O,
    // rendering and digest checks are outside both timings.
    Jobs jobs(6);
    example::Courier recipe;
    example::CourierInstance actor;
    EXPECT(!actor.pose(.4f));
    auto start=Clock::now();EXPECT(actor.prepare(recipe,jobs,1));double prepare=elapsed(start);
    std::vector<double> cold,hot;
    for(int n=0;n<11;++n){
        float mood=float(n-5)/5;
        example::CourierInstance fresh;
        start=Clock::now();EXPECT(fresh.prepare(recipe,jobs,1));EXPECT(fresh.pose(mood));
        cold.push_back(elapsed(start));
        start=Clock::now();EXPECT(actor.pose(mood));hot.push_back(elapsed(start));
        EXPECT(fresh.mesh().digest()==actor.mesh().digest());
    }
    std::printf("full_pose build_and_bind_us=%.3f cached_pose_us=%.3f first_prepare_us=%.3f speedup=%.2fx mesh_equal=11/11\n",
            median(cold),median(hot),prepare,median(cold)/median(hot));
    EXPECT(!actor.pose(std::numeric_limits<float>::quiet_NaN()));
    recipe.ponytail=.72f;EXPECT(actor.prepare(recipe,jobs,1));
    example::CourierInstance reference;EXPECT(reference.prepare(recipe,jobs,1));
    EXPECT(actor.mesh().digest()==reference.mesh().digest());
}
void expression(){
    example::Courier c;Geometry g;Jobs j(6);
    EXPECT(g.build(c.build(),j));
    auto& m=g.mesh;auto full=m,live=m;
    Expression e;auto clock=Clock::now();e.bind(m);double bind=elapsed(clock);
    std::vector<double> baseline,fast;
    auto dense=[&](float value){
        for(size_t k=0;k<m.size();++k){
            V3 p=m.pos(k),d=Expression::response(p,m.material[k]);
            if(dot(d,d)>1.e-10f)p+=d*value;
            full.x[k]=p.x;full.y[k]=p.y;full.z[k]=p.z;
        }
    };
    for(int n=-4;n<101;++n){
        float s=std::sin(1.7f*n);
        double a,b;
        auto profile=[&](auto block){auto start=Clock::now();block();return elapsed(start);};
        auto slow=[&](){return profile([&](){dense(s);});};
        auto quick=[&](){return profile([&](){e.evaluate(s,live);});};
        if(n%2==0){a=slow();b=quick();}else{b=quick();a=slow();}
        EXPECT(full.x==live.x&&full.y==live.y&&full.z==live.z);
        if(n>=0){baseline.push_back(a);fast.push_back(b);}
    }
    e.evaluate(0,live);EXPECT(live.digest()==m.digest());
    std::printf("expression vertices=%zu active=%zu bind_us=%.3f dense_us=%.3f cached_us=%.3f speedup=%.2fx positions_equal=101/101\n",
        m.size(),e.affected,bind,median(baseline),median(fast),median(baseline)/median(fast));
}
void wingFeature(){
    Jobs jobs(2);
    int tried=0;
    for(auto kind:{AssetKind::Character,AssetKind::Monster}){
        for(int count:{3,4,5,7,8}){
            GeoRecipe host(kind,101+count);
            const bool monster=kind==AssetKind::Monster;
            // Different host, depth, span, shoulder height and body plan.
            const float z=monster?1.15f:1.44f;
            const float width=monster?.37f:.19f;
            host.oval(27,{0,0,z-.14f},{width,monster?.81f:.14f,.33f},28,12);
            Geometry evaluated;
            EXPECT(evaluated.build(host,jobs));
            auto body=evaluated.mesh;
            FeatherWing wing{{width*.94f,monster?.08f:.13f,z},monster?1.92f:.86f,monster?.86f:1.17f,monster?1.21f:.87f,count};
            EXPECT(wing.attach(host,27,64));
            EXPECT(host.parts.size()==1+2*size_t(count+1));
            EXPECT(evaluated.build(host,jobs));
            EXPECT(audit(evaluated.mesh).closed());
            for(size_t j=0;j<body.size();j++)EXPECT(length(evaluated.mesh.pos(j)-body.pos(j))==0);
            auto packet=encode(host);GeoRecipe restored;
            EXPECT(decode(packet,restored));
            Geometry cold;EXPECT(cold.build(restored,jobs));
            EXPECT(cold.mesh.digest()==evaluated.mesh.digest());
            for(int i=0;i<2*count;i++){
                auto& materials=cold.mesh.material;
                EXPECT(std::count(materials.begin(),materials.end(),64+i)>0);
            }
            ++tried;
        }
    }
    GeoRecipe unknown;FeatherWing wing;
    EXPECT(!wing.attach(unknown,0,16) && unknown.parts.empty());
    GeoRecipe host(AssetKind::Character);wing.count=0;EXPECT(!wing.attach(host,0,16));
    std::printf("PASS independent wing attachments=%d, unchanged host, recipe round-trip, scope and rejection\n",tried);
}
}
int main(){wingFeature();adjust();garment();testBody();expression();liveActor();}
