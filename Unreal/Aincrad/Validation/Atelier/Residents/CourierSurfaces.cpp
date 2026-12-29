// Independent intersection test for drawn triangles. Unlike the runtime
// capsules, this uses both sides of the actual garment and posed sleeve mesh.
#include "CourierScenario.h"
#include <cassert>
#include <cstdlib>
#include <cstdio>
using namespace courier_test;
namespace {
struct ViewFrame {
    const BodyPose& body;
    V local(V q)const{return body.chest.local(q-body.neck)/body.scale;}
};
struct Triangle {
    V p[3],lo,hi;
    int source,stamp=-1;
    Triangle(const Mesh& m,size_t start,const ViewFrame& frame,int id):source(id){
        for(int k=0;k<3;k++)p[k]=frame.local(m.vertices[m.indices[start+k]].position);
        lo=hi=p[0];
        for(V v:p){
            lo={std::min(lo.x,v.x),std::min(lo.y,v.y),std::min(lo.z,v.z)};
            hi={std::max(hi.x,v.x),std::max(hi.y,v.y),std::max(hi.z,v.z)};
        }
    }
    bool crosses(V a,V b,V& hit)const{
        V ab=b-a,edge=p[1]-p[0],next=p[2]-p[0],side=cross(ab,next);
        const double det=dot(side,edge);
        if(std::abs(det)<1.e-15)return false;
        V rel=a-p[0];
        double u=dot(rel,side)/det;
        if(u<0.||u>1.)return false;
        V across=cross(rel,edge);
        double v=dot(across,ab)/det;
        if(v<0.||u+v>1.)return false;
        double t=dot(next,across)/det;
        if(t<=1.e-7 || t>=1.-1.e-7)return false;
        hit=a+ab*t;return true;
    }
    bool test(const Triangle& other,V& hit)const{
        if(hi.x<other.lo.x||hi.y<other.lo.y||hi.z<other.lo.z||
           lo.x>other.hi.x||lo.y>other.hi.y||lo.z>other.hi.z)return false;
        for(int k=0;k<3;k++)if(crosses(other.p[k],other.p[(k+1)%3],hit)||
                                     other.crosses(p[k],p[(k+1)%3],hit))return true;
        return false;
    }
};
enum Body {Sleeve,Neck,Shirt,Hands,Head,Hair,Letter,Parts};
const char* const names[]={"sleeve","neck","shirt","hand","head","hair","letter"};
struct Check {
    static constexpr int n=24;
    std::vector<std::vector<int>> grid=std::vector<std::vector<int>>(n*n*n);
    std::vector<Triangle> cape;
    unsigned counts[Parts]{},frames[Parts]{};
    int stamp=0;
    template<class F>void cells(const Triangle& face,F call){
        auto bin=[](double val){return int(std::floor(val/.027))+n/2;};
        for(int x=std::max(0,bin(face.lo.x));x<=std::min(n-1,bin(face.hi.x));++x)
        for(int y=std::max(0,bin(face.lo.y));y<=std::min(n-1,bin(face.hi.y));++y)
        for(int z=std::max(0,bin(face.lo.z));z<=std::min(n-1,bin(face.hi.z));++z)
            call(grid[(x*n+y)*n+z]);
    }
    void start(){
        for(auto& cell:grid)cell.clear();
        cape.clear();stamp=0;
    }
    void panel(const Mesh& mesh,size_t offset,size_t size,const ViewFrame& frame,int id){
        for(size_t j=offset;j<offset+size;j+=3){
            cape.emplace_back(mesh,j,frame,id);
            cells(cape.back(),[&](auto& cell){cell.push_back(int(cape.size()-1));});
        }
    }
    void query(const Mesh& mesh,size_t startIndex,const ViewFrame& f,Body source,int phase){
        unsigned before=counts[source];
        for(size_t j=startIndex;j<mesh.indices.size();j+=3){
            Triangle face(mesh,j,f,source);
            if(face.hi.z<-.32||face.lo.z>.16)continue;
            ++stamp;
            cells(face,[&](auto& cell){
                for(int index:cell){
                    auto& panel=cape[index];
                    if(panel.stamp==stamp)continue;
                    panel.stamp=stamp;
                    V hit;
                    if(!panel.test(face,hit))continue;
                    if(counts[source]<4||(before==counts[source] && phase%15==0))
                        std::printf("f%03d %s vs P%d at %.2f %.2f %.2f mm\n",phase,names[source],
                            panel.source,hit.x*1000.,hit.y*1000.,hit.z*1000.);
                    counts[source]++;
                }
            });
        }
        if(before!=counts[source])frames[source]++;
    }
};
}
int main(int argc,char** argv){
    const int stride=argc>1?std::max(1,std::atoi(argv[1])):1;
    const std::string motion=argc>2?argv[2]:"reach";
    const bool live=motion=="resident",reverse=motion=="reverse";
    if(!live&&!reverse&&motion!="reach")return 2;
    const bool detail=!std::getenv("A02_FAR");
    Scene scene("Art");assert(scene.load());auto& actor=scene.actor;
    portrait::State hair;hair.hairstyle(portrait::Soft);hair.set(portrait::Wind,0);
    if(std::getenv("A02_STATIC_HAIR"))hair.hairstyle(portrait::Original);
    Mesh cloth;Check check;
    const int hz=argc>3?std::atoi(argv[3]):60;
    if(hz<12 || hz>240)return 2;
    int samples=0,clipped=0;
    for(int i=live?0:-2*hz;i<=(live?6:4)*hz;i++){
        double t=i/double(hz);
        auto b=live?scene.resident(t):scene.pose(t);
        actor.clear();
        auto& mesh=actor.parts[Fabric];
        actor.hairFrame.wind=Scene::air(b,t,reverse?-1.:1.);
        actor.hairFrame.rain=reverse?.78:0.;
        const ViewFrame f{b};
        auto& m=actor.mantle;
        assert(m.advance(b,t+2.,actor.hairFrame.wind,actor.hairFrame.rain));
        auto comb=[&]{
            town::coiffure(mesh,scene.face(),b,t+2.,detail,&hair,actor.hairFrame,&m);
        };
        if(i<0 || i%stride){comb();continue;}
        ++samples;
        cloth.clear();check.start();
        town::Costume dress(mesh,b,role,t+2.,detail),shell(cloth,b,role,t+2.,detail);
        town::CourierDress skin(shell.cut,m);
        for(int panel=0;panel<4;panel++){
            size_t begin=cloth.indices.size();
            skin.panel(panel);
            check.panel(cloth,begin,cloth.indices.size()-begin,f,panel);
        }
        const a02::Brooch shape(m.paper);
        for(int panel=0;panel<4;panel++){
            const auto start=cloth.indices.size();
            skin.collar(panel,shape);
            check.panel(cloth,start,cloth.indices.size()-start,f,panel+4);
        }
        const auto mount=cloth.indices.size();skin.clasp(shape);
        check.panel(cloth,mount,cloth.indices.size()-mount,f,8);
        const auto hits=[&]{return check.frames[Sleeve]+check.frames[Body::Hands]+check.frames[Body::Hair];};
        const int before=int(hits());
        auto inspect=[&](Body source,auto draw){
            size_t offset=mesh.indices.size();draw();
            check.query(mesh,offset,f,source,i);
        };
        town::Life life(scene.cast,actor,scene.face(),role,b,t+2.,detail);
        life.forms[0]=town::Life::Form::Staff;life.bend[0]=.68f;
        life.forms[1]=town::Life::Form::Pinch;life.bend[1]=1.f;
        inspect(Sleeve,[&]{dress.cut.dress();});
        inspect(Neck,[&]{dress.neck(&scene.face());});
        inspect(Shirt,[&]{dress.garment();});
        inspect(Body::Hands,[&]{life.hands();});
        inspect(Head,[&]{scene.face().apply(mesh,role,b,t+2.,.53+.47*smooth((t-.18)/.75),b.eyes+Y,0.,&hair,detail);});
        inspect(Body::Hair,comb);
        inspect(Letter,[&]{life.post();});
        if(int(hits())!=before)++clipped;
    }
    std::printf("%s %d frames, %zu garment triangles (%s)\n",motion.c_str(),samples,check.cape.size(),detail?"near":"far");
    std::printf("%d Hz upper sleeve, hand or hair contact in %d/%d frames\n",hz,clipped,samples);
    bool clear=true;
    for(int i=0;i<Parts;i++){
        std::printf("%s %u crossing pairs in %u frames\n",names[i],check.counts[i],check.frames[i]);
        if(check.counts[i])clear=false;
    }
    const bool measuring=argc==5&&std::string(argv[4])=="--measure-only";
    if(measuring&&!clear)std::printf("BASELINE only, crossings detected\n");
    return clear||measuring?0:1;
}
