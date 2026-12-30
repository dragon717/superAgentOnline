#pragma once
#include "People/Reconstruction.h"
#include "People/ReturnStride.h"
#include "People/TownLife.h"
#include "Play/SpellWind.h"
#include "People/ResidentForm.h"
#include <cstdio>

namespace ain::people::rebuild {
struct Route {
    V from{},to{};
    double distance()const{return length(flat(to-from));}
    V direction()const{return unit(flat(to-from));}
    V position(const Frame& f)const{
        return from+(to-from)*ramp(f.t,.757,.937);
    }
    // Film can follow the stride past the hand-off. Integrate a constant
    // acceleration and then a constant speed without freezing a foot.
    V through(const Frame& f,double secondsPast,double duration)const{
        const double elapsed=std::max(0.,(f.t-.757)*duration+secondsPast);
        constexpr double launch=.228;
        const double travel=elapsed<launch?elapsed*elapsed/(2.*launch):elapsed-.5*launch;
        return from+(to-from)*(travel/.81);
    }
};
struct Return {
    static constexpr Timeline clock{};
    static constexpr double start=ResidentBody::respawnDelay-clock.duration;
    static Frame sample(const Session& s,int index){
        const auto& body=s.sim.residents[index];
        return body.dead()?Frame::sample(s.sim.now-body.lastHit-start,clock):
                           Frame::sample(clock.duration,clock);
    }
    static Route route(const Session& s,int slot){
        const V at=town::home(s,slot);
        // Stalls line the street along Y. Approach along the aisle,
        // keeping the smith's bench and other residents off the route.
        const V along=slot==0?unit(V{.70,.71,0}):slot==7?unit(V{-.93,.36,0}):slot%2?-Y:Y;
        for(double step:{2.61,-2.61,1.85,-1.85,1.14,-1.14}){
            const V begin=at-along*step;
            bool clear=true;
            for(int k=1;k<=8&&clear;k++){
                const V p=at+(begin-at)*(k/8.);
                const double floor=s.itemFloor(p+Z*.12);
                if(std::abs(floor-at.z)>.072){clear=false;break;}
                for(const auto& block:s.sim.blocks){
                    const auto v=p-block.position;
                    if(v.z>block.half.z || v.z< -1.9-block.half.z)continue;
                    if(std::abs(v.x)<block.half.x+.31 && std::abs(v.y)<block.half.y+.31){clear=false;break;}
                }
            }
            if(clear)return {begin,at};
        }
        return {at,at};
    }
};
inline BodyPose crossfade(const BodyPose& a,const BodyPose& b,double t,town::Local id){
    if(t<=0.)return a;
    if(t>=1.)return b;
    auto point=[&](V l,V r){return l+(r-l)*t;};
    auto direction=[&](V l,V r){
        auto v=point(l,r);
        if(dot(v,v)<1.e-8)v=t<.5?l:r;
        return unit(v);
    };
    auto axes0=[&](Basis l,Basis r){return frame(direction(l.x,r.x),direction(l.z,r.z));};
    auto limb=[&](V root,V l,V r){
        return root+direction(l,r)*(length(l)*(1.-t)+length(r)*t);
    };
    BodyPose p=a;
    p.hip=point(a.hip,b.hip);p.waist=point(a.waist,b.waist);p.ribs=point(a.ribs,b.ribs);
    p.chest=axes0(a.chest,b.chest);p.pelvis=axes0(a.pelvis,b.pelvis);
    p.neck=point(a.neck,b.neck);
    p.stride=a.stride*(1.-t)+b.stride*t;
    const V mid=point((a.shoulder[0]+a.shoulder[1])*.5,(b.shoulder[0]+b.shoulder[1])*.5);
    for(int j:{0,1}){
        p.shoulder[j]=mid+direction(a.shoulder[j]-a.shoulder[1-j],
                                    b.shoulder[j]-b.shoulder[1-j])*town::shouldersAF[int(id)].halfSpan;
        p.elbow[j]=limb(p.shoulder[j],a.elbow[j]-a.shoulder[j],b.elbow[j]-b.shoulder[j]);
        p.wrist[j]=limb(p.elbow[j],a.wrist[j]-a.elbow[j],b.wrist[j]-b.elbow[j]);
        p.fingers[j]=direction(a.fingers[j],b.fingers[j]);p.palm[j]=direction(a.palm[j],b.palm[j]);
        p.thigh[j]=point(a.thigh[j],b.thigh[j]);
        p.knee[j]=limb(p.thigh[j],a.knee[j]-a.thigh[j],b.knee[j]-b.thigh[j]);
        p.ankle[j]=limb(p.knee[j],a.ankle[j]-a.knee[j],b.ankle[j]-b.knee[j]);
        p.toe[j]=limb(p.ankle[j],a.toe[j]-a.ankle[j],b.toe[j]-b.ankle[j]);
    }
    town::orientHead(p,id,axes0(a.skull,b.skull));
    return p;
}
// One set of inputs for ordinary play, a respawn or an editorial take.
// A caller can sample the same actor from another camera at the same time.
struct Performance {
    const Cast& cast;
    Person& person;
    const town::FaceBase& head;
    town::Local role;
    double yaw,stamp,time;
    Motion action;
    V look;
    bool detailed;
    const portrait::State* controls;
    const WindLoad* wind;
    const FormLibrary::Form& form;
    tailoring::CutList* seams=nullptr;
    BodyPose pose(Motion clip,double phase,V foot,double facing)const{
        auto p=cast.clips.sample(clip,phase,foot,facing,town::height(role),false);
        town::stature(p,role,facing,time);
        return p;
    }
    // Scripted motion owns no inventory or combat state. At the last
    // sample the exact normal working pose owns each palm and tool again.
    void show(const Frame& f,Route path,V camera,bool runThrough=false,double secondsPast=0.,double duration=Return::clock.duration)const{
        if(f.stage==Stage::Waiting){person.clear();return;}
        if(f.stage==Stage::Live&&!runThrough){
            town::perform(cast,person,head,role,path.to,yaw,stamp,time,action,look,detailed,controls,
                          false,nullptr,time,wind);
            return;
        }
        const V direction=path.direction();
        const double distance=path.distance();
        const double landing=runThrough?0.:ramp(f.t,.866,.947);
        const double sprint=distance<.01?0.:ramp(f.t,.751,.803);
        const double routeYaw=distance<.01?yaw:std::atan2(direction.x,direction.y);
        const double face=routeYaw+std::remainder(yaw-routeYaw,2.*pi)*ramp(f.t,.85,.935);
        const V at=runThrough?path.through(f,secondsPast,duration):path.position(f);
        const double travelled=length(flat(at-path.from));
        // Long cut panels restrict hip flexion. A shorter, quicker stride
        // keeps the wearer moving without stretching a skirt across a sprint.
        const auto& paper=*afedit::workwear[int(role)];
        const bool apron=role==town::Local::Potter||role==town::Local::Smith;
        const double coverage=std::max(apron?.68:0.,smooth((paper.hem-300.)/460.));
        const Stride stride(at,face,travelled,town::height(role),coverage);
        const double phase=std::fmod(stride.phase+.931,1.);
        auto stand=pose(Motion::Idle,std::fmod(time/cast.clips.duration(Motion::Idle),1.),at,face);
        town::Life standing(cast,person,head,role,stand,time,detailed,at,face);
        standing.plant();
        auto run=pose(Motion::Jog,phase,at,face);
        if(phase>.86){
            const auto next=pose(Motion::Jog,0.,at,face);
            run=crossfade(run,next,smooth((phase-.86)/.14),role);
        }
        stride.fit(run);
        auto startPose=crossfade(standing.b,run,sprint,role);
        town::Life moving(cast,person,head,role,startPose,time,detailed,at,face);
        moving.weather=wind;moving.act(Motion::Walk);
        moving.returnStride=true;moving.seams=seams;
        for(auto& bend:moving.bend)bend+=float(.31*sprint);
        auto dest=pose(action,std::fmod(stamp/cast.clips.duration(action),1.),at,yaw);
        town::Life working(cast,person,head,role,dest,time,detailed,at,yaw);
        working.weather=wind;working.seams=seams;
        if(landing>0.){
            working.act(action);
            moving.b=crossfade(moving.b,working.b,landing,role);
            for(int j:{0,1})moving.bend[j]+=float((working.bend[j]-moving.bend[j])*landing);
        }
        if(landing<1.){
            for(int j:{0,1}){
                auto& b=moving.b;
                const auto& other=landing>0.?working.b:standing.b;
                const double weight=sprint*(1.-landing);
                const V flatFoot=unit(flat(other.toe[j]-other.ankle[j]));
                const V runFoot=unit(run.toe[j]-run.ankle[j]);
                const V footY=unit(tailoring::between(flatFoot,runFoot,weight));
                const double pitch=std::asin(std::clamp(footY.z,-1.,1.));
                const double post=(other.ankle[j].z-at.z-.00045)/b.scale;
                moving.soleAdjustment[j]=(post-.087)*(1.-weight);
                const double low=(.087+moving.soleAdjustment[j])*std::cos(pitch)-(pitch<0.?.189:-.079)*std::sin(pitch);
                const V target=tailoring::between(flat(other.ankle[j]),flat(run.ankle[j]),weight);
                const double runPitch=std::asin(std::clamp(runFoot.z,-1.,1.));
                const double sole=.087*std::cos(runPitch)-(runPitch<0.?.189:-.079)*std::sin(runPitch);
                const double release=std::max(0.,run.ankle[j].z-at.z-.00045-sole*b.scale);
                const V ankle=target+Z*(at.z+.00045+low*b.scale+weight*release);
                const V hip=b.thigh[j],dir=unit(ankle-hip);
                const double thigh=length(b.knee[j]-hip),shin=length(b.ankle[j]-b.knee[j]);
                const double r=length(ankle-hip),h=(thigh*thigh-shin*shin+r*r)/(2.*r);
                const V initial=b.knee[j]-hip;
                const auto pole=unit(initial-dir*dot(initial,dir));
                b.knee[j]=hip+dir*h+pole*std::sqrt(std::max(0.,thigh*thigh-h*h));
                b.ankle[j]=ankle;b.toe[j]=ankle+footY*(.145*b.scale);
                const V side=b.pelvis.x*(j?1.:-1.);
                const V palm=b.wrist[j]+b.fingers[j]*.076;
                const double close=smooth((b.waist.z+.13-palm.z)/.19);
                const bool pouch=!j&&(role==town::Local::Scout||role==town::Local::Orchard);
                // The palm clears the full stack, including turned hems
                // and rivets, as it passes the outside of the hip.
                const double plate=role==town::Local::Warden?tailoring::Cutter::tassetAllowance:0.;
                const double span=pouch?.423:.297+plate;
                const double shift=std::max(0.,span*b.scale-dot(palm-b.waist,side))*close*(1.-landing);
                if(shift>.00001){
                    moving.reach(j,b.wrist[j]+side*shift,b.fingers[j],b.palm[j],moving.forms[j],moving.bend[j]);
                }
            }
        }
        person.hairFrame.wind=wind?wind->air:V{};
        town::Life::Parts ranges;
        if(landing>=1.)working.render(action,look,controls,&ranges);
        else moving.render(Motion::Walk,look,controls,&ranges);
        auto& m=person.parts[Fabric];
        const bool takingTool=landing>=1.&&ranges.tools<m.vertices.size()&&f.t<.998;
        if(f.light>=1.&&!takingTool)return;
        auto& shell=person.parts[Complexion];
        const auto& fit=afedit::residents[int(role)].fit;
        if(f.garment<1.)form.build(shell,person.pose,role,at);
        char code[96];
        std::snprintf(code,sizeof(code),"AF[%02d]%.1f.%.1f.%.1f.%.1f.%.1f.",int(role)%4+1,
                      fit.height,fit.shoulders,fit.waist[0],fit.ribs[1],fit.hand);
        Subject actor{at,camera,fit.height*.001,11087u+uint32_t(role)*511u,code};
        Mesh result;
        Pattern pass(actor,f,result);
        if(f.garment<1.)pass.draw(shell,[](size_t){return Surface{Layer::Form,true};});
        auto grasp=[&](size_t k){
            const auto pt=m.vertices[k].position;
            return std::min(length(pt-person.fingers[0].joints[9]),length(pt-person.fingers[1].joints[9]));
        };
        double reach=.11;
        for(size_t k=ranges.tools;k<m.vertices.size();++k)reach=std::max(reach,grasp(k));
        const double equip=ramp(f.t,.947,.998);
        pass.draw(m,[&](size_t k){
            if(k>=ranges.tools)return Surface{Layer::Equipment,false,equip-.954*grasp(k)/reach};
            if(k>=ranges.hair)return Surface{Layer::Feature};
            auto region=m.vertices[k].surface;
            if(region==SurfaceGroup::BrowLash)return Surface{Layer::Feature};
            if(k>=ranges.head)return Surface{Layer::Form};
            return Surface{Layer::Garment};
        });
        pass.print(shell,detailed?720:360,form.sites.data());
        pass.print(m,detailed?104:68);
        // Trace the solved guides from the roots. The layer follows a
        // moving head and a real gust, including a seek across the shot.
        if(f.feature>0.&&f.feature<1.){
            const auto& guides=person.hairFrame.curves;
            const size_t interval=std::max<size_t>(1,guides.size()/(detailed?74:34));
            const double phase0=f.feature*1.43;
            for(size_t i=0;i<guides.size();i+=interval){
                const auto& g=guides[i];
                auto world=[&](portrait::Point v){
                    return person.pose.eyes+person.pose.skull.world(V{v.x,v.y,v.z}*.001);
                };
                const double extent=phase0-.22*af::reconstruction::scatter(unsigned(i));
                for(int j=1;j<portrait::knots;j++){
                    const double v=extent*(portrait::knots-1)-j+1.;
                    if(v<=0.||v>3.8)continue;
                    const V a=world(g.q[j-1]),b=world(g.q[j]);
                    const V push=pass.facing*.004;
                    pass.mark(a+push,tailoring::between(a,b,sat(v))+push,
                              pass.threadWidth*.64*(1.-smooth((v-1.)/2.8)),thread);
                }
            }
        }
        if(f.garment>0.&&f.garment<1.){
            // Follow the cut's own panels. A row vanishes behind the
            // moving seam, so the tessellation never covers a finished coat.
            auto grid=[&](int cols,int rows,auto on){
                for(int j=1;j<rows;++j)for(int i=1;i<cols;++i){
                    const V end=on(i,j);
                    const double gap=actor.sweep(end)-f.garment;
                    if(gap<-.05||gap>.12)continue;
                    const double width=pass.threadWidth*.64*(1.-smooth(std::abs(gap)/.13));
                    if(i%2)pass.mark(end,on(i,j-1),width,thread);
                    if(j%2)pass.mark(end,on(i-1,j),width,thread);
                }
            };
            for(const auto& sheet:person.wardrobe.panels.cuts){
                if(sheet.field.empty()||sheet.stamp!=time)continue;
                grid(sheet.fit.columns,sheet.fit.rows,[&](int x,int y){
                    const auto& v=sheet.field[sheet.at(x,y)];
                    return v.target+v.displacement;
                });
            }
            const auto& cape=person.mantle;
            if(cape.ready&&role==town::Local::Courier)for(int k=0;k<4;k++)
                grid(cape.cols,cape.rows,[&](int x,int y){
                    return cape.shown.world(cape.visible()[cape.at(k,x,y)]);
                });
        }
        pass.stream();
        shell.clear();std::swap(m,result);
    }
};
} // namespace ain::people::rebuild
