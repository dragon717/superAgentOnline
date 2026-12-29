#include "Wayfinder.h"
#include "../../../Source/Aincrad/Play/AF/WingMotion.h"
#include "af/Render.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <chrono>
namespace {
using namespace af;
struct Point { V3 p,n; uint8_t red,green,blue,glow; uint32_t joint; };
static_assert(sizeof(Point)==32);
bool emit(std::ofstream& stream,wayfinder::Card card,float scale,std::string name,const std::string& destination){
    auto recipe=wayfinder::sculpture(card);
    if(scale!=1.f)recipe.tessellate(scale);
    Jobs jobs(3);
    Geometry data;
    auto start=std::chrono::steady_clock::now();
    if(!data.build(recipe,jobs)){std::fprintf(stderr,"Invalid AF recipe %s\n",name.c_str());return false;}
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    auto& m=data.mesh;
    auto topo=audit(m);
    constexpr unsigned palette[]={0xeee1ca,0xdac8ae,0xe7d6c3,0xd7a04e,0xffe7aa,0x40ebff,0x155067,0x90775e,0xc8ad8a,0xf5ead7};
    std::vector<Point> points(m.size());
    float floor=*std::min_element(m.z.begin(),m.z.end());
    float extent=*std::max_element(m.z.begin(),m.z.end())-floor;
    const float factor=card.height/extent;
    m.finish.resize(m.size());
    for(size_t i=0;i<m.size();++i){
        uint8_t part=m.material[i];
        if(part>=16){points[i].joint=part-15;part=wayfinder::Feather;}
        if(part>=std::size(palette))return false;
        unsigned v=palette[part];
        Point& p=points[i];p.p=(m.pos(i)-V3{0,0,floor})*factor;p.n=m.normal(i);
        p.red=v>>16;p.green=v>>8;p.blue=v;
        p.glow=part==wayfinder::Azure?118:part==wayfinder::Glint?42:0;
        m.material[i]=part==wayfinder::Gold?9:part==wayfinder::Azure?22:27;
        m.finish[i]={p.red,p.green,p.blue,175};
    }
    uint32_t header[]={uint32_t(points.size()),uint32_t(m.indices.size()),uint32_t(card.vanes)};
    V3 anchor=(card.attachment().socket-V3{0,0,floor})*factor;
    stream.write((char*)header,sizeof(header));
    stream.write((char*)&anchor,sizeof(anchor));
    stream.write((char*)points.data(),points.size()*sizeof(Point));
    stream.write((char*)m.indices.data(),m.indices.size()*sizeof(uint32_t));
    std::printf("%s parts=%zu vertices=%zu triangles=%zu E=%d closed=%d invalid=%u degenerate=%u boundary=%u bowties=%u nonmanifold=%u reversed=%u build=%.2fms\n",name.c_str(),
        recipe.parts.size(),m.size(),m.faces(),topo.euler,int(topo.closed()),topo.invalid,topo.degenerate,topo.boundary,topo.bowties,topo.nonManifold,topo.reversed,ms);
    if(!destination.empty()){
        for(int angle:{0,45,-90,180}){
            if(!writeBytes(destination+"/"+name+"-"+std::to_string(angle)+".png",renderPNG(m,900,float(angle),false)))return false;
        }
        auto unfolded=m;
        for(size_t i=0;i<m.size();++i)if(points[i].joint){
            int k=int(points[i].joint)-1;
            float side=k>=card.vanes?1.f:-1.f;
            float angle=side*ain::afedit::WingMotion::angle(k%card.vanes,card.vanes,1.);
            auto pivot=card.attachment().socket;pivot.x*=side;
            auto turn=[&](V3 q){return V3{q.x*std::cos(angle)-q.z*std::sin(angle),q.y,q.z*std::cos(angle)+q.x*std::sin(angle)};};
            auto pos=turn(m.pos(i)-pivot)+pivot,normal=turn(m.normal(i));
            unfolded.x[i]=pos.x;unfolded.z[i]=pos.z;unfolded.nx[i]=normal.x;unfolded.nz[i]=normal.z;
        }
        if(!audit(unfolded).closed())return false;
        if(!writeBytes(destination+"/"+name+"-spread.png",renderPNG(unfolded,1152,0,false)))return false;
    }
    return topo.closed() && stream.good();
}
}
int main(int argc,char** argv){
    if(argc<2 || argc>3)return 2;
    std::string folder;
    if(argc==3){folder=argv[2];std::filesystem::create_directories(folder);}
    std::ofstream file(argv[1],std::ios::binary);
    file.write("AFW2",4);
    wayfinder::Card primary;
    bool good=emit(file,primary,1,"wayfinder",folder);
    good=emit(file,primary,.52f,"distance",folder)&&good;
    if(argc==3){
        std::ofstream test(folder+"/independent.bin",std::ios::binary);
        good=emit(test,wayfinder::Card{7.5f,1.08f,.88f,1.24f,.78f,.86f,7,26},1,"independent",folder)&&good;
    }
    return good?0:1;
}
