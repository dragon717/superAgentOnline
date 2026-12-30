#include "People/Resident.h"
#include "Play/PlayerLook.h"
#include "Vision/Battle.h"
#include <cassert>
#include <chrono>
#include <iostream>
#include <fstream>

using namespace ain;
using namespace ain::people;

int main(){
    Cast cast;
    auto read=[](const char* name,auto& model){
        std::ifstream src(std::string("Art/People/")+name+".bin",std::ios::binary);
        std::vector<uint8_t> file((std::istreambuf_iterator<char>(src)),{});
        return src && model.load(file.data(),file.size());
    };
    assert(cast.load(read));
    assert(PlayerLook::decode(6).hero==0 && PlayerLook::decode(-1).layer==wear::Layer::Cloth);
    World world;
    for(int side:{0,1}){
        Session s;s.mode=Entry::Field;s.page=Page::Hidden;s.dominant=side;
        Command c;xr::Loadout kit;
        const V eyes{0,0,1.65};
        kit.update(s,c,world,1./90,eyes,Y,false);
        assert(kit.sword.onBack()&&kit.second.onBack()&&kit.sword.side!=kit.second.side);
        Model gear;
        drawWeapon(gear,kit.sword);drawWeapon(gear,kit.second);
        double nearest=10.;
        for(const auto& part:gear.w.parts)for(const auto& triangle:part.tris)
            for(V v:{triangle.a,triangle.b,triangle.c})nearest=std::min(nearest,dot(eyes-v,Y));
        assert(nearest>.16&&nearest<.33);
        std::cout<<"PASS entire stowed meshes behind the eyes, closest plane "<<nearest<<" m\n";
    }
    unsigned poses=0,frames=0;
    for(int who:{0,1}){
        Traveler actor;
        assert(read(who?"Traveler1":"Traveler0",actor)&&int(actor.info.role)==who);
        for(int k=1;k<=61;++k)for(int q=0;q<=60;++q){
            Traveler::SkinFrame frame;
            assert(actor.sample(k,q/60.,{},.32,frame));
            assert(valid(frame.pose.skull)&&valid(frame.pose.chest)&&valid(frame.pose.pelvis));
            assert(std::isfinite(length(frame.pose.eyes)) && length(frame.pose.hip)<4.);
            ++poses;
        }
        for(int dress=0;dress<3;++dress){
            const auto look=PlayerLook::decode(who*3+dress);
            assert(look.hero==who&&int(look.layer)==dress);
            Person model;model.wardrobe.enabled=true;model.wardrobe.kit.layer=look.layer;
            double time=0;
            auto start=std::chrono::steady_clock::now();
            const auto before=frames;
            for(unsigned id:{1,8,10,11,12,53,54,55}){
                time+=.25;
                const int samples=id==12?49:12;
                for(int n=0;n<=samples;++n){
                    const double phase=id==12?(n==samples?.551:n/(samples-1.)):n/double(samples);
                    const V root{.35,-1.,.0};
                    assert(cast.player(model,actor,id,phase,root,.28,time,id==12&&n%2,
                            id==8?Tool::Sword:Tool::Palm,n%2));
                    time+=1./60;
                    assert(!model.parts[Fabric].vertices.empty()&&model.parts[Complexion].vertices.empty());
                    for(const auto& mesh:model.parts)for(auto index:mesh.indices){
                        assert(index<mesh.vertices.size());
                        const auto& v=mesh.vertices[index];
                        assert(length(v.position)<6. && v.position.z>=model.wardrobe.floorZ-1.e-7);
                    }
                    for(int hand=0;hand<2;++hand)
                        assert(length(model.fingers[hand].joints[0]-model.pose.wrist[hand])<.0002);
                    if(id==12){
                        // Both soles are planted throughout this pickup. A
                        // global lift can hide a protruding cuff or fingertip.
                        Traveler::SkinFrame raw;assert(actor.sample(id,phase,root,.28,raw));
                        auto clip=raw.pose;
                        wear::articulate(clip,model.wardrobe.kit);
                        assert(length(model.pose.hip-clip.hip)<.0001);
                        for(int j:{0,1}){
                            assert(length(model.pose.ankle[j]-clip.ankle[j])<.0001);
                            assert(std::abs(length(model.pose.elbow[j]-model.pose.wrist[j])-
                                length(clip.elbow[j]-clip.wrist[j]))<.0001);
                            assert(std::abs(length(model.pose.elbow[j]-model.pose.shoulder[j])-
                                length(clip.elbow[j]-clip.shoulder[j]))<.0001);
                            const auto& foot=raw.bones[17+12*j].r;
                            // Inspect the emitted last and shaft as well as the
                            // ankle transform. Both tiers share a floor plane.
                            Mesh shoe;
                            wear::Tailor maker(shoe,model.pose,model.wardrobe.solver,model.wardrobe.kit,n%2);
                            maker.poseSoles=true;maker.footFrames[j]=foot;maker.floorZ=model.wardrobe.floorZ;
                            maker.boots(j);
                            assert(std::abs(maker.soleHeight[j]-maker.floorZ-.0005)<.0001);
                            unsigned support=0;
                            for(const auto& v:shoe.vertices){
                                assert(v.position.z>=maker.soleHeight[j]-.00001);
                                support+=std::abs(v.position.z-maker.soleHeight[j])<.0001;
                            }
                            assert(support>=6);
                        }
                    }
                    if(id==8){
                        assert(model.prop.held());
                        assert(length(model.prop.center-model.pose.wrist[n%2])<.16);
                    }
                    SwordHarness rig(model.pose,dress);
                    Weapon l,r;l.side=0;r.side=1;
                    auto a=rig.attach(l),b=rig.attach(r);
                    assert(dot(a.center-b.center,rig.back.y)<-.03);
                    assert(dot(a.center-rig.shoulders,rig.back.y)<-.10);
                    ++frames;
                }
            }
            std::cout<<"PASS role="<<who<<" layer="<<dress<<" "<<frames-before<<" live frames, mac CPU mesh + checks "
                    <<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/(frames-before)<<" ms/frame\n";
        }
        Traveler invalid;
        assert(!invalid.load(actor.bytes.data(),actor.bytes.size()));
    }
    std::cout<<"PASS "<<poses<<" samples and "<<frames<<" dressed poses\n";
}
