// Inspect referenced edges in the actual skinned fall. The A/B metric is
// independent of the player's generated guides and internal binding table.
#include "People/Resident.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace ain;
using namespace ain::people;
namespace {
template<class T> bool read(const char* name,T& model){
    std::ifstream f(std::string("Art/People/")+name+".bin",std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(f)),{});
    return f && model.load(bytes.data(),bytes.size());
}
// Compare the visible surfaces at the tightest fold, including both
// layers. The motion test alone would miss the shirt poking through.
void checkLining(const Cast& cast,bool verify){
    Traveler actor;assert(read("Traveler0",actor));
    Person p;p.wardrobe.enabled=true;p.wardrobe.wind={3.4,-.8,0};
    const double duration=actor.bank.find(10).duration();
    const V eye=V{0,0,.76}+V{-2.24,-1.51,.27};
    const V aim=unit(V{0,0,.76}-eye),right=unit(cross(aim,Z)),up=cross(right,aim);
    for(int i=0;i<=86;i++){
        assert(cast.player(p,actor,10,i/(60.*duration),{},.23,i/60.,true));
        if(i!=60&&i!=86)continue;
        auto& m=p.parts[Fabric];
        size_t under=m.vertices.size()-actor.points.size();
        for(auto pixel:std::vector<std::pair<int,int>>{{366,612},{370,607},{326,646},{328,645},{371,547}}){
            if((pixel.second==547)!=(i==86))continue;
            V base=eye+right*((pixel.first-432.)*1.96/972.)+up*((486.-pixel.second)*1.96/972.);
            double hit[2]={100.,100.};
            for(size_t k=0;k<m.indices.size();k+=3){
                auto a=m.vertices[m.indices[k]].position;
                auto b=m.vertices[m.indices[k+1]].position;
                auto c=m.vertices[m.indices[k+2]].position;
                V n=cross(b-a,c-a);
                if(std::abs(dot(n,aim))<1.e-15)continue;
                double t=dot(n,a-base)/dot(n,aim);
                V x=base+aim*t;
                if(dot(n,cross(b-a,x-a))<0. || dot(n,cross(c-b,x-b))<0. || dot(n,cross(a-c,x-c))<0.)continue;
                auto& depth=hit[m.indices[k]>=under];depth=std::min(depth,t);
            }
            std::cout<<"roll "<<i<<" pixel "<<pixel.first<<","<<pixel.second<<" outside mm "<<(hit[1]-hit[0])*1000<<std::endl;
            if(verify)assert(hit[1]<100. && hit[1]>hit[0]+.001);
        }
    }
}
void inspectFall(const Cast& cast,const Traveler& actor,int take,bool verify){
    Person player;player.wardrobe.enabled=true;
    player.wardrobe.wind={3.4,-.8,0};
    auto rest=[&](unsigned i){return actor.vec(actor.points[i].pos);};
    std::vector<unsigned> hair;
    struct Edge {unsigned a,b;double rest;};
    std::vector<Edge> edges;
    for(unsigned i=0;i<actor.points.size();i++)
        if(actor.points[i].part==2&&rest(i).z<1.345)hair.push_back(i);
    for(unsigned i=0;i<actor.triangles.size();i+=3)for(int j=0;j<3;j++){
        auto a=actor.triangles[i+j],b=actor.triangles[i+(j+1)%3];
        auto d=length(rest(a)-rest(b));
        if(a>b && actor.points[a].part==2 && actor.points[b].part==2 && rest(a).z<1.345 && d>=.004)
            edges.push_back({a,b,d});
    }
    std::vector<V> last(actor.points.size());
    size_t floor=0;double tip=0,stretch=0;
    int frames=std::max(246,int(std::ceil(60.*actor.bank.find(take).duration())));
    for(int i=0;i<=frames;i++){
        double phase=std::min(1.,i/(60.*actor.bank.find(take).duration()));
        auto draw=[&](){assert(cast.player(player,actor,take,phase,{},.23,i/60.,true));};
        draw();
        const auto& mesh=player.parts[Fabric];
        auto start=mesh.vertices.size()-actor.points.size();
        auto at=[&](unsigned k){return mesh.vertices[start+k].position;};
        for(auto k:hair){
            const V p=at(k);assert(std::isfinite(length(p)));
            if(p.z<.00601)++floor;
            if(i && rest(k).z<1.02)tip=std::max(tip,length(p-last[k])*1000.);
            last[k]=p;
        }
        double sum=0.;
        for(auto& e:edges){
            double strain=std::max(0.,length(at(e.a)-at(e.b))/e.rest-1.);
            sum+=strain*strain;
        }
        stretch=std::max(stretch,std::sqrt(sum/edges.size()));
        if(i%37==0){
            draw();
            for(auto k:hair)assert(length(at(k)-last[k])==0.);
        }
    }
    std::cout<<"motion="<<take<<" samples="<<frames+1<<" edges="<<edges.size()
        <<" floor="<<floor<<" peakTipMm="<<tip<<" peakRmsPct="<<stretch*100.<<std::endl;
    if(verify){
        assert(stretch<.05&&tip<75.);
        if(take==55)assert(tip<55. && floor<7500);
    }
}
}
// Compare posed surface positions, including fixed roots and both LOD reads.
// The reference omits just the crown displacement on the identical frame.
static void checkCrownAndShirt(const Cast& cast,int role){
    Traveler actor;assert(read(role?"Traveler1":"Traveler0",actor));
    Traveler::SkinFrame frame;assert(actor.sample(1,.37,{},.23,frame));
    const auto& b=frame.pose;
    const V gust{3.18,-2.01,.16};
    auto distance=[](const Mesh& a,const Mesh& b){
        assert(a.vertices.size()==b.vertices.size()&&a.indices==b.indices);
        double peak=0.;
        for(auto k:a.indices)peak=std::max(peak,length(a.vertices[k].position-b.vertices[k].position));
        return peak;
    };
    std::vector<bool> active(actor.points.size());
    for(auto& a:actor.crown.visible)active[a.vertex]=true;
    assert(actor.crown.visible.size()>100);
    auto pose=[&](Scalp& state){
        Mesh m;
        actor.draw(m,frame,b,0.,0);
        state.place(m,0,actor.crown);
        return m;
    };
    Scalp none;auto original=pose(none);
    auto run=[&](int hz){
        Scalp g;
        for(int k=0;k<=hz;k++)g.advance(actor.crown,{b.eyes,b.skull},1.,role,double(k)/hz,gust,.3);
        assert(g.steps==61);
        auto strong=pose(g);
        const double travel=distance(strong,original);
        assert(travel>.0005&&travel<.020);
        unsigned accepted=0,roots=0;
        for(const auto& rod:g.guides){
            assert(length(rod.offset[0])<1.e-9);
            for(auto& step:rod.solve.history)if(nedo::squared(step.applied)>0.)++accepted;
        }
        assert(accepted);
        for(unsigned k=0;k<actor.points.size();++k)if(!active[k]){
            assert(length(strong.vertices[k].position-original.vertices[k].position)<1.e-9);
            if(actor.points[k].part==2)++roots;
        }
        assert(roots>10);
        g.advance(actor.crown,{b.eyes,b.skull},1.,role,1.,-gust,0.);
        assert(g.steps==61&&distance(strong,pose(g))==0.);
        for(int k=1;k<=hz*2;k++)g.advance(actor.crown,{b.eyes,b.skull},1.,role,1.+double(k)/hz,{},.3);
        const double settled=distance(pose(g),original);
        assert(settled<travel*.65);
        g.advance(actor.crown,{b.eyes,b.skull},1.,role,.2,{},.3);
        Scalp reset;reset.advance(actor.crown,{b.eyes,b.skull},1.,role,.2,{},.3);
        assert(g.steps==1&&distance(pose(g),pose(reset))==0.);
        std::cout<<"crown "<<role<<" "<<hz<<"Hz roots "<<roots<<" exposed "<<actor.crown.visible.size()
                 <<" trained "<<accepted<<" gust mm "<<travel*1000.<<" rest mm "<<settled*1000.<<std::endl;
        return strong;
    };
    auto baseline=run(60);
    for(int hz:{30,90,120})assert(distance(baseline,run(hz))<.00001);
    Person live;live.wardrobe.enabled=true;live.wardrobe.wind=gust;
    for(int i=0;i<=18;i++)assert(cast.player(live,actor,1,.37,{},.23,double(i)/30.,true));
    const auto& suit=live.wardrobe;
    assert(live.fall.crown.steps==37&&suit.solver.optimizer.accepted);
    for(auto& sleeve:suit.solver.sleeves)for(auto& section:sleeve)assert(section.relax.accepted);
    const Basis soles[]={frame.bones[17].r,frame.bones[29].r};
    auto dress=[&](wear::PlayerDress state){
        Mesh m;
        assert(state.place(m,live.pose,role,.6,true,soles));
        return m;
    };
    const Mesh sewn=dress(suit);
    for(auto key:{wear::Piece::Bodice,wear::Piece::LeftLeg,wear::Piece::RightLeg}){
        auto off=suit;
        auto& cut=off.panels.cuts[size_t(key)];
        assert(cut.neural.accepted&&cut.steps==37);
        for(auto& p:cut.field)p.displacement={};
        const double delta=distance(sewn,dress(off));
        std::cout<<"traveler "<<role<<" cloth "<<int(key)<<" visible mm "<<delta*1000.<<std::endl;
        assert(delta>.00005&&delta<.009);
    }
}

int main(int argc,char** argv){
    Traveler actor;Cast cast;assert(read("Traveler1",actor));
    assert(cast.load([](const char* key,auto& asset){return read(key,asset);}));
    const bool verify=argc<2 || std::string(argv[1])!="--measure-only";
    for(int role:{0,1})checkCrownAndShirt(cast,role);
    checkLining(cast,verify);
    for(int take:{55,10,7,51,52})inspectFall(cast,actor,take,verify);
}
