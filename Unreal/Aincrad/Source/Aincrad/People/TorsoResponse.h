#pragma once
#include "People/Performance.h"
#include "Deform/Torso.h"

namespace ain::people {
// One state per wearer. The motion bank gives actor-local chest axes, the
// tracked eyes and fingertips remain observations, never solver variables.
struct TorsoResponse {
    thorax::Body model{};
    thorax::Settings profile{};
    double stamp=-1;
    V centrePrevious{},velocity{};
    bool velocityReady=false;
    double surfaceMm=0,deepMm=0,unresolvedMm=0,excursionMm=0;
    unsigned steps=0;
    static V landmark(const BodyPose& p){
        return p.ribs+((p.shoulder[0]+p.shoulder[1])*.5-p.ribs)*.35;
    }
    static thorax::Vec mm(V p){return {float(1000*p.x),float(1000*p.y),float(1000*p.z)};}
    static V metres(thorax::Vec a){return V{a.x,a.y,a.z}*.001;}
    void reset(){
        model.clear();stamp=-1;velocityReady=false;velocity={};
        surfaceMm=deepMm=unresolvedMm=excursionMm=0;steps=0;
    }
    bool advance(const BodyPose& p,V centre,double time,double size,wear::Layer layer){
        double dt=time-stamp;
        auto travel=centre-centrePrevious;
        if(stamp<0||dt<0.||dt>.15||length(travel)>std::max(.02,dt*11)){
            reset();centrePrevious=centre;stamp=time;return true;
        }
        if(dt<1.e-7)return false;
        const auto current=travel/dt;
        const bool rigid=layer==wear::Layer::Plate;
        model.settings=profile;
        if(layer==wear::Layer::Quilted)model.settings.support=std::max(.76f,profile.support);
        if(rigid)model.clear();
        else if(velocityReady){
            auto acceleration=p.chest.local((current-velocity)/(size*dt));
            model.advance(float(dt),mm(acceleration));++steps;
        }
        centrePrevious=centre;velocity=current;velocityReady=true;stamp=time;
        double old=excursionMm;
        excursionMm=std::sqrt(std::max(model.offset(0).norm2(),model.offset(1).norm2()));
        return std::max(old,excursionMm)>.11;
    }
    struct Contacts {
        thorax::Probe samples[14];
        int count=0;
    };
    static Contacts collect(const BodyPose& p,const std::array<Finger,2>& tracked){
        const V root=landmark(p);
        Contacts result{};
        auto add=[&](V point,float radius){
            auto c=mm(p.chest.local(point-root));
            if(c.y<42.f||c.y>230.f||std::abs(c.x)>174.f||std::abs(c.z)>157.f)return;
            result.samples[result.count++]={c,radius};
        };
        for(const auto& hand:tracked)if(hand.valid&&hand.hasJoints&&!hand.controller){
            const auto& j=hand.joints;
            V knuckles=(j[5]+j[9]+j[13]+j[17])*.25;
            add(j[0]*.42+knuckles*.58,27.f);
            add(knuckles,21.f);
            for(int k:{4,8,12,16,20})add(j[k],9.f);
        }
        return result;
    }
    // A fingertip may be smaller than one edge of a bodice panel. Only
    // refine near the hand. The edge test uses its endpoints alone, so
    // neighbours agree on each split regardless of triangle orientation.
    static constexpr double edgeMm=8.;
    static void refine(Mesh& mesh,const BodyPose& p,const Contacts& input,size_t begin,size_t end,bool limbs){
        const V root=landmark(p);
        V centres[14]{};
        for(int j=0;j<input.count;++j)
            centres[j]=root+p.chest.world(metres(input.samples[j].centre));
        const auto original=mesh.indices.size();
        for(size_t k=0;k+2<mesh.indices.size();k+=3){
            const auto i=mesh.indices[k];
            if(k<original&&((i>=begin&&i<end)!=limbs))continue;
            auto a=mesh.vertices[i].position;
            if(k<original&&std::abs(a.z-root.z)>.27)continue;
            for(;;){
                double longest=edgeMm*edgeMm*1.e-6;
                int chosen=-1;
                for(int e=0;e<3;++e){
                    V u=mesh.vertices[mesh.indices[k+e]].position;
                    V v=mesh.vertices[mesh.indices[k+(e+1)%3]].position;
                    double d2=dot(u-v,u-v);
                    if(d2<=longest)continue;
                    V mid=(u+v)*.5;
                    for(int j=0;j<input.count;j++){
                        double outer=.001*(input.samples[j].radius+6.);
                        V delta=mid-centres[j];
                        if(dot(delta,delta)>1.45*outer*outer+.9*d2)continue;
                        chosen=e;longest=d2;break;
                    }
                }
                if(chosen<0)break;
                uint32_t left=mesh.indices[k+chosen],right=mesh.indices[k+(chosen+1)%3],opposite=mesh.indices[k+(chosen+2)%3];
                auto point=mesh.vertices[left];
                const auto& other=mesh.vertices[right];
                point.position=(point.position+other.position)*.5;
                point.normal=unit(point.normal+other.normal);
                point.u=(point.u+other.u)*.5;point.v=(point.v+other.v)*.5;
                auto midpoint=mesh.add(point);
                mesh.indices[k+(chosen+1)%3]=midpoint;
                mesh.tri(midpoint,right,opposite);
            }
        }
    }
    void project(Mesh& mesh,const BodyPose& p,const Contacts& input,V eyes,double size,wear::Layer layer,size_t begin,size_t end){
        surfaceMm=deepMm=unresolvedMm=0;
        const V root=landmark(p);
        float span=std::clamp(float(length(p.shoulder[1]-p.shoulder[0])/.236),.82f,1.14f);
        const int count=input.count;
        const auto* contacts=input.samples;
        const bool stiff=layer==wear::Layer::Plate;
        const float scale=layer==wear::Layer::Quilted?.60f:1.f;
        const bool responding=!stiff&&(excursionMm>.01||count);
        const double top=eyes.z-.042/size;
        size_t extraLimbs=mesh.vertices.size();
        if(count&&!stiff){
            refine(mesh,p,input,begin,end,false);
            extraLimbs=mesh.vertices.size();
            refine(mesh,p,input,begin,end,true);
        }
        for(size_t vertex=0;vertex<mesh.vertices.size();++vertex){
            auto& v=mesh.vertices[vertex];
            // Keep the collar and the upper return below a common safety
            // plane for both eyes. This projection never moves tracked hands.
            if(v.position.z>top-.009){
                const double d=length(flat(v.position-eyes))*size;
                if(d<.155){
                    // C1 blend at the edge of the guard region instead of a
                    // hard cut at a fixed camera radius.
                    const double influence=smooth((.155-d)/.044);
                    const double gap=top-v.position.z;
                    v.position.z-=influence*.5*(std::sqrt(gap*gap+.000004)-gap);
                }
            }
            if(!responding||std::abs(v.position.z-root.z)>.183)continue;
            auto at=mm(p.chest.local(v.position-root));
            if(at.y<=25||std::abs(at.x)>151)continue;
            if((vertex>=begin&&vertex<end)||vertex>=extraLimbs){
                // The cuff moves independently of the torso. Keep its edge
                // outside the nearest knuckle without pulling the chest.
                for(int j=0;j<count;++j){
                    const auto& sample=contacts[j];
                    auto delta=at-sample.centre;
                    float margin=sample.radius+float(edgeMm*edgeMm)/(4*sample.radius);
                    if(delta.norm2()<thorax::sq(margin)){
                        auto d=thorax::normalized(delta)*margin-delta;
                        at=at+d;v.position=v.position+p.chest.world(metres(d));
                    }
                }
                continue;
            }
            auto w=thorax::Body::bind(at,span);
            if(w.weight+w.base<.001f)continue;
            auto q=at+model.displacement(w);
            float depth=0.f;int head=-1;
            for(int j=0;j<count;++j){
                const auto& probe=contacts[j];
                auto d=q-probe.centre;
                if(d.y>45.f)continue;
                // The quadratic cap is a conservative bound on the sphere.
                // L² / (6r) covers the worst interpolation error on a facet
                // with side lengths no greater than L.
                const float push=d.y+probe.radius+
                    (float(edgeMm*edgeMm*.46)-d.x*d.x-d.z*d.z)/(2*probe.radius);
                const float front=thorax::ramp((45.f-d.y)/13.f);
                if(push*front>depth){depth=push*front;head=j;}
            }
            if(head>=0){
                auto load=thorax::Compression::from(depth,model.settings.subcutis);
                float pushed=load.surface*scale*thorax::ramp((w.weight+w.base)*20);
                q.y-=pushed;
                surfaceMm=std::max(surfaceMm,double(pushed));
                deepMm=std::max(deepMm,double(load.deep*scale));
                unresolvedMm=std::max(unresolvedMm,double(depth-pushed));
                auto normal=thorax::normalized(contacts[head].centre-q);
                double mix=std::min(1.,double(pushed)*.33);
                v.normal=unit(v.normal*(1-mix)+p.chest.world({normal.x,normal.y,normal.z})*mix);
            }
            v.position=v.position+p.chest.world(metres(q-at));
        }
    }
};
}
