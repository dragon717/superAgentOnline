#pragma once
#include "People/Resident.h"
#include "People/HeadLibrary.h"
#include "Wear/A02/CourierCollar.h"

namespace ain::people::town {
// Project free back locks out of the moving coat in chest space.
// A tip directly above the shoulder can slide upward instead of being
// forced across the entire depth of the cape.
inline V shoulderContact(const BodyPose& p,V x,double along,bool cape,bool nape){
    if(along<=.055)return x;
    const auto a=p.chest.local(x-p.neck);
    const double width=std::max(.195,.54*length(p.shoulder[0]-p.shoulder[1]));
    const double depth=cape?.192:.148,height=cape?.178:.157;
    const V q{a.x/width,(a.y-.004)/depth,(a.z+.115)/height};
    const double r2=dot(q,q);
    if(r2>=1.06)return x;
    // Use the side of the root guide for the entire strand. A per-vertex
    // side test can send one edge of a nape lock through the upper arm
    // while the other edge slips behind the back as the head turns.
    const double face=nape?std::min(q.y,-.19)-.16:std::max(q.y,.19)+.16;
    const V n=unit({.54*q.x,face,q.z});
    const double h=dot(q,n);
    const double hit=std::sqrt(std::max(0.,h*h+1.-r2))-h;
    const double d=std::max(0.,hit)*smooth((1.06-r2)/.12)*smooth((along-.055)/.21);
    return x+p.chest.world({width*n.x*d,depth*n.y*d,height*n.z*d});
}
// The rolled collar stands above the cape's moving surface. A rounded
// envelope lets the ends of a lock pass over the rim or slide to its side,
// including in a stationary, unstyled fitting.
inline V collarContact(const BodyPose& pose,V point){
    const V local=pose.chest.local(point-pose.neck)/pose.scale;
    if(local.z<-.028||local.z>.144||local.y>.048)return point;
    const V q{local.x/.136,local.y/.122,(local.z-.056)/.086};
    const double z=q.z*q.z;
    const double radial=q.x*q.x+q.y*q.y;
    const double depth=radial+z*z;
    if(depth>=1.)return point;
    const double f=1./std::sqrt(std::max(1.e-6,depth));
    const V outside{local.x*f,local.y*f,.056+(local.z-.056)*std::sqrt(f)};
    return point+pose.chest.world(outside-local)*pose.scale;
}
inline portrait::Shoulder shoulders(const BodyPose& pose,bool cape,const portrait::Cape* cloth=nullptr){
    auto local=[&](V v){
        const V d=pose.skull.local(v);
        return portrait::Point{d.x,d.y,d.z};
    };
    V centre=pose.neck+pose.chest.world({0,.004,-.115});
    return {local((centre-pose.eyes)*1000.),local(pose.chest.x),local(pose.chest.y),local(pose.chest.z),
        std::max(195.,540.*length(pose.shoulder[0]-pose.shoulder[1]))+8.,
        cape?200.:156.,cape?186.:165.,cloth};
}
// Both LODs bind to the same guides. A detail change never resets an active cut.
inline void coiffure(Mesh& mesh,const FaceBase& style,const BodyPose& pose,double clock,bool fine,
                     const portrait::State* state,HairFrame& cache,const wear::CourierMantle* mantle=nullptr){
    if(state&&!state->value[portrait::Groom]){cache.clear();return;}
    portrait::Cape support;
    const portrait::Cape* cloth=nullptr;
    if(mantle&&mantle->ready){
        support.start();
        const a02::Collar collar(mantle->paper);
        support.rim=(collar.inner(1,0.,0.).z+.005)*pose.scale*1000.;
        const auto& sheet=mantle->visible();
        for(int panel=0;panel<4;panel++)for(int r=0;r<mantle->rows;r++)for(int c=0;c<mantle->cols;c++){
            const auto a=sheet[mantle->at(panel,c,r)]*(pose.scale*1000.);
            support.include({a.x,a.y,a.z});
        }
        cloth=&support;
    }
    // Restoring a hair style stops inertia. A worn garment still imposes
    // its static shoulder and rolled-neck constraints on the same cut.
    const portrait::State rest;
    if(!state&&cloth)state=&rest;
    const bool fitted=state && (state->solveHair()||cloth);
    if(!fitted && !cache.curves.empty())cache.clear();
    if(fitted){
        const double delta=clock-cache.time;
        const Pose head{pose.eyes,pose.skull};
        const bool reset=cache.time<0 || delta<0 || delta>.25 || cache.curves.size()!=style.guides.size()
            || length(head.p-cache.observed.p)>.42+delta*5.
            || dot(head.r.y,cache.observed.r.y)<.30;
        if(reset){
            cache.clear();cache.curves=style.guides;
            cache.turns.resize(style.guides.size());
        }
        const bool dynamic=state->value[portrait::Dynamics]!=0;
        bool settle=reset||!dynamic||!cache.dynamic;
        // A blink, change of light, or falling wind must not kill the swing.
        for(int k=0;k<4;k++){
            int v=state->value[portrait::Length+k];
            if(cache.shape[k]!=v)settle=true;
            cache.shape[k]=v;
        }
        if(settle){
            cache.sampled=head;cache.remainder=0.;
            for(auto& v:cache.velocity)v={};
        }else cache.remainder+=delta;
        const int steps=std::min(15,int(cache.remainder*60.+1.e-7));
        cache.remainder-=steps/60.;
        portrait::HeadMotion force[15];
        portrait::Shoulder contacts[15];
        const auto shell=shoulders(pose,style.mantle,cloth);
        portrait::HeadMotion initial;cache.environment(initial,head.r);
        for(int i=0;i<steps;i++){
            const double lag=cache.remainder+(steps-1-i)/60.;
            const double t=sat(1.-lag/delta);
            auto blend=[&](V a,V b){return a+(b-a)*t;};
            auto turn=[&](Basis from,Basis to){
                V x=unit(blend(from.x,to.x)),z=unit(cross(x,blend(from.y,to.y)));
                return length(z)>.99?Basis{x,cross(z,x),z}:to;
            };
            auto sample=pose;
            sample.eyes=blend(cache.observed.p,head.p);
            sample.skull=turn(cache.observed.r,head.r);
            sample.neck=blend(cache.upperBody.p,pose.neck);
            sample.chest=turn(cache.upperBody.r,pose.chest);
            force[i]=cache.advanceHead({sample.eyes,sample.skull});
            contacts[i]=shoulders(sample,style.mantle,cloth);
        }
        cache.observed=head;cache.upperBody={pose.neck,pose.chest};cache.time=clock;cache.dynamic=dynamic;
        if(settle||steps){
            auto advance=[&](double t,bool resetStep,const portrait::HeadMotion& motion,const portrait::Shoulder& shellStep){
                portrait::solveGuides(cache.curves.data(),int(cache.curves.size()),*state,t,1./60.,resetStep,motion,&shellStep);
            };
            if(settle)advance(clock,true,initial,shell);
            for(int i=0;i<steps;i++)advance(clock-cache.remainder-(steps-i-1)/60.,false,force[i],contacts[i]);
            for(size_t j=0;j<cache.curves.size();++j){
                auto& g=cache.curves[j];
                for(int i=0;i<portrait::knots;++i)cache.turns[j][i]=portrait::rotation(g,i);
            }
        }
    }
    const auto& hair=style.detail[fine?0:1].hair;
    const auto base=uint32_t(mesh.vertices.size());
    mesh.vertices.reserve(base+hair.points.size());
    for(const auto& v:hair.points){
        V pos=v.point(),n=v.direction();
        V flow{0,0,-1};
        if(v.first && v.kind==5){
            const auto& curve=fitted?cache.curves[v.first-1]:style.guides[v.first-1];
            const auto* a=fitted?curve.q:curve.rest;
            const double t=v.second*((portrait::knots-1)/65535.);
            const int j=std::min(int(t),portrait::knots-2);
            const auto f=along(a[j+1]-a[std::max(0,j-1)],a[std::min(j+2,portrait::knots-1)]-a[j],t-j);
            flow={f.x,f.y,f.z};
        }else if(!v.first){
            flow=V{pos.x*.2,-(pos.z*.54+29.),-std::abs(pos.y+70.)};
        }
        if(fitted && v.first){
            const auto& g=cache.curves[v.first-1];
            const auto& turns=cache.turns[v.first-1];
            const double s=v.second*((portrait::knots-1)/65535.);
            const int i=std::min(int(s),portrait::knots-2);
            const auto q=portrait::between(turns[i],turns[i+1],s-i);
            const portrait::Point bind{pos.x,pos.y,pos.z};
            const auto at=along(g.q[i]+turns[i].apply(bind-g.rest[i]),
                                g.q[i+1]+turns[i+1].apply(bind-g.rest[i+1]),s-i);
            const auto dir=q.apply({n.x,n.y,n.z});
            pos={at.x,at.y,at.z};n={dir.x,dir.y,dir.z};
        }
        // Octahedral fibre direction. FieldCM maps north to Unreal X.
        const V dir=pose.skull.world(flow);
        const double f=1./std::max(1.e-7,std::abs(dir.x)+std::abs(dir.y)+std::abs(dir.z));
        double u=dir.y*f,w=dir.x*f;
        if(dir.z<0.){
            const double old=u;u=(1.-std::abs(w))*(u<0.?-1.:1.);w=(1.-std::abs(old))*(w<0.?-1.:1.);
        }
        V point=headPoint(pose,pos*.001);
        if(v.kind==5 && v.first && pos.z< -81.){
            // A child starts partway down its parent. Its first ring is
            // free to slide with the attachment, even when its own u is 0.
            double fraction=v.second/65535.;
            int parent=v.first-1;
            while(parent>=0){
                const auto& g=style.guides[parent];
                if(g.parent<0||g.parent>=parent)break;
                fraction=g.attach+fraction*(1.-g.attach);
                parent=g.parent;
            }
            const auto& anchor=style.guides[parent];
            const bool nape=anchor.zone!=portrait::Plait && anchor.zone!=portrait::Fringe &&
                anchor.rest[portrait::knots/2].y< -54.;
            point=shoulderContact(pose,point,fraction,style.mantle,nape);
        }
        if(cloth && pos.z< -75.){
            const auto local=pose.chest.local(point-pose.neck)*1000.;
            const auto shift=cloth->slip({local.x,local.y,local.z},5.);
            point=point+pose.chest.world({shift.x,shift.y,shift.z})*.001;
        }
        if(cloth&&v.first&&v.kind==5)point=collarContact(pose,point);
        mesh.add({point,pose.skull.world(n),u,w,v.rgb(),v.kind==5?.48f:.66f,0.,
                  v.kind==5?SurfaceGroup::Hair:SurfaceGroup::Accessory});
    }
    hair.append(mesh,base);
}
} // namespace ain::people::town
