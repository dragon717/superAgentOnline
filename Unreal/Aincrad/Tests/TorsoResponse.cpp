#include "People/FirstPerson.h"
#include "SupportHand.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace ain;
using namespace ain::play;
using namespace ain::people;
// Closest point on a finite triangle, including its edges and interior.
static double distanceSquared(V p,V a,V b,V c){
    V x=b-a,y=c-a,d=p-a;
    double xx=dot(x,x),xy=dot(x,y),yy=dot(y,y),dx=dot(d,x),dy=dot(d,y);
    double det=xx*yy-xy*xy;
    if(det>1.e-20){
        double u=(dx*yy-dy*xy)/det,v=(dy*xx-dx*xy)/det;
        if(u>=0&&v>=0&&u+v<=1){
            V normal=d-x*u-y*v;
            return dot(normal,normal);
        }
    }
    auto edge=[p](V start,V end){
        V r=end-start,delta=p-start;
        V gap=delta-r*std::clamp(dot(delta,r)/std::max(1.e-20,dot(r,r)),0.,1.);
        return dot(gap,gap);
    };
    return std::min({edge(a,b),edge(b,c),edge(c,a)});
}
static double rebound(float support,float damping){
    thorax::Body b;b.settings.support=support;b.settings.damping=damping;
    double peak=0;
    for(int i=0;i<360;++i){
        b.advance(1.f/120,{0,0,i<10?4200.f:i<20?-4200.f:0.f});
        peak=std::max(peak,double(std::abs(b.offset(1).z)));
    }
    assert(length(TorsoResponse::metres(b.offset(1)))<.0001);
    b.advance(.8f,{7,0,0});assert(b.offset(1).norm2()==0);
    return peak;
}
int main(){
    assert(rebound(.95f,.34f)<rebound(.2f,.34f));
    assert(rebound(.28f,.95f)<rebound(.28f,.3f));
    auto read=[](const char* name,auto& asset){
        std::ifstream f(std::string("Art/People/")+name+".bin",std::ios::binary);
        std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)),{});
        return f&&asset.load(d.data(),d.size());
    };
    Cast cast;assert(cast.load(read));
    unsigned frames=0,touches=0;
    double worst=0.,eyeClearance=1e6;
    for(int role:{0,1}){
        Traveler actor;assert(read(role?"Traveler1":"Traveler0",actor));
        for(int hz:{30,60,90,120})for(int hand:{0,1}){
            FirstPerson view;
            Session s;s.mode=Entry::Field;s.page=Page::Hidden;
            s.kept.fruit.stowed=true;
            std::array<Finger,2> tracking{};
            assert(view.pose(cast,actor,s,.16,tracking,true));
            double peak=0,pressure=0,contactPlane=0,penetration=0.,unresolved=0.;
            const auto surface=TorsoResponse::landmark(view.player.pose);
            // Locate first contact with each fitted side independently. The
            // two underlying garments do not have a symmetric front surface.
            for(const auto& v:view.player.parts[Fabric].vertices){
                V q=view.player.pose.chest.local(v.position-surface);
                double r2=.027*.027-std::pow(q.x-(hand?.055:-.055),2)-std::pow(q.z-.00214,2);
                if(r2>0.)contactPlane=std::max(contactPlane,q.y+std::sqrt(r2));
            }
            assert(contactPlane>.085&&contactPlane<.225);
            const auto baseline=view.local(s.head());
            assert(length(baseline-view.player.pose.eyes)<1.e-6);
            for(int frame=1;frame<=hz*2;++frame){
                double now=double(frame)/hz;s.elapsed=s.sim.now=now;
                s.headOffset.z=now<.5?.021*(1-std::cos(now*4*pi)):0.;
                V tracked{};
                if(now>.72&&now<1.48){
                    const auto& pose=view.player.pose;
                    V centre=TorsoResponse::landmark(pose);
                    double gap=contactPlane+.058-.071*std::sin((now-.72)*pi/.76);
                    auto wrist=centre+pose.chest.world({hand?.055:-.055,gap,-.046});
                    auto sample=handtest::pose(hand,{},handtest::Grip::Open,wrist,{Y,Z,X}).finger();
                    for(auto& q:sample.joints)q=view.world(q);
                    tracking[hand]=sample;tracked=sample.joints[0];
                }else tracking={};
                auto eye=s.head();
                assert(view.pose(cast,actor,s,.16,tracking));
                assert(length(s.head()-eye)==0);
                assert(length(view.world(view.player.pose.eyes)-eye)<1.e-6);
                if(tracking[hand].valid){
                    if(view.handsChanged)assert(view.bodyChanged);
                    assert(view.hands[hand]);
                    assert(length(view.world(view.player.fingers[hand].joints[0])-tracked)<1.e-6);
                }
                if(now>1.5)assert(!view.hands[hand]&&view.torso.surfaceMm==0);
                peak=std::max(peak,view.torso.excursionMm);
                pressure=std::max(pressure,view.torso.surfaceMm);
                if(view.bodyChanged){
                    const auto& mesh=view.player.parts[Fabric];
                    auto& posed=view.player.pose;
                    auto anchor=TorsoResponse::landmark(posed);
                    auto probes=TorsoResponse::collect(posed,{view.player.fingers[0],view.player.fingers[1]});
                    unresolved=std::max(unresolved,view.torso.unresolvedMm);
                    for(size_t k=0;k+2<mesh.indices.size();k+=3){
                        V a=mesh.vertices[mesh.indices[k]].position;

                        V b=mesh.vertices[mesh.indices[k+1]].position,c=mesh.vertices[mesh.indices[k+2]].position;
                        double highest=std::max({a.z,b.z,c.z});
                        if(highest<anchor.z-.20)continue;
                        for(int j=0;j<probes.count;++j){
                            auto sample=probes.samples[j];
                            auto centre=anchor+posed.chest.world(TorsoResponse::metres(sample.centre));
                            double r=sample.radius*.001;
                            if(std::min({a.x,b.x,c.x})>centre.x+r||std::max({a.x,b.x,c.x})<centre.x-r||
                               std::min({a.z,b.z,c.z})>centre.z+r||std::max({a.z,b.z,c.z})<centre.z-r||
                               std::max({a.y,b.y,c.y})<centre.y-r)continue;
                            double hit=sample.radius-1000*std::sqrt(distanceSquared(centre,a,b,c));
                            penetration=std::max(penetration,hit);worst=std::max(worst,hit);
                        }
                        if(highest<view.local(eye).z-.24)continue;
                        for(double side:{-.037,.037}){
                            V q=view.local(eye)+X*(side/view.size);
                            eyeClearance=std::min(eyeClearance,view.size*std::sqrt(distanceSquared(q,a,b,c)));
                        }
                    }
                }
                ++frames;
            }
            std::cerr<<role<<" "<<hz<<" "<<hand<<" first contact="<<contactPlane<<" peak="<<peak<<" press="<<pressure<<" residual="<<unresolved<<" penetration="<<penetration<<"\n";
            assert(peak>.35&&pressure>1&&penetration<.05&&unresolved<.05);++touches;
            unsigned steps=view.torso.steps;
            assert(view.pose(cast,actor,s,.16,tracking));
            assert(view.torso.steps==steps);
            s.clothing.layer=wear::Layer::Plate;s.sim.now+=.016;s.elapsed+=.016;
            assert(view.pose(cast,actor,s,.16,tracking));
            assert(view.torso.excursionMm==0);
            s.clothing.layer=wear::Layer::Cloth;
            // A hand approaches then leaves within the normal 33 ms
            // wardrobe interval without losing tracking. No stale dent.
            s.elapsed+=.3;s.sim.now+=.3;
            assert(view.pose(cast,actor,s,.16,tracking));
            const auto& pose=view.player.pose;
            auto handPose=handtest::pose(hand,{},handtest::Grip::Open,
                TorsoResponse::landmark(pose)+pose.chest.world({hand?.055:-.055,contactPlane-.013,-.046}),{Y,Z,X}).finger();
            for(auto& joint:handPose.joints)joint=view.world(joint);
            tracking[hand]=handPose;
            assert(view.pose(cast,actor,s,.16,tracking)&&view.torso.surfaceMm>1.);
            for(auto& joint:tracking[hand].joints)joint=joint+Y*.165;
            assert(view.pose(cast,actor,s,.16,tracking)&&view.bodyChanged&&view.torso.surfaceMm==0.);
            tracking={};
            s.elapsed=s.sim.now=.3;
            assert(view.pose(cast,actor,s,.16,tracking)&&view.torso.steps==0);
            view.reset();assert(view.torso.stamp<0);
        }
    }
    assert(eyeClearance>.035&&worst<.05);
    std::cout<<"PASS "<<frames<<" simulation frames, "<<touches<<" contact/loss sequences, 2 fitted bodies, four update rates, minimum eye-to-facet mm="<<eyeClearance*1000<<", maximum probe penetration mm="<<worst<<"\n";
}
