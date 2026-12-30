// Generate the fitted T-poses in the existing character room. Frozen assets
// supply the head, hand rig, body lining, expressions and skeletal landmarks.
// The AF cut and the live cloth code supply the outer layers in both tiers.
#include "People/Resident.h"
#include "Play/PlayerLook.h"
#include <fstream>
#include <cassert>
#include <string>
using namespace ain;
using namespace ain::play;
using namespace ain::people;
struct Output {
    std::ofstream file;
    explicit Output(const std::string& name):file(name+".afplate",std::ios::binary){
        assert(file.good());
        file.write("AFP1",4);
    }
    void write(uint32_t count){file.write(reinterpret_cast<const char*>(&count),4);}
    void surface(const Mesh& m,const std::string& name){
        if(m.indices.empty())return;
        write(uint32_t(name.size()));file.write(name.data(),std::streamsize(name.size()));
        write(uint32_t(m.vertices.size()));write(uint32_t(m.indices.size()));
        for(const auto& v:m.vertices){
            V p=v.position,n=v.normal;
            float row[]={float(p.x),float(p.y),float(p.z),float(n.x),float(n.y),float(n.z)};
            file.write(reinterpret_cast<const char*>(row),sizeof(row));write(v.color);
        }
        file.write(reinterpret_cast<const char*>(m.indices.data()),std::streamsize(4*m.indices.size()));
        assert(file.good());
    }
};
template<class T>static bool read(const std::string& folder,const std::string& name,T& data){
    std::ifstream in(folder+"/"+name+".bin",std::ios::binary);
    assert(in.good());
    std::vector<char> buf((std::istreambuf_iterator<char>(in)),{});
    return data.load(buf.data(),buf.size());
}
static BodyPose rest(const Traveler::Rest& r){
    BodyPose p{};
    auto v=Traveler::vec;
    p.hip=v(r.hip);p.waist=v(r.waist);p.ribs=v(r.ribs);p.neck=v(r.nape);p.head=v(r.head);p.eyes=v(r.eyes);
    p.crown=p.head+Z*.142;p.scale=r.scale;
    for(int i:{0,1}){
        const auto& l=r.limb[i];
        p.shoulder[i]=v(l.shoulder);p.elbow[i]=v(l.elbow);p.wrist[i]=v(l.wrist);
        p.thigh[i]=v(l.hip);p.knee[i]=v(l.knee);p.ankle[i]=v(l.ankle);p.toe[i]=p.ankle[i]+Y*.096;
        p.fingers[i]=i?X:-X;p.palm[i]=-Z;
    }
    return p;
}
static void separate(const Traveler& hero,const Mesh& m,Output& out){
    const std::array<std::string,4> names={"Body","Head","Hair.Main","Head.Globe"};
    assert(hero.points.size()==m.vertices.size());
    for(unsigned k=0;k<4;++k){
        Mesh section;
        std::vector<int> keys(hero.points.size(),-1);
        for(unsigned i=0;i<m.indices.size();i+=3){
            if(hero.points[m.indices[i]].part!=k)continue;
            for(unsigned j=i;j<i+3;++j){
                int v=m.indices[j];
                if(keys[v]<0)keys[v]=section.add(m.vertices[v]);
                section.indices.push_back(keys[v]);
            }
        }
        out.surface(section,names[k]);
    }
}
int main(int argc,char** argv){
    assert(argc==3);
    const std::string folder=argv[1],directory=argv[2];
    Cast cast;
    assert(cast.load([&](const char* name,auto& asset){return read(folder,name,asset);}));
    for(int role:{0,1}){
        Traveler hero;
        assert(read(folder,role?"Traveler1":"Traveler0",hero));
        Traveler::SkinFrame zero{};
        zero.pose=rest(hero.info.rest);
        for(bool fine:{true,false}){
            constexpr int layer=0;
            auto pick=PlayerLook::decode(3*role+layer);
            Person body;
            body.wardrobe.enabled=true;body.wardrobe.kit.layer=pick.layer;
            Basis soles[2];auto& pose=zero.pose;
            for(int i=0;i<=30;++i){
                body.clear();
                assert(body.wardrobe.place(body.parts[Fabric],pose,role,i/60.,fine,soles));
            }
            std::string path=directory+"/P0"+std::to_string(role+1)+(fine?"":"-view");
            Output stream(path);
            Mesh face;
            hero.draw(face,zero,pose,0.,layer,nullptr);
            separate(hero,face,stream);
            stream.surface(body.parts[Fabric],"Outfit.Field");
            cast.hands(body,pose,Tool::Palm,1,0.,0.,role,playerBlade(role),true);
            auto& hands=body.parts[Hands];
            for(auto& v:hands.vertices)v.color=role==1?0xe8c7b0:0xd5b39d;
            stream.surface(hands,"Hands");
        }
    }
}
