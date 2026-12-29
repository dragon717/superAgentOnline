// Local trial room. Link directly to the UE-independent game cloth and its
// learned update. The GM adds body compliance, a cape panel and guide transfer.
#include "Wear/Cloth.h"
#include "Wear/LayerContact.h"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <cstdlib>
#include <limits>
#include <numeric>

namespace trial {
using namespace ain;
using namespace ain::wear;
constexpr int W=9,H=16,CW=17,CH=19,N=24,BANDS=5,STEPS=240;
constexpr double dt=Cloth::dt;
struct Input {
    std::ifstream f;
    explicit Input(const char* path):f(path,std::ios::binary){}
    double number(){
        float a;
        if(!f.read(reinterpret_cast<char*>(&a),sizeof(a)) || !std::isfinite(a))throw std::runtime_error("invalid rig");
        return a;
    }
    unsigned index(unsigned limit){
        const auto q=number();
        if(q<0||q>=limit||q!=std::floor(q))throw std::runtime_error("invalid binding index");
        return unsigned(q);
    }
    V v(){return {number(),number(),number()};}
};
inline double sat01(double v){return std::clamp(v,0.,1.);}
inline double ease01(double v){v=sat01(v);return v*v*(3-2*v);}
struct Stats {
    double pin=0,seam=0,depth=0,stretch=0,floor=9,swing=0,indent=0,release=0;
    double contact=0,energy=0,motion=0;
    int attempts=0,accepted=0;
    void count(const Relax& opt){
        attempts+=int(opt.trials);accepted+=int(opt.accepted);energy+=opt.energySaved;
    }
};
// Inner contact bands are sampled from the actual skin cross-sections. Each
// ring has local rest length, capped inward travel, and a recovery spring.
// Circumferential strain drives the load, never the visual mesh's colour.
struct Band {
    Cloth loop;
    std::array<double,N> travel{},rate{},ceiling{},pressure{};
    std::array<V,N> base{},normal{};
    double gap=0;
    void load(Input& in){
        gap=in.number();
        for(int j=0;j<N;j++){
            base[j]=in.v();normal[j]=unit(in.v());ceiling[j]=in.number();
            Pin p{};p.initial=base[j]+normal[j]*gap;
            loop.pattern.vertices.push_back(p);loop.x.push_back(p.initial);
        }
        for(unsigned i=0;i<N;i++){
            for(unsigned h:{1u,2u}){
                unsigned j=(i+h)%N;
                loop.pattern.links.push_back({i,j,length(loop.x[i]-loop.x[j]),h==1?EdgeKind::Weft:EdgeKind::Bend});
            }
        }
        loop.lagrange.resize(loop.pattern.links.size());loop.optimizer.reset(loop.pattern);
    }
    void step(double shrink,Stats& stats,bool learned){
        auto& pos=loop.x;auto& p=loop.pattern;
        for(auto& e:p.links){
            e.natural=length(p.vertices[e.a].initial-p.vertices[e.b].initial)*(1.-shrink);
        }
        // Estimate the unopposed radial demand with the same learned and
        // length-projection passes as the garment. No drift of the ring axis.
        for(int i=0;i<N;i++)pos[i]=p.vertices[i].initial-normal[i]*travel[i];
        if(learned)loop.optimizer.apply(p,pos,.00085);
        std::fill(loop.lagrange.begin(),loop.lagrange.end(),0.);
        for(int k=0;k<10;k++)loop.elastic((k&1)!=0,0.);
        std::array<double,N> load{};
        for(int i=0;i<N;i++){
            double radial=dot(p.vertices[i].initial-pos[i],normal[i]);
            load[i]=std::clamp(radial-gap*.57,0.,.025);
        }
        for(int i=0;i<N;i++){
            double demand=.50*load[i]+.25*(load[(i+1)%N]+load[(i+N-1)%N]);
            double target=ceiling[i]*std::tanh(demand/std::max(.0001,ceiling[i])*.78);
            // Damped compliance splits the mismatch between tissue and cloth.
            rate[i]+=dt*(320.*(target-travel[i])-32.*rate[i]);
            travel[i]=std::clamp(travel[i]+rate[i]*dt,0.,ceiling[i]);
            pressure[i]=std::max(0.,demand-travel[i]);
            pos[i]=base[i]+normal[i]*(gap-travel[i]);
            stats.indent=std::max(stats.indent,travel[i]);
            stats.contact=std::max(stats.contact,std::max(0.,dot(base[i]-normal[i]*travel[i]-pos[i],normal[i])));
        }
    }
};
struct Cape {
    Cloth sheet;
    std::vector<V> rest;
    void load(Input& in){
        for(int r=0;r<CH;r++)for(int c=0;c<CW;c++){
            Pin v;v.initial=in.v();v.mobile=r?1.:0.;v.v=double(r)/(CH-1);
            v.normal={0,-1,0};sheet.pattern.vertices.push_back(v);rest.push_back(v.initial);
            unsigned a=r*CW+c;
            auto connect=[&](unsigned b,EdgeKind type){
                sheet.pattern.links.push_back({a,b,length(rest[a]-rest[b]),type});
            };
            if(r)connect(a-CW,EdgeKind::Warp);
            if(c)connect(a-1,EdgeKind::Weft);
            if(r&&c)connect(a-CW-1,EdgeKind::Bias);
            if(r&&c<CW-1)connect(a-CW+1,EdgeKind::Bias);
            if(r>1)connect(a-2*CW,EdgeKind::Bend);
            if(c>1)connect(a-2,EdgeKind::Bend);
        }
        sheet.x=sheet.prev=rest;sheet.lagrange.resize(sheet.pattern.links.size());
        sheet.optimizer.reset(sheet.pattern);
    }
    void step(V air,double t,Stats& stats,bool learned){
        if(rest.empty())return;
        for(size_t i=CW;i<rest.size();i++){
            const auto& v=sheet.pattern.vertices[i];
            V a=sheet.x[i],vel=(a-sheet.prev[i])*.93;
            double w=.13+.87*v.v;
            V drag=air*(3.7*w)-play::Y*(std::abs(air.x)*w*(2.3+.48*std::sin(t*6.+a.x*8.)));
            V force=drag-play::Z*9.81+(rest[i]-a)*((1.-v.v)*58.+23.);
            sheet.x[i]=a+bounded(vel+force*(dt*dt),.047);
            sheet.prev[i]=a;
        }
        if(learned)sheet.optimizer.apply(sheet.pattern,sheet.x);
        std::fill(sheet.lagrange.begin(),sheet.lagrange.end(),0.);
        for(int it=0;it<9;it++){
            sheet.elastic(it&1,0.);
            for(size_t i=CW;i<rest.size();i++){
                V& p=sheet.x[i];
                // A back panel may stream behind the wearer, but must not
                // cross the outer layer of the fitted coat or the ground.
                p.y=std::min(p.y,rest[i].y+.004);
                p.z=std::max(.008,p.z);
            }
        }
        for(int k=0;k<CW;k++)stats.pin=std::max(stats.pin,length(sheet.x[k]-rest[k]));
    }
};
struct Garment {
    Cloth dress;
    LayerContact layers;
    std::vector<V> offsets,unconstrained;
    std::vector<double> release;
    Support body;
    Cape cape;
    Band bands[BANDS];
    Stats stats;
    std::vector<V> rest;
    std::vector<double> clearance;
    int actor=0;
    void read(Input& in){
        const double version=in.number();
        if(version!=2601 && version!=2602)throw std::runtime_error("wrong rig version");
        actor=int(in.number());int hasCape=int(in.number());
        body.hip=in.v();
        for(auto& arr:body.arm)for(V& v:arr)v=in.v();
        for(int i=0;i<8;i++){
            auto a=in.v(),b=in.v();double r=in.number(),s=in.number();body.add(a,b,r,s);
        }
        Tailoring cut=Tailoring::fitted(actor<4);
        cut.guides=W;cut.rows=H;cut.sleeveEase=.008;
        if(!dress.cut(cut))throw std::runtime_error("pattern");
        auto& p=dress.pattern;
        // The lifted T-pose garments have asymmetric hems. Reuse the game's
        // topology and solver with our measured seam and quarter-panel lengths.
        for(auto& v:p.vertices){
            V world=in.v();rest.push_back(world);
            v.initial=world-body.hip;
            v.normal=unit(V{world.x,world.y-.02,0});
            clearance.push_back(in.number());
        }
        auto& links=p.links;
        links.erase(std::remove_if(links.begin(),links.end(),[](const Stitch& l){return l.type==EdgeKind::Stitch;}),links.end());
        p.seams=0;
        for(auto& e:links)e.natural=length(rest[e.a]-rest[e.b]);
        for(int j=1;j<H;j++){
            auto seam=[&](int a,int u,int b,int v){
                unsigned x=p.at(a,u,j),y=p.at(b,v,j);
                if(length(rest[x]-rest[y])>.0002)throw std::runtime_error("guide seam mismatch");
                links.push_back({x,y,0.,EdgeKind::Stitch});p.seams++;
            };
            seam(0,W-1,1,0);seam(2,W-1,3,0);seam(1,W-1,3,W-1);
            if(actor!=7)seam(0,0,2,0);
        }
        p.cut.backSeam=.78;
        dress.lagrange.resize(links.size());dress.reset();
        if(hasCape)cape.load(in);
        for(auto& b:bands)b.load(in);
        offsets.resize(rest.size());unconstrained.resize(rest.size());
        release.assign(cape.rest.size(),1.);
        if(version==2602){
            const auto n=in.index(100001),m=in.index(150001);
            if(!n||!m||actor!=1||!hasCape)throw std::runtime_error("incomplete body binding");
            auto& bag=layers.bag;
            bag.normal=in.v();bag.right=in.v();bag.up=in.v();bag.low=in.v();bag.high=in.v();
            if(std::abs(length(bag.normal)-1)>.001||std::abs(length(bag.right)-1)>.001||
               std::abs(length(bag.up)-1)>.001||bag.low.x>=bag.high.x||bag.low.y>=bag.high.y||
               bag.low.z>=bag.high.z)throw std::runtime_error("invalid bag plane");
            double hem=in.number();
            for(size_t i=0;i<release.size();i++)
                release[i]=ease01((hem+.005-cape.rest[i].z)/.115);
            std::vector<V> bodyPoints(n);
            for(auto& q:bodyPoints)q=in.v();
            layers.probes.resize(m);
            for(auto& point:layers.probes){
                point.rest=in.v();
                for(auto& k:point.node)k=in.index(W*H*4);
                double sum=0.;
                for(auto& w:point.weight){w=in.index(32001)/32000.;sum+=w;}
                if(std::abs(sum-1.)>1.e-6)throw std::runtime_error("invalid cloth weights");
            }
            layers.prepare(bodyPoints,dress.pattern);
        }
        if(in.f.peek()!=EOF)throw std::runtime_error("extra rig bytes");
    }
    void strainLimit(int passes=14){
        // The GM has smaller and more strongly tapered panels than the
        // runtime overcoat. Repair both sides of every shared panel seam.
        const auto& p=dress.pattern;
        for(int it=0;it<passes;it++){
            for(size_t e=0;e<p.links.size();e++){
                const auto& link=p.links[(it&1)?p.links.size()-1-e:e];
                if(link.type!=EdgeKind::Warp && link.type!=EdgeKind::Weft)continue;
                V a=dress.x[link.a],b=dress.x[link.b],d=b-a;
                double len=length(d),maxLen=link.natural*1.035;
                if(len<=maxLen)continue;
                double ia=p.vertices[link.a].mobile,ib=p.vertices[link.b].mobile;
                if(ia+ib<=0)continue;
                V correction=d*((len-maxLen)/(len*(ia+ib)));
                dress.x[link.a]=a+correction*ia;dress.x[link.b]=b-correction*ib;
            }
            dress.collision(body,1,false);
            dress.closeSeams(body);
        }
    }
    std::vector<float> frames;
    void put(V d){
        if(!std::isfinite(d.x+d.y+d.z)||length(d)>.62)throw std::runtime_error("invalid displacement");
        frames.push_back(float(d.x));frames.push_back(float(d.z));frames.push_back(float(-d.y));
    }
    void solve(double fit,double wind,bool learned){
        dress.trained=learned;
        for(int frame=0;frame<=STEPS;frame++){
            double t=frame*dt;
            double load=ease01(t/.55);
            double gust=ease01(t/.65)*(1.-ease01((t-2.85)/.82));
            double velocity=wind*.70*gust*(.76+.21*std::sin(3.6*t)+.12*std::sin(7.1*t));
            V air={velocity,-.38*velocity,.08*velocity*std::sin(t*4.4)};
            dress.advance(body,dt,air,0.);
            strainLimit();
            cape.step(air,t,stats,learned);
            for(int b=0;b<BANDS;b++)bands[b].step(fit*.10*load*(b==0?1.:b<3?.83:.76),stats,learned);
            const double blend=ease01(t/.30);
            if(!layers.probes.empty()||frame%2==0){
                for(size_t i=0;i<rest.size();i++){
                    const auto& v=dress.pattern.vertices[i];
                    V delta=dress.x[i]-rest[i];
                    const double inside=dot(delta,v.normal);
                    if(inside< -clearance[i])delta=delta+v.normal*(-clearance[i]-inside);
                    offsets[i]=bounded(delta,.172)*blend*ease01((v.v-.085)/.38);
                }
                if(!layers.probes.empty()&&frame>0){
                    unconstrained=offsets;
                    layers.project(offsets);
                    double impulse=0.;
                    // Return contact to the integrator on every physics tick.
                    // Move the history too, cancelling only inward velocity.
                    for(size_t i=0;i<rest.size();++i){
                        const auto shift=offsets[i]-unconstrained[i];
                        if(dot(shift,shift)<1.e-18)continue;
                        impulse=std::max(impulse,dot(shift,shift));
                        V n=unit(shift),v=dress.x[i]-dress.prev[i];
                        dress.x[i]=dress.x[i]+shift;
                        dress.prev[i]=dress.prev[i]+shift+n*std::min(0.,dot(v,n));
                    }
                    // The bag and lining push back on the solver. Reapply the
                    // same body constraint to the integrated pose so the
                    // reaction cannot wedge a guide inside the thigh.
                    if(impulse>1.e-10){
                        strainLimit(4);
                        dress.freeTrapped(body);
                    }
                }
            }
            dress.measure(body);
            stats.seam=std::max(stats.seam,dress.seamGap);
            stats.pin=std::max(stats.pin,dress.anchorError);
            stats.depth=std::max(stats.depth,dress.bodyDepth);
            stats.stretch=std::max(stats.stretch,dress.peakStretch);
            stats.floor=std::min(stats.floor,dress.lowest);
            if(frame%2)continue;
            put({});
            for(V delta:offsets){
                stats.swing=std::max(stats.swing,length(delta));
                put(delta);
            }
            for(auto& arr:dress.sleeves)for(auto& sleeve:arr)
                for(int j=0;j<Sleeve::count;j++){
                    V d=sleeve.xyz[j]-sleeve.goal[j];
                    // Sleeve roots and wrists have zero mobility.
                    put(bounded(d,.009)*blend);
                }
            for(size_t i=0;i<cape.rest.size();i++){
                V d=bounded(cape.sheet.x[i]-cape.rest[i],.215)*(blend*release[i]);
                stats.swing=std::max(stats.swing,length(d));put(d);
            }
            for(auto& b:bands){
                for(int j=0;j<N;j++)put(-b.normal[j]*b.travel[j]);
            }
        }
        // Check recovery independently of the frames presented to the viewer.
        for(int k=0;k<90;k++)for(auto& b:bands)b.step(0.,stats,learned);
        for(auto& b:bands){
            for(auto x:b.travel)stats.release=std::max(stats.release,x);
            stats.count(b.loop.optimizer);
        }
        stats.count(dress.optimizer);stats.count(cape.sheet.optimizer);
        for(auto& arr:dress.sleeves)for(auto& arm:arr)stats.count(arm.relax);
        if(learned && (!dress.optimizer.trials||!stats.accepted))throw std::runtime_error("inactive NeDO");
    }
};
}
int main(int argc,char** argv)try{
    if(argc!=5)return 2;
    trial::Input in(argv[1]);trial::Garment g;g.read(in);
    double fit=std::stod(argv[2]),wind=std::stod(argv[3]);
    if(!(fit>=0&&fit<=1&&wind>=0&&wind<=8))return 3;
    g.solve(fit,wind,std::string(argv[4])=="1");auto& s=g.stats;
    std::cout<<std::setprecision(10)<<"{\"frames\":121,\"hz\":60,\"fps\":30,\"nodes\":"<<g.frames.size()/(121*3)
        <<",\"trials\":"<<s.attempts<<",\"accepted\":"<<s.accepted<<",\"saved\":"<<s.energy
        <<",\"pinMm\":"<<s.pin*1000<<",\"seamMm\":"<<s.seam*1000<<",\"bodyMm\":"<<s.depth*1000
        <<",\"groundMm\":"<<s.floor*1000<<",\"stretch\":"<<s.stretch<<",\"motionMm\":"<<s.swing*1000
        <<",\"indentMm\":"<<s.indent*1000<<",\"unloadMm\":"<<s.release*1000
        <<",\"layerCorrections\":"<<g.layers.corrections<<",\"layerResidualMm\":"<<g.layers.residual*1000
        <<",\"layerPeakMm\":"<<g.layers.peak*1000<<",\"layerSamples\":"<<g.layers.probes.size()
        <<",\"contactMm\":"<<s.contact*1000<<",\"mainAccepted\":"<<g.dress.optimizer.accepted<<"}\n";
    std::cout.write(reinterpret_cast<const char*>(g.frames.data()),std::streamsize(g.frames.size()*sizeof(float)));
    return std::cout.good()?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 4;}
