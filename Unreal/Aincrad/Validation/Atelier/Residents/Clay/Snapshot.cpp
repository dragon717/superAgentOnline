// Re-open the saved fitting recipe and runtime path side by side. Neither one
// writes into Content or into an editor project that the author has open.
#include "GreyGroom.h"
#include "Bind.h"
#include "People/TownLife.h"
#include <iomanip>
using namespace study;
namespace town=ain::people::town;
struct Output {
    std::ofstream out;
    Output(Path path):out(path,std::ios::binary){if(!out)throw std::runtime_error(path.string());}
    void scalar(double f){float a=float(f);out.write((const char*)&a,4);}
    void index(size_t i){uint32_t a=i;out.write((const char*)&a,4);}
    void vector3(V p){scalar(p.x);scalar(p.y);scalar(p.z);}
    void geometry(const Geometry& g){
        index(g.points.size());index(g.indices.size()/3);
        out.write((const char*)g.points.data(),g.points.size()*sizeof(Geometry::Point));
        out.write((const char*)g.indices.data(),g.indices.size()*sizeof(I));
    }
    void part(const study::Part& m){
        index(m.points.size());index(m.faces.size());
        for(auto& p:m.points){
            vector3(p.position);vector3(p.normal);
            for(unsigned j=0;j<4;++j)index(j<p.weights.size()?p.weights[j].joint:0);
            for(unsigned j=0;j<4;++j)scalar(j<p.weights.size()?p.weights[j].weight:0.);
        }
        for(auto f:m.faces){index(f.material);index(f.a);index(f.b);index(f.c);}
    }
};
static void joints(Path file, const study::Part& m){
    std::ofstream stream(file);
    for(auto& b:m.skeleton){
        stream<<std::setprecision(12)<<b.name<<' '<<b.parent<<' '<<b.position.x<<' '<<b.position.y<<' '<<b.position.z;
        for(auto x:b.orientation)stream<<' '<<x;
        stream<<'\n';
    }
}
int main(int argc,char** argv)try{
    if(argc!=4)return 2;
    const Path output=argv[2],library=argv[3];
    Cast cast;
    auto read=[&](const char* name,auto& asset){
        std::ifstream f(library/(string(name)+".bin"),std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(f)),{});
        return f&&asset.load(bytes.data(),bytes.size());
    };
    ensure(cast.load(read),"runtime inputs");
    for(int i=0;i<8;++i){
        string code=neutral::cast[i].code;
        auto dir=output/code;
        std::filesystem::create_directories(dir);
        Paired a;a.blendSources(argv[1],i);a.refine();bindNeutral(a);
        joints(dir/"body.bind",a.body);joints(dir/"head.bind",a.head);
        Output snap(dir/"fit.dat");snap.vector3(a.center);snap.part(a.head);snap.part(a.body);
        Geometry trim,hair;Linework(trim,a).brows();
        Groom locks(hair,a);locks.make();
        snap.geometry(trim);snap.geometry(hair);
        town::ResidentHeads heads;
        ensure(read("ResidentHeads",heads),"town faces");
        const auto& face=heads.models[i];
        const auto id=town::Local(i);Person person;
        // Exactly the close-range production performer. Fixed yaw and sample for inspection.
        town::perform(cast,person,face,id,{},0.,.41*cast.clips.duration(Motion::Idle),
                      1.43+.367*(i%4),Motion::Idle,{0,2.1,1.60},true);
        Geometry runtime;for(const auto& mesh:person.parts)runtime.append(mesh);
        snap.geometry(runtime);
        std::cout<<code<<" "<<a.center.x<<" "<<a.center.y<<" "<<a.center.z
                 <<" "<<a.body.pivot("upperarm_r").x<<" "<<runtime.indices.size()/3<<"\n";
        ensure(bool(snap.out),"write failed");
    }
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
