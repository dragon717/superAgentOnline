#include "People/TownLife.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace ain;
using namespace ain::people;
static std::vector<unsigned char> readPerson(const char* name){
    std::ifstream file(std::string("Art/People/")+name+".bin",std::ios::binary);
    assert(file);return {std::istreambuf_iterator<char>(file),{}};
}
int main(){
    town::ResidentHeads heads;
    MotionLibrary library;
    auto art=readPerson("ResidentHeads"),clip=readPerson("Motion");
    assert(library.load(clip.data(),clip.size()));
    assert(heads.load(art.data(),art.size()));
    assert(!heads.load(art.data(),art.size()-3));
    art[0]=0;assert(!heads.load(art.data(),art.size()));
    double deviation=0,eyeError=0,largest=0;
    int fibres=0,flyaways=0,branches=0;
    const auto field=portrait::Controls::field();
    for(const auto& s:field.actors)assert(s.get(portrait::Hold)==0.&&s.solveHair());
    for(int i=0;i<8;i++){
        auto id=town::Local(i);
        const auto& ref=town::dimensions[i];
        auto b=library.sample(Motion::Idle,0,{},0,town::height(id),false);
        town::stature(b,id,0,0);b.skull=axes(0.);
        const auto& shape=heads.models[i];
        assert(shape.ready());
        for(int level=0;level<2;level++){
            const auto& piece=shape.detail[level].hair;
            std::vector<unsigned> refs(shape.guides.size(),0);
            for(auto id0:piece.triangles){
                assert(id0<piece.points.size());
                const auto& v=piece.points[id0];
                if(v.first)refs.at(v.first-1)++;
            }
            for(size_t j=0;j<refs.size();j++)if(shape.guides[j].zone==portrait::Detail){
                assert(refs[j]!=0);
                if(!level)++flyaways;
            }
        }
        eyeError=std::max(eyeError,std::abs(b.eyes.z-ref.eyeZ));
        assert(std::abs((b.shoulder[0].z+b.shoulder[1].z)*.5-ref.shoulderZ)<1.e-6);
        portrait::State s;s.pose(portrait::Neutral);
        double crown[2]={0,0};
        for(int k=0;k<2;k++){
            Mesh face;shape.apply(face,id,b,0,0,{},0.,&s,k==0);
            for(auto& v:face.vertices)crown[k]=std::max(crown[k],v.position.z);
            deviation=std::max(deviation,std::abs(crown[k]-ref.crownZ));
        }
        assert(std::abs(crown[0]-crown[1])<.005);
        HairFrame hair;Mesh scalp;
        auto make=[&](double t,bool fine){
            scalp.clear();town::coiffure(scalp,shape,b,t,fine,&s,hair);
            double sum=0;
            for(size_t j=0;j<scalp.vertices.size();j++){
                const auto& v=scalp.vertices[j];
                assert(std::isfinite(length(v.normal)) && length(v.position-b.eyes)<1.25);
                sum+=dot(v.position,{.98,.47,-.8})*(1+j%43);
            }
            return sum;
        };
        auto base=make(0,true);
        assert(hair.curves.empty() && !scalp.vertices.empty());
        s.set(portrait::Length,121);s.hairstyle(portrait::Airy);s.set(portrait::Wind,80);
        assert(s.value[portrait::Length]==121 && s.solveHair());
        double result=make(.016,true);
        assert(std::abs(result-base)>1.e-3 && hair.curves.size()==shape.guides.size());
        fibres+=int(hair.curves.size());
        const auto* ptr=hair.curves.data();
        make(.016,false);assert(ptr==hair.curves.data());
        assert(make(.016,true)==result);
        for(int t=2;t<15;t++)make(t/60.,t%2);
        assert(std::abs(make(.35,true)-result)>1.e-3);
        for(size_t index=0;index<hair.curves.size();++index){
            const auto& guide=hair.curves[index];
            auto anchor=guide.rest[0];
            if(guide.parent>=0){
                ++branches;
                assert(size_t(guide.parent)<index && guide.attach>=0. && guide.attach<=1.);
                const auto& driver=hair.curves[guide.parent];
                const auto& turns=hair.turns[guide.parent];
                double t=guide.attach*(portrait::knots-1);
                int k=std::min(int(t),portrait::knots-2);
                auto placed=[&](int j){return driver.q[j]+turns[j].apply(guide.rest[0]-driver.rest[j]);};
                anchor=along(placed(k),placed(k+1),t-k);
            }
            assert(mag(guide.q[0]-anchor)<1.e-8);
            if(guide.zone==portrait::Tied)assert(mag(guide.q[8]-guide.rest[8])==0.);
            largest=std::max(largest,mag(guide.offset(1.)));
        }
        s.set(portrait::Groom,0);make(1,true);assert(!scalp.vertices.size()&&hair.curves.empty());
        s.restore();assert(make(1.,true)==base);
        std::cout<<"PASS "<<i<<" eyes "<<b.eyes.z<<" near/far "<<crown[0]<<" / "<<crown[1]<<" m\n";
    }
    std::cout<<"Peak eye error "<<eyeError*1000<<" mm, max upright crown error "<<deviation*1000
             <<" mm, "<<fibres<<" guides, "<<branches<<" parented, including "<<flyaways<<" visible flyaways, maximum tip travel "<<largest<<" mm\n";
    assert(eyeError<.0001 && deviation<.005 && largest<360.);
}
