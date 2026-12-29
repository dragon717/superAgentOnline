// Identical game inputs and cameras for both garment revisions.
// Use a compatible reference tree with the same rig and material interfaces.
#include "CourierScenario.h"
#include "Colour.h"
#include <cstdio>
#include <cstdlib>
#include <iostream>
using namespace courier_test;
using namespace ain::studio;
namespace {
void upload(Geometry& g,const Mesh& mesh,bool neutral){
    g.clear();
    for(const auto& v:mesh.vertices){
        auto q=v.position,n=v.normal;
        unsigned color=neutral?0xb6aea4:v.color;
        double light=.2126*((color>>16)&255)+.7152*((color>>8)&255)+.0722*(color&255);
        g.points.push_back({float(q.x),float(q.y),float(q.z),float(.063+.944*light/255.),
            float(n.x),float(n.y),float(n.z),neutral?.78f:v.rough,float(v.u),float(v.v),!neutral&&v.surface==SurfaceGroup::Globe?-1.f:0.f,float(color)});
    }
    g.indices=mesh.indices;
}
void garment(Scene& scene,BodyPose b,double t,bool detail,bool isolate,portrait::State& hair){
    auto& actor=scene.actor;actor.clear();
    auto& mesh=actor.parts[Fabric];actor.hairFrame.wind=Scene::air(b,t);
    town::Costume clothing(mesh,b,role,t+2.,detail);
    if(isolate){
        if(!actor.mantle.advance(b,t+2.,actor.hairFrame.wind))throw std::runtime_error("mantle unavailable");
        town::CourierDress(clothing.cut,actor.mantle).make();
    }else clothing.make(&actor.mantle,actor.hairFrame.wind,0.,&scene.face());
    if(isolate)return;
    town::Life life(scene.cast,actor,scene.face(),role,b,t+2.,detail);
    life.forms[0]=town::Life::Form::Staff;life.bend[0]=.68f;
    life.forms[1]=town::Life::Form::Pinch;life.bend[1]=1.f;
    life.hands();
    scene.face().apply(mesh,role,b,t+2.,.53+.47*smooth((t-.18)/.75),b.eyes+Y,0.,&hair,detail);
    town::coiffure(mesh,scene.face(),b,t+2.,detail,&hair,actor.hairFrame,&actor.mantle);
    life.post();
}
Camera shot(const std::string& view,const BodyPose& b,double t,bool isolate){
    Camera c;
    c.center=b.neck+b.chest.world({0.,.055,-.053});
    c.span=1.01;c.floor=0;
    double spin=.0,alt=.04;
    if(view=="reach"){spin=.81;alt=.095;c.center=c.center+b.chest.y*.06;}
    if(view=="profile"){spin=1.570796;c.center=c.center+b.chest.y*.13;}
    if(view=="rear"){spin=pi+.58;alt=.15;}
    if(view=="back")spin=pi;
    if(view=="turn"){
        spin=t*.5*pi;alt=.115;
        const double side=std::sin(spin);
        c.center=c.center+b.chest.y*(.125*side*side);
    }
    if(view=="hem"){spin=pi-.62;alt=.32;c.span=.56;c.center=b.neck+b.chest.world({0,-.04,-.063});}
    if(view=="above"){spin=-.61;alt=.60;c.span=.59;c.center=b.neck+b.chest.world({0,.08,.070});}
    if(view=="across"){spin=.42;alt=.10;c.span=.92;c.center=b.neck+b.chest.world({0,.076,-.031});}
    if(view=="detail"){spin=.38;alt=.08;c.span=.53;c.center=b.neck+b.chest.world({0,.09,-.024});}
    if(isolate){c.span=.645;c.center=b.neck+b.chest.world({0.,.003,-.029});alt=.19;}
    c.eye=c.center+b.chest.world({2.*std::sin(spin),2.*std::cos(spin),alt*2.});
    c.shadowSpan=c.span*1.4;c.light=-.63;c.radius=.035*c.span;
    return c;
}
}
int main(int argc,char** argv)try{
    if(argc<5||!std::getenv("SAO_ART"))throw std::runtime_error("CourierProof view frame width label [png]");
    const std::string view=argv[1],label=argv[4];
    if(view!="front"&&view!="reach"&&view!="rear"&&view!="profile"&&view!="turn"&&
       view!="across"&&view!="back"&&view!="above"&&view!="detail"&&view!="hem")
        throw std::runtime_error("unknown camera");
    const int end=std::atoi(argv[2]),w=std::atoi(argv[3]),h=w*9/8;
    const bool still=argc>5,detail=!std::getenv("A02_FAR"),sole=std::getenv("A02_ONLY"),grey=std::getenv("A02_CLAY");
    Scene scene(std::getenv("SAO_ART"));if(!scene.load())throw std::runtime_error("Art/People unavailable");
    portrait::State hair;hair.hairstyle(portrait::Soft);hair.set(portrait::Wind,0);
    Geometry g;Workshop stage(w,h,2,2048);Plate image(w,h);
    for(int i=-120;i<=end;i++){
        double t=i/60.;
        auto pose=scene.pose(t);
        garment(scene,pose,t,detail,sole,hair);
        if(i<0||(still&&i!=end))continue;
        const auto& mesh=scene.actor.parts[Fabric];
        upload(g,mesh,grey);
        stage.paint(g,shot(view,pose,t,sole),image);
        if(!label.empty()){
            image.type(label,w*.046,w*.061,w*.026,0xf6eedc,.5,false,true);
            std::string state=i<11?"静置":i<74?"递信":i<147?"横风":"停风后";
            image.type("A02    /    "+state,w*.046,w*.099,w*.020,0xc1cfda,.65);
        }
        if(still){
            std::cerr<<view<<"    "<<i<<"    "<<mesh.indices.size()/3<<" triangles\n";
            image.png(argv[5]);
        }else if(std::fwrite(image.pixels.data(),1,image.pixels.size(),stdout)!=image.pixels.size())return 2;
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
