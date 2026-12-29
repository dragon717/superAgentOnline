#include "../Validation/Atelier/Residents/CourierScenario.h"
#include <cassert>
#include <iomanip>
#include <iostream>
#include <chrono>
#include <limits>
using namespace courier_test;
using Mantle=wear::CourierMantle;
namespace {
void point(std::ostream& o,V p){o<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}
void writePose(std::ostream& o,const Mantle& m,const BodyPose& b,int frame){
    auto pair=[&](const V* p){o<<'[';point(o,p[0]);o<<',';point(o,p[1]);o<<']';};
    o<<std::setprecision(11)<<"{\"frame\":"<<frame<<",\"time\":"<<frame/60.<<",\"stage\":\""
        <<(frame<10?"rest":frame<74?"reach":frame<147?"gust":"release")<<"\",\"neck\":";
    point(o,b.neck);o<<",\"axes\":[";point(o,b.chest.x);o<<',';point(o,b.chest.y);o<<',';point(o,b.chest.z);
    o<<"],\"scale\":"<<b.scale<<",\"shoulder\":";pair(b.shoulder);o<<",\"arm\":";pair(b.elbow);
    o<<",\"wrist\":";pair(b.wrist);o<<",\"clasp\":";point(o,m.clasp());
    o<<",\"cols\":"<<m.cols<<",\"rows\":"<<m.rows<<",\"points\":[";
    for(unsigned i=0;i<m.nodes.size();i++){
        if(i)o<<',';
        point(o,m.shown.world(m.pos[m.nodes[i]]));
    }
    o<<"]}\n";
}
struct Stats {
    double warp=0.,weft=0.,bias=0.,compression=0.,minArea=10.,maxArea=0.,depth=0.,squared=0.;
    size_t tested=0,probes=0;
    void measure(const Mantle& m){
        for(const auto& edge:m.pattern.links){
            if(edge.type>wear::EdgeKind::Bias)continue;
            const double strain=length(m.pos[edge.a]-m.pos[edge.b])/edge.natural-1.;
            if(edge.type==wear::EdgeKind::Bias){
                bias=std::max(bias,strain);compression=std::min(compression,strain);continue;
            }
            auto& peak=edge.type==wear::EdgeKind::Warp?warp:weft;
            peak=std::max(peak,strain);
            squared+=std::max(0.,strain)*std::max(0.,strain);++tested;
        }
        auto probe=[&](V q,V dir){
            depth=std::max(depth,Mantle::contact(m.shown,q,dir,0.)*m.shown.scale);++probes;
        };
        for(size_t i=0;i<m.pos.size();i++){
            const auto& v=m.pattern.vertices[i];
            assert(std::isfinite(length(m.pos[i]))&&length(m.pos[i])<.7);
            if(!v.mobile)assert(length(m.pos[i]-v.initial)<1.e-10);
            probe(m.pos[i],v.normal);
        }
        for(int p=0;p<4;p++){
            auto xy=[&](int col,int row){
                auto q=m.paper.flat(p,col/double(m.cols-1),m.fraction(row));return V{q.x,q.y,0.};
            };
            for(int r=1;r<m.rows;r++)for(int c=1;c<m.cols;c++){
                auto a=m.pos[m.at(p,c-1,r-1)],b=m.pos[m.at(p,c,r-1)];
                auto h=m.pos[m.at(p,c-1,r)],k=m.pos[m.at(p,c,r)];
                for(V x:{(a+b+h+k)/4.,(a+b+h)/3.,(a+h+k)/3.,(b+h+k)/3.,(a+b+k)/3.})probe(x,Z);
                auto area=[](V l,V m0,V n,V o){
                    return length(cross(m0-l,o-l))+length(cross(o-l,n-l));
                };
                const double ratio=area(a,b,h,k)/area(xy(c-1,r-1),xy(c,r-1),xy(c-1,r),xy(c,r));
                minArea=std::min(minArea,ratio);maxArea=std::max(maxArea,ratio);
            }
        }
    }
    void report(int i)const{
        std::cout<<"frame "<<i<<" warp% "<<100.*warp<<" weft% "<<100.*weft
           <<" grainRMS% "<<100.*std::sqrt(squared/tested)<<" diagonal% "<<100.*bias
           <<" compressed% "<<100.*compression<<" area "<<minArea<<".."<<maxArea
           <<" probes "<<probes<<" penetrationMm "<<1000.*depth<<std::endl;
    }
};
void seams(const Mantle& m){
    assert(m.pattern.anchors==50&&m.pattern.seams==40&&m.pos.size()==636);
    for(int r=0;r<m.rows;r++){
        assert(m.at(1,0,r)==m.at(3,0,r));
        for(int i:{0,2})assert(m.at(i,m.cols-1,r)==m.at(i+1,m.cols-1,r));
        assert((m.at(0,0,r)==m.at(2,0,r))==(r==m.claspRow));
        const auto v=m.fraction(r);
        assert(std::abs(m.rowAt(v)-r)<1.e-10);
        for(int p=0;p<4;p++)for(int c=0;c<m.cols;c++){
            auto q=m.localSample(p,c/double(m.cols-1),v);
            assert(length(q-m.pos[m.at(p,c,r)])<1.e-10);
        }
    }
    for(int j=0;j<=48;j++){
        const double v=j/48.;
        for(int p:{0,2})assert(length(m.sample(p,1.,v)-m.sample(p+1,1.,v))<1.e-10);
        assert(length(m.sample(1,0.,v)-m.sample(3,0.,v))<1.e-10);
    }
    assert(length(m.sample(0,0,m.paper.claspV)-m.sample(2,0,m.paper.claspV))<1.e-10);
    assert(length(m.sample(0,0,1.)-m.sample(2,0,1.))>.022);
}
double maxDifference(const std::vector<V>& a,const std::vector<V>& b){
    assert(a.size()==b.size());
    double worst=0.;
    for(size_t j=0;j<a.size();++j)worst=std::max(worst,length(a[j]-b[j]));
    return worst;
}
void fit(Scene& scene){
    Mantle m;
    const auto body=scene.pose(0.);
    auto paper=Mantle::Cut{};
    double shortSide=0.,longSide=0.;
    for(int k:{-1,1}){
        paper.backLength=.235+k*.02;
        assert(m.cut(paper));seams(m);
        assert(m.advance(body,0.));seams(m);
        for(int i=1;i<=60;i++)assert(m.advance(body,i/60.));
        const double lengthBack=length(m.sample(1,0,1)-m.sample(1,0,0));
        (k<0?shortSide:longSide)=lengthBack;
    }
    std::cout<<"20 mm cut variants, back chord mm "<<shortSide*1000.<<".."<<longSide*1000.<<std::endl;
    assert(longSide-shortSide>.012);
    for(double v:{.218,.32}){
        paper={};paper.claspV=v;
        assert(m.cut(paper)&&m.advance(body,0.));seams(m);
    }
    const auto before=m.pos;
    paper.binding=.03;
    assert(!m.cut(paper)&&maxDifference(before,m.pos)==0.);
    auto broken=body;broken.scale=std::numeric_limits<double>::quiet_NaN();
    assert(!m.advance(broken,1.1));
    assert(!m.advance(body,INFINITY));assert(!m.advance(body,1.1,{NAN,0.,0.}));
    assert(maxDifference(before,m.pos)==0.);
}
void timing(Scene& scene){
    std::vector<V> reference;
    for(int hz:{60,24,30,90,120}){
        Mantle m;auto b=scene.pose(1.);
        for(int i=0;i<=hz;i++){
            const double t=i/double(hz);
            assert(m.advance(b,t,X*(2.*t)));
            auto steps=m.steps;auto prev=m.pos;
            assert(m.advance(b,t,X*(2.*t))&&steps==m.steps&&maxDifference(prev,m.pos)==0.);
        }
        assert(m.steps==61);
        if(reference.empty())reference=m.pos;
        const double delta=maxDifference(reference,m.pos)*b.scale;
        std::cout<<"display "<<hz<<" Hz endpoint mm "<<delta*1000<<std::endl;
        assert(delta<.001);
        assert(m.advance(b,.25)&&m.steps==1&&m.clock==0.);
        auto initial=m.pos;
        assert(m.advance(b,2.)&&m.steps==1&&maxDifference(initial,m.pos)==0.);
        b.neck.x+=2.;b.waist.x+=2.;
        for(int side:{0,1}){
            b.shoulder[side].x+=2.;b.elbow[side].x+=2.;b.wrist[side].x+=2.;
        }
        assert(m.advance(b,2.+Mantle::dt)&&m.steps==1&&maxDifference(initial,m.pos)<1.e-7);
    }
}

void sequence(Scene& scene,std::ostream* log,bool reverse){
    Mantle m,calm;assert(m.cut({}));seams(m);
    Stats total;double elapsed=0.,peak=0.,residual=0.,settled=0.,release=0.,maxStep=0.,mean=0.;
    for(int frame=-120;frame<=240;frame++){
        const double t=frame/60.,wet=reverse?.78:0.;
        auto b=scene.pose(t);
        auto wind=Scene::air(b,t,reverse?-1.:1.);
        const auto now=std::chrono::steady_clock::now();
        assert(m.advance(b,t+2.,wind,wet));
        elapsed+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-now).count();
        if(frame<0)continue;
        if(log)writePose(*log,m,b,frame);
        total.measure(m);
        maxStep=std::max(maxStep,maxDifference(m.pos,m.predicted)*b.scale);
        if(frame==72)calm=m;
        if(frame>72){
            assert(calm.advance(b,t+2.,{},wet));
            const double shift=maxDifference(m.pos,calm.pos)*b.scale;
            peak=std::max(peak,shift);
            if(frame==120){
                int count=0;
                for(unsigned i=0;i<m.pos.size();++i)if(m.pattern.vertices[i].v>.99){
                    mean+=(m.pos[i].x-calm.pos[i].x)*b.scale;++count;
                }
                mean/=count;
            }
            if(frame==147)release=shift;
            if(frame==240)settled=shift;
        }
        if(frame>210){
            for(size_t j=0;j<m.pos.size();++j){
                V motion=(m.pos[j]-m.predicted[j])*b.scale;residual+=dot(motion,motion);
            }
        }
        if(frame%60==0){
            Stats current;current.measure(m);current.report(frame);seams(m);
            std::cout<<"  openMm "<<length(m.sample(2,0,1)-m.sample(0,0,1))*1000<<std::endl;
        }
    }
    const double drift=std::sqrt(residual/(30.*m.pos.size()));
    total.report(-1);
    std::cout<<(reverse?"reverse wet":"dry")<<" NeDO "<<m.neural.accepted<<"/"<<m.neural.trials
        <<" ms/step "<<elapsed/m.steps<<" wind peakMm "<<peak*1000<<" signedHemMm "<<mean*1000
        <<" releaseMm "<<release*1000<<" afterMm "<<settled*1000<<" settledRmsMm "<<drift*1000
        <<" maxStepMm "<<maxStep*1000<<std::endl;
    assert(m.steps==361&&m.neural.accepted>0&&m.neural.energySaved>0.);
    assert(total.depth<1.e-7&&std::max(total.warp,total.weft)<.05&&total.bias<.10);
    assert(total.minArea>.80&&total.maxArea<1.15&&total.compression>-.18);
    assert((reverse?-mean:mean)>.003&&peak>.01&&release>.003&&drift<.00015);
}
}
int main(int argc,char** argv){
    Scene scene("Art");assert(scene.load());
    assert(scene.cast.courierWrist.edge.size()==16);
    std::ofstream log;
    if(argc>1){log.open(argv[1]);assert(log);}
    sequence(scene,argc>1?&log:nullptr,false);
    if(argc>1){log.close();assert(log);}
    sequence(scene,nullptr,true);
    fit(scene);timing(scene);
    std::cout<<"PASS A02 paper lengths, seams, bias, wind, release and clocks\n";
}
