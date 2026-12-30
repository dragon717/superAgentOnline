#pragma once
#include "People/TownStyle.h"
#include "People/CourierNeck.h"
#include "Play/Goldsmith.h"
#include "Play/ResidentStrands.h"
#include <cstring>

namespace ain::people::town {
// AFH4 carries both AF game levels, authored controls and parented hair guides.
// The game never loads the workshop GLB, cameras, or its measurement meshes.
struct HeadPoint {
    int16_t xyz[3];                    // signed 1/32 mm relative to the eyes
    int8_t normal[3];
    uint8_t red,green,blue,kind,pad;
    uint16_t first,second;             // eyelid deltas, or guide and fraction
    V point()const{return V{xyz[0]/32.,xyz[1]/32.,xyz[2]/32.};}
    V direction()const{return V{normal[0]/127.,normal[1]/127.,normal[2]/127.};}
    uint32_t rgb()const{return uint32_t(red)<<16|uint32_t(green)<<8|uint32_t(blue);}
};
static_assert(sizeof(HeadPoint)==18);
struct HeadPiece {
    std::vector<HeadPoint> points;
    std::vector<uint16_t> triangles;
    std::vector<afedit::BoundPoint> chart;
    void append(Mesh& m,uint32_t first)const{
        m.indices.reserve(m.indices.size()+triangles.size());
        for(auto i:triangles)m.indices.push_back(first+i);
    }
};
struct FaceBase {
    struct Level {HeadPiece face,hair;ResidentNeck throat;};
    Level detail[2];
    bool mantle=false;
    std::vector<portrait::Guide> guides;
    afedit::Proportions proportions{};
    afedit::BrowSurface browSurface{};
    float eye=0,lip=0,width=0,chin=0,optic=0,irisRadius=1;
    uint32_t pigment=0;
    V globe[2]{};
    bool continuousNeck(bool fine)const{
        return !detail[fine?0:1].throat.rim.empty();
    }
    bool ready()const{return !detail[0].face.triangles.empty() && !guides.empty();}
    // Procedural social cues use the same field as manual edits. Releasing
    // a character immediately hands eye contacts and blinks back to play.
    static portrait::State live(Local id,const BodyPose& p,double time,double enthusiasm,V target,double observing){
        using namespace portrait;
        State s;
        const double now=time+int(id)*.619,cycle=std::fmod(now,3.43+.211*int(id));
        const double blink=smooth((cycle-.38)/.065)*smooth((.537-cycle)/.085);
        const double wink=id==Local::Courier?smooth((enthusiasm-.77)/.195):0.;
        V focus=p.skull.local(target-p.eyes);
        double h=focus.y>0.?std::atan2(focus.x,focus.y):0.;
        double v=focus.y>0.?std::atan2(focus.z,std::hypot(focus.x,focus.y)):0.;
        s.set(LookAcross,int(h*219.));s.set(LookUp,int(v*267.));
        s.set(CloseLeft,int(std::max(blink,observing)*100.+.5));
        s.set(CloseRight,int(std::max(blink,wink)*100.+.5));
        const double joy=std::clamp(.23+.54*enthusiasm+.096*std::sin(now*1.2),0.,1.);
        const int weight=id==Local::Warden?12:id==Local::Courier||id==Local::Orchard?45:28;
        s.set(PullLeft,int(joy*weight));s.set(PullRight,int(joy*weight*.91));
        s.set(Cheek,int(joy*.40*weight));
        s.set(Jaw,int(enthusiasm*(7.9+8.2*std::sin(now*9.75))));
        if(id==Local::Warden)s.set(LowerBrow,19);
        return s;
    }
    void apply(Mesh& mesh,Local id,const BodyPose& p,double time,double enthusiasm,V target,
               double observing=0.,const portrait::State* control=nullptr,bool fine=true,double distress=0.)const{
        const bool manual=control && control->manual;
        auto state=manual?*control:live(id,p,time,enthusiasm,target,observing);
        if(!manual && distress>0.){
            state.set(portrait::LowerBrow,int(64*distress));state.set(portrait::Squint,int(83*distress));
            state.set(portrait::Depress,int(58*distress));state.set(portrait::Jaw,int(26*distress));
            state.set(portrait::PullLeft,0);state.set(portrait::PullRight,0);
        }
        const auto& part=detail[fine?0:1].face;
        const bool extend=continuousNeck(fine);
        const ShoulderFrame bind(p,id);
        const auto start=uint32_t(mesh.vertices.size());
        mesh.vertices.reserve(start+part.points.size());
        afedit::Field af(proportions,control?&control->form:nullptr,int(id),&browSurface);
        for(const auto& q:part.points){
            V v=q.point(),n=q.direction();
            const bool iris=q.kind==1 || q.kind==2;
            const auto& c=globe[q.kind==2];
            const auto delta=portrait::deformPoint(state,iris?1:q.kind==3?2:q.kind==0?0:3,
                v.x,v.y,v.z,int16_t(q.first)*.001,int16_t(q.second)*.001,eye,lip,width,c.x,c.y,c.z);
            const double blend=!extend&&q.kind==0?smooth((chin+3.-v.z)/23.):0.;
            unsigned color=q.rgb();
            if(af.active){
                const auto& binding=part.chart[&q-part.points.data()];
                const afedit::vec3 local(float(v.x),float(v.y),float(v.z));
                const auto adjust=af.evaluate(binding,local);
                if(!q.kind)color=af.recolor(binding,local,adjust,color);
                v=v+V{adjust.x,adjust.y,adjust.z};
            }
            v=v+V{delta.x,delta.y,delta.z};
            V point=headPoint(p,v*.001);
            if(extend&&!q.kind&&v.z< -38.&&v.y< -12.){
                const double weight=bind.neckShare(v*.001);
                if(weight>0.){
                    point=bind.skin(p,v*.001);
                    n=p.skull.local(bind.transport(n,weight));
                }
            }
            if(blend>0.){
                // Hide only the lower open seam inside the articulated neck.
                const V neck=headPoint(p,{0,-.070,-.049});
                const V base=p.neck-p.chest.z*(p.scale*.064);
                const double t=sat((-.001*v.z-.049)/std::max(.12,length(base-neck)));
                const V centre=neck+(base-neck)*t;
                const V toward=centre+p.skull.world({v.x*.00043,(v.y+75.)*.00042,0})*p.scale;
                point=point+(toward-point)*blend;
            }
            // Evaluate the iris across each triangle in iris-local coordinates.
            // Its UV stays on the rotating globe while the eyelid closes.
            const double side=q.kind==1?-1.:1.;
            const double u=iris?(q.point().x-side*eye)/irisRadius:0.;
            const double w=iris?(q.point().z-optic)/irisRadius:0.;
            const auto tag=iris?SurfaceGroup::Globe:q.kind==0?SurfaceGroup::Skin:SurfaceGroup::BrowLash;
            mesh.add({point,p.skull.world(n),u,w,iris?pigment:color,iris?.24f:q.kind==0?.54f:.71f,0.,tag});
        }
        if(manual||af.active){
            std::vector<V> field(part.points.size());
            for(size_t i=0;i<part.triangles.size();i+=3){
                unsigned a=part.triangles[i],b=part.triangles[i+1],c=part.triangles[i+2];
                const auto& v=mesh.vertices[start+a];
                V n=cross(mesh.vertices[start+b].position-v.position,mesh.vertices[start+c].position-v.position);
                if(dot(n,v.normal)<0)n=-n;
                for(auto j:{a,b,c})field[j]=field[j]+n;
            }
            for(size_t i=0;i<field.size();++i)if(part.points[i].kind==0 && length(field[i])>1.e-11){
                auto& v=mesh.vertices[start+i];v.normal=unit(v.normal*.35+unit(field[i])*.65);
            }
        }
        part.append(mesh,start);
        if(extend)detail[fine?0:1].throat.extend(mesh,start,p,id,fine);
    }
};

struct ResidentHeads {
    std::array<FaceBase,portrait::count> models;
    struct Reader {
        const unsigned char* p;
        size_t left;
        bool take(void* dest,size_t n){
            if(n>left)return false;
            std::memcpy(dest,p,n);p+=n;left-=n;return true;
        }
        bool mesh(HeadPiece& m,unsigned count,bool hair){
            uint32_t n[2];
            if(!take(n,sizeof(n))||!n[0]||!n[1]||n[0]>=65536||n[1]>180000||n[1]%3)return false;
            m.points.resize(n[0]);m.triangles.resize(n[1]);
            if(!take(m.points.data(),n[0]*sizeof(HeadPoint)) ||
               !take(m.triangles.data(),n[1]*sizeof(uint16_t)))return false;
            if(!hair){
                m.chart.resize(n[0]);
                if(!take(m.chart.data(),m.chart.size()*sizeof(afedit::BoundPoint)))return false;
                for(const auto& point:m.chart)for(auto word:point.data)
                    if((word&0x7c00)==0x7c00)return false;
            }
            for(auto& v:m.points){
                if(hair?(v.kind<5||v.kind>6||v.first>count):v.kind>4)return false;
                if(length(v.direction())<.5)return false;
            }
            for(auto k:m.triangles)if(k>=n[0])return false;
            return true;
        }
        bool read(FaceBase& a,unsigned role){
            uint32_t head[2];float spec[12];
            if(!take(head,sizeof(head)) || head[0]!=role || head[1]==0 || head[1]>1360 || !take(spec,sizeof(spec)) || !take(&a.pigment,sizeof(a.pigment)))return false;
            for(float f:spec)if(!std::isfinite(f)||std::abs(f)>200.f)return false;
            a.mantle=hasMantle(Local(role));
            a.eye=spec[0];a.lip=spec[1];a.width=spec[2];a.chin=spec[3];a.optic=spec[10];a.irisRadius=spec[11];
            if(a.eye<8.f || a.width<4.f || a.chin>=0.f || a.irisRadius<1.f || a.irisRadius>18.f || a.pigment>0xffffffu)return false;
            for(int i=0;i<2;++i)a.globe[i]={spec[4+i*3],spec[5+i*3],spec[6+i*3]};
            if(!take(&a.proportions,sizeof(a.proportions)))return false;
            for(auto val:a.proportions.values)if(!std::isfinite(val)||std::abs(val)>4000.f)return false;
            if(a.proportions.values[0]<=0 || a.proportions.values[1]<=0 || a.proportions.values[4]<=0)return false;
            if(!take(a.browSurface.ink,sizeof(a.browSurface.ink))||
               !take(a.browSurface.depth,sizeof(a.browSurface.depth)))return false;
            for(auto f:a.browSurface.ink)if(!(f>=0.f&&f<=1.f))return false;
            for(auto f:a.browSurface.depth)if((f&0x7c00)==0x7c00||std::abs(afedit::scalar(f))>256.f)return false;
            a.guides.resize(head[1]);
            for(unsigned j=0;j<head[1];++j){
                auto& g=a.guides[j];
                float curve[5+3*portrait::knots];if(!take(curve,sizeof(curve)))return false;
                for(float f:curve)if(!std::isfinite(f)||std::abs(f)>1360.f)return false;
                if(curve[0]<0||curve[0]>float(portrait::Ribbon)||curve[1]<0||curve[1]>1)return false;
                if(curve[0]!=int(curve[0])||curve[2]<0.f||curve[2]>1.f)return false;
                constexpr int parent=3+3*portrait::knots;
                if(curve[parent]!=int(curve[parent])||curve[parent]<-1.f||curve[parent]>=float(j)||
                   curve[parent+1]<0.f||curve[parent+1]>1.f)return false;
                g.parent=int(curve[parent]);g.attach=curve[parent+1];
                g.zone=int(curve[0]);g.mobile=curve[1];g.seed=curve[2];
                for(int i=0;i<portrait::knots;++i)g.rest[i]={curve[3+3*i],curve[4+3*i],curve[5+3*i]};
            }
            for(auto& lod:a.detail){
                if(!mesh(lod.face,head[1],false)||!mesh(lod.hair,head[1],true))return false;
                std::vector<bool> used(a.guides.size(),false);
                for(auto i:lod.hair.triangles){
                    auto id=lod.hair.points[i].first;
                    if(id)used[id-1]=true;
                }
                if(std::find(used.begin(),used.end(),false)!=used.end())return false;
                lod.throat.read(lod.face,a.chin);
                // Reject a broken AFH4 seam before replacing the active
                // library. Never switch just one tier to an unrelated tube.
                if(lod.throat.rim.empty())return false;
            }
            return true;
        }
    };
    bool load(const void* src,size_t n){
        if(!src||n<8||n>16*1024*1024||std::memcmp(src,"AFH4",4))return false;
        Reader r{static_cast<const unsigned char*>(src)+4,n-4};
        uint32_t count=0;if(!r.take(&count,4)||count!=models.size())return false;
        ResidentHeads next;
        for(uint32_t j=0;j<count;j++)if(!r.read(next.models[j],j))return false;
        if(r.left)return false;
        models=std::move(next.models);return true;
    }
};
} // namespace ain::people::town
