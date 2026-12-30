#pragma once
#include "People/TownStyle.h"
#include <cstring>

namespace ain::people::rebuild {
// Compact bind positions from the Body primitive of the resident overview.
// Centred glTF coordinates are converted to field axes by form_cache.py.
// Only a returning actor skins this surface. Normals follow the posed cut.
struct FormLibrary {
    struct Point {
        int16_t x,y,z;
        V metres()const{return V{double(x),double(y),double(z)}/16000.;}
    };
    static_assert(sizeof(Point)==6);
    struct Form {
        Point bind[17]{};
        std::vector<Point> skin;
        std::vector<uint16_t> indices;
        // A dense hand can contain more vertices than the whole torso.
        // Sample equal areas of the bind surface once and carry each site
        // with its original triangle through every pose and LOD.
        std::array<uint16_t,1024> sites{};
        bool locate(){
            std::vector<double> ends;
            ends.reserve(indices.size()/3);
            double area=0.;
            for(size_t i=0;i<indices.size();i+=3){
                const V a=skin[indices[i]].metres();
                const V u=skin[indices[i+1]].metres()-a,v=skin[indices[i+2]].metres()-a;
                area+=length(cross(u,v));ends.push_back(area);
            }
            if(area<.001||ends.size()>65535)return false;
            size_t triangle=0;
            for(size_t i=0;i<sites.size();++i){
                const double at=(i+.5)*area/sites.size();
                while(triangle+1<ends.size()&&ends[triangle]<at)++triangle;
                sites[(i*419)%sites.size()]=uint16_t(triangle);
            }
            return true;
        }
        struct Bone {
            V source,origin;
            Basis axis;
            V operator()(V v)const{return origin+axis.world(v-source);}
        };
        // The bind frame is an arm along X, a leg along -Z and a palm
        // facing the ground. Match the original joint centres exactly.
        static Bone arm(V a,V b,V p,V q,V front){
            const double reach=b.x-a.x;
            const V along=(q-p)/reach;
            const V across=unit(cross(along,front));
            return {a,p,{along,unit(cross(across,along)),across}};
        }
        static Bone leg(V a,V b,V p,V q,V right){
            const V forward=unit(cross(p-q,right));
            right=unit(cross(forward,p-q));
            const V step=(p-q-right*(a.x-b.x)-forward*(a.y-b.y))/(a.z-b.z);
            return {a,p,{right,forward,step}};
        }
        bool ready()const{return !skin.empty()&&!indices.empty();}
        void build(Mesh& dst,const BodyPose& pose,town::Local id,V floor)const{
            dst.clear();if(!ready())return;
            dst.vertices.reserve(skin.size());
            const auto& p=pose;
            V joint[17];for(int i=0;i<17;++i)joint[i]=bind[i].metres();
            const V shoulders=(joint[1]+joint[9])*.5;
            const town::ShoulderFrame yoke(p,id);
            const auto& size=town::dimensions[int(id)];
            const V eye=shoulders+V{0.,yoke.fit.eyeForward,size.eyeZ-size.shoulderZ};
            const auto mix=[](V a,V b,double t){return a+(b-a)*t;};
            const double height=shoulders.z-joint[0].z;
            const double armRadius=height*.132;
            const double spread=std::abs(joint[5].x);
            const double span=std::abs(joint[1].x);
            Bone upper[2],lower[2],hand[2],thigh[2],shin[2],foot[2];
            for(int j:{0,1}){
                const int k=1+j*8;
                upper[j]=arm(joint[k],joint[k+1],p.shoulder[j],p.elbow[j],p.chest.y);
                lower[j]=arm(joint[k+1],joint[k+2],p.elbow[j],p.wrist[j],upper[j].axis.y);
                const auto knuckle=p.wrist[j]+p.fingers[j]*std::abs(joint[k+3].x-joint[k+2].x);
                hand[j]=arm(joint[k+2],joint[k+3],p.wrist[j],knuckle,lower[j].axis.y);
                thigh[j]=leg(joint[k+4],joint[k+5],p.thigh[j],p.knee[j],p.pelvis.x);
                shin[j]=leg(joint[k+5],joint[k+6],p.knee[j],p.ankle[j],p.pelvis.x);
                const V sole=unit(flat(p.toe[j]-p.ankle[j]));
                const V boot{p.ankle[j].x,p.ankle[j].y,floor.z+joint[k+6].z};
                foot[j]={joint[k+6],boot,{cross(sole,Z),sole,Z}};
            }
            const auto pelvic=[&](V v){return p.hip+p.pelvis.world(v-joint[0]);};
            for(const auto& point:skin){
                const V v=point.metres();
                const double x=std::abs(v.x);
                const int j=v.x>0.,k=1+8*j;
                const double z=v.z-joint[0].z;
                const double jointZ=v.z-shoulders.z;
                V pos=mix(pelvic(v),yoke.world(v-shoulders),smooth((z/height-.09)/.76));
                // The lower edge of the armscye follows the rib cage.
                // Its upper edge rotates over the humeral head.
                const double low=smooth((armRadius*.58-jointZ)/(armRadius*2.1));
                const double lateral=x-span+armRadius*(.79-.37*low);
                const double armWeight=smooth(lateral/(armRadius*1.86))*
                    smooth((jointZ+armRadius*1.81)/(armRadius*.93));
                if(armWeight>0.){
                    const double elbowX=std::abs(joint[k+1].x),wristX=std::abs(joint[k+2].x);
                    const V elbow=mix(upper[j](v),lower[j](v),smooth((x-elbowX+.041)/.082));
                    const V palm=mix(elbow,hand[j](v),smooth((x-wristX+.031)/.062));
                    const V pivot=p.shoulder[j];
                    const V linear=mix(pos,palm,armWeight);
                    const double radius=length(pos-pivot)*(1.-armWeight)+length(palm-pivot)*armWeight;
                    pos=mix(linear,pivot+unit(linear-pivot)*radius,.50-.34*low);
                }
                if(z<.19*height){
                    const V knee=mix(shin[j](v),thigh[j](v),smooth((v.z-joint[k+5].z+.074)/.148));
                    const V ankle=mix(foot[j](v),knee,smooth((v.z-joint[k+6].z+.004)/.074));
                    // Do not assign opposite sides of a centreline face
                    // directly to different thighs. The hip takes the load
                    // until the upper legs are actually separate surfaces.
                    const double fork=smooth((z+.55*height)/(.30*height));
                    const double centre=smooth(x/(spread*1.16));
                    const double separate=(1.-smooth((z+.41*height)/(.60*height)))*(1.-fork*(1.-centre));
                    pos=mix(pos,ankle,separate);
                }
                if(jointZ>.034&&x<span*.79)
                    pos=mix(pos,yoke.skin(p,v-eye),smooth((jointZ-.034)/.033));
                dst.add({pos,{},0.,0.,0xc4cbd0,.72f});
            }
            dst.indices.assign(indices.begin(),indices.end());
            for(size_t i=0;i<indices.size();i+=3){
                auto& a=dst.vertices[indices[i]];auto& b=dst.vertices[indices[i+1]];auto& c=dst.vertices[indices[i+2]];
                const auto n=cross(b.position-a.position,c.position-a.position);
                for(auto* v:{&a,&b,&c})v->normal=v->normal+n;
            }
            for(auto& v:dst.vertices)v.normal=unit(v.normal);
        }
    };
    Form forms[8];
    bool load(const void* data,size_t bytes){
        if(!data || bytes<8 || bytes>16u*1024*1024)return false;
        const auto* p=static_cast<const uint8_t*>(data);
        auto take=[&](void* dst,size_t n){
            if(bytes<n)return false;
            std::memcpy(dst,p,n);p+=n;bytes-=n;return true;
        };
        uint32_t tag[2];
        if(!take(tag,sizeof(tag)) || std::memcmp(tag,"AFB1",4)!=0 || tag[1]!=8)return false;
        FormLibrary next;
        for(unsigned i=0;i<8;i++){
            uint32_t counts[3];
            auto& f=next.forms[i];
            if(!take(counts,sizeof(counts)) || counts[0]!=i || counts[1]<2000 || counts[1]>=65536 ||
               !counts[2] || counts[2]>=180000 || counts[2]%3 || !take(f.bind,sizeof(f.bind)))return false;
            for(int j:{1,9}){
                for(int n=0;n<3;n++)
                    if(std::abs(f.bind[j+n+1].x-f.bind[j+n].x)<160)return false;
                for(int n=4;n<6;n++)
                    if(f.bind[j+n].z-f.bind[j+n+1].z<160)return false;
                if(f.bind[j].z-f.bind[0].z<1600)return false;
            }
            f.skin.resize(counts[1]);f.indices.resize(counts[2]);
            if(!take(f.skin.data(),f.skin.size()*sizeof(Point)) ||
               !take(f.indices.data(),f.indices.size()*sizeof(uint16_t)))return false;
            for(auto k:f.indices)if(k>=f.skin.size())return false;
            if(!f.locate())return false;
        }
        if(bytes)return false;
        *this=std::move(next);return true;
    }
};
} // namespace ain::people::rebuild
