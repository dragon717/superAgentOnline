#pragma once
#include "People/TownLife.h"
#include <fstream>
#include <string>

// A02's actual resident rig. Replays a reach and a free gust independently
// of the camera or level of detail. Time is relative to the end of warm-up.
namespace courier_test {
using namespace ain;
using namespace ain::people;

constexpr auto role=town::Local::Courier;
struct Scene {
    Cast cast;
    town::ResidentHeads heads;
    Person actor;
    std::string root;
    explicit Scene(std::string art):root(std::move(art)){}
    template<class T> bool read(const char* name,T& model){
        std::ifstream f(root+"/People/"+name+".bin",std::ios::binary);
        std::vector<char> data((std::istreambuf_iterator<char>(f)),{});
        return f && model.load(data.data(),data.size());
    }
    bool load(){
        return read("ResidentHeads",heads)&&cast.load([&](const char* name,auto& model){return read(name,model);});
    }
    const town::FaceBase& face()const{return heads.models[int(role)];}
    BodyPose pose(double t,bool reach=true){
        auto b=cast.clips.sample(Motion::Idle,0.,{},0.,town::height(role),false);
        town::stature(b,role,0.,0.);
        const double lift=reach?smooth((t-.18)/.75):0.;
        town::Life life(cast,actor,face(),role,b,(pi*lift-.72)/(2.*pi*.201),true);
        life.act(Motion::Idle);
        if(lift<1.){
            const auto to=life.offset(.068,.464,-.129);
            const auto from=life.offset(.25,.10,-.469);
            life.reach(1,from+(to-from)*lift,life.front-life.up*.27,
                       -life.rightward+life.up*.51,town::Life::Form::Pinch,1.f);
        }
        return life.b;
    }
    BodyPose resident(double t){
        constexpr double yaw=-2.433;
        const auto motion=Motion::Talk;
        const double cycle=std::fmod((t+2.)*.87+7.*.621,cast.clips.duration(motion));
        auto b=cast.clips.sample(motion,cycle/cast.clips.duration(motion),{},yaw,town::height(role),false);
        town::stature(b,role,yaw,t+2.+.44*7);
        town::Life life(cast,actor,face(),role,b,t+2.+.44*7,true);
        life.act(motion);
        return life.b;
    }
    static V air(const BodyPose& p,double t,double sign=1.){
        const double gain=smooth((t-1.23)/.38)*(1.-smooth((t-2.12)/.33));
        return p.chest.world({4.4*sign,-2.8,.56})*gain;
    }
};
} // namespace courier_test
