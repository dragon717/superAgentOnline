#include "Render.h"
#include <iomanip>
#include <iostream>
#include <sstream>
#include <filesystem>
#include <memory>
#include <map>
#include <set>
#include <vector>
#include <cstring>
using namespace ain;
using namespace ain::studio;
using std::string;
#include "ReadModel.h"
namespace fs=std::filesystem;
using Bundle=std::map<string,Geometry>;
static Bundle load(const fs::path& filename){
    cgltf_options opt{};cgltf_data* doc=nullptr;
    ok(cgltf_parse_file(&opt,filename.c_str(),&doc)==cgltf_result_success,"parse");
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> cleanup(doc,cgltf_free);
    ok(cgltf_load_buffers(&opt,doc,filename.c_str())==cgltf_result_success,"buffer");
    ok(cgltf_validate(doc)==cgltf_result_success,"cgltf_validate");
    const bool reference=filename.stem()=="Asuna"||filename.stem()=="Kirito";
    const double s=reference?-1.:1.;
    if(!reference)ok(doc->skins_count==0&&doc->animations_count==0,"grey stage is static");
    Bundle layers;
    for(size_t j=0;j<doc->meshes_count;j++){
        auto& m=doc->meshes[j];string name=m.name;
        auto& g=layers[name.substr(0,name.find('.'))];
        for(size_t z=0;z<m.primitives_count;z++){
            auto& p=m.primitives[z];auto base=unsigned(g.points.size());
            auto pos=attribute(p,cgltf_attribute_type_position),nrm=attribute(p,cgltf_attribute_type_normal);
            auto uv=attribute(p,cgltf_attribute_type_texcoord);
            auto ink=reference?nullptr:attribute(p,cgltf_attribute_type_color);
            ok(pos&&nrm&&p.indices&&pos->count==nrm->count,"channels");
            int coverage=0;
            if(reference&&p.material&&p.material->alpha_mode==cgltf_alpha_mode_mask){
                int part=tag(doc,p.material->extras,"sourcePart"),slot=tag(doc,p.material->extras,"sourceSlot");
                embedded(p.material,part,slot);coverage=(part+1)*100+slot;
            }
            for(size_t k=0;k<pos->count;k++){
                float v[3],n[3],t[2]{};
                ok(cgltf_accessor_read_float(pos,k,v,3)&&cgltf_accessor_read_float(nrm,k,n,3),"decode");
                if(uv)ok(cgltf_accessor_read_float(uv,k,t,2),"UV");
                ok(std::isfinite(v[0]+v[1]+v[2]+n[0]+n[1]+n[2]),"finite");
                float density=1.f;
                if(ink){
                    float rgb[4]{};
                    ok(cgltf_accessor_read_float(ink,k,rgb,4),"study grey");
                    density=rgb[0];
                    if(name.find("Head.Globe")==0)density=-density; // curved cornea preview
                }
                g.points.push_back({float(s*v[0]),float(-s*v[2]),v[1],density,float(s*n[0]),float(-s*n[2]),n[1],0,t[0],1.f-t[1],float(coverage),0});
            }
            for(size_t k=0;k<p.indices->count;k++){
                auto id=cgltf_accessor_read_index(p.indices,k);ok(id<pos->count,"index");
                g.indices.push_back(base+uint32_t(id));
            }
        }
    }
    return layers;
}
static Geometry select(const Bundle& layers,string mask){
    Geometry g;std::istringstream in(mask);string layer;
    while(std::getline(in,layer,'+')){
        auto f=layers.find(layer);
        if(f==layers.end())throw std::runtime_error("missing layer "+layer);
        auto& a=f->second;auto base=unsigned(g.points.size());
        g.points.insert(g.points.end(),a.points.begin(),a.points.end());
        for(auto k:a.indices)g.indices.push_back(k+base);
    }
    return g;
}
// One line per view. - on stdout streams actual rotating camera frames to FFmpeg.
// Coordinates are in millimetres. Positive yaw shows the wearer's right.
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    fs::create_directories("geom");
    auto model=load(argv[1]);std::ifstream input(argv[2]);
    ok(bool(input),"camera list");
    std::unique_ptr<Renderer> gpu;
    int width=0,height=0,samples=0;string active;Geometry g;
    string item;int views=0;
    while(std::getline(input,item)){
        if(item.empty()||item[0]=='#')continue;
        std::istringstream stream(item);
        string name,mask;int w,h,ss,n;double x,y,z,span,yaw,pitch,distance,radius;
        stream>>name>>mask>>w>>h>>ss>>x>>y>>z>>span>>yaw>>pitch>>distance>>radius>>n;
        ok(!stream.fail()&&w>0&&h>0&&n>0,"camera parameters");
        if(active!=mask){g=select(model,mask);active=mask;}
        if(w!=width||h!=height||ss!=samples){
            width=w;height=h;samples=ss;
            gpu.reset();gpu=std::make_unique<Renderer>(w,h,ss,ss==1?2048:3072);
        }
        Camera cam;cam.floor=0;cam.light=-.655;cam.backdrop=radius<0?-.5:.275;
        cam.span=span*.001;cam.radius=std::abs(radius)*.001;
        cam.shadowSpan=std::max(.24,cam.span*std::max(1.,double(w)/h)*.80);
        cam.center={x*.001,y*.001,z*.001};cam.perspective=distance>0;
        Image tile(w,h);
        // '*' reads the evaluated vertices of this exact topology, in layer
        // order. A static camera keeps gaze distinct from the turntable.
        std::vector<float> updates;
        if(name=="*")updates.resize(g.points.size()*6);
        for(int k=0;k<n;++k){
            if(!updates.empty()){
                ok(std::fread(updates.data(),sizeof(float),updates.size(),stdin)==updates.size(),"incomplete expression");
                for(size_t i=0;i<g.points.size();i++){
                    auto& p=g.points[i]; const float* a=updates.data()+6*i;
                    p.x=a[0];p.y=a[1];p.z=a[2];p.nx=a[3];p.ny=a[4];p.nz=a[5];
                }
            }
            double a=(yaw-(name=="*"?0.:360.*k/n))*pi/180.,b=pitch*pi/180.;
            cam.eye=cam.center+V{sin(a)*cos(b),cos(a)*cos(b),sin(b)}*(distance>0?distance*.001:3.0);
            gpu->paint(g,cam,tile);views++;
            if(name=="-"||name=="*")ok(std::fwrite(tile.pixels.data(),1,tile.pixels.size(),stdout)==tile.pixels.size(),"video stream");
            else {ok(n==1,"one shot per name");tile.png(name);}
        }
    }
    std::cerr<<argv[1]<<": "<<views<<" views\n";ok(views>0,"empty shot list");
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
