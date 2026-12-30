#pragma once
#include "People/Reconstruction.h"
#include "Wear/Panel.h"
#include <cstring>

namespace ain::people::saurian {
using rebuild::Layer;

// AFS1 stores one full-resolution AF skin, both motion loops and the
// stitch coordinates required by NeDO. The on-disk format is little endian.
struct Input {
    const uint8_t* ptr;
    size_t left;
    bool ok=true;
    template<class T> T read(){
        T value{};
        if(sizeof(T)>left){ok=false;return value;}
        std::memcpy(&value,ptr,sizeof(T));ptr+=sizeof(T);left-=sizeof(T);
        return value;
    }
    V point(){
        V p{read<float>(),read<float>(),read<float>()};
        if(!(dot(p,p)<1.e4))ok=false;
        return p;
    }
    int delta(){
        int v=0;
        for(int j=0;j<21;j+=7){
            uint8_t q=read<uint8_t>();
            v|=(q&127)<<j;
            if(q<128)return v&1?-(v/2)-1:v/2;
        }
        ok=false;return 0;
    }
    uint32_t adler()const{
        uint32_t a=1,b=0;
        for(size_t i=0;i<left;){
            const size_t stop=std::min(i+5552,left);
            do {a+=ptr[i++];b+=a;}while(i<stop);
            a%=65521;b%=65521;
        }
        return b<<16|a;
    }
};
struct Rotation {
    V xyz{};
    double w=1.;
    static Rotation blend(Rotation a,Rotation b,double t){
        const double sign=dot(a.xyz,b.xyz)+a.w*b.w>=0.?1.:-1.;
        const V v=a.xyz*(1.-t)+b.xyz*(sign*t);
        const double scalar=a.w*(1.-t)+b.w*(sign*t);
        const double inv=1./std::sqrt(dot(v,v)+scalar*scalar);
        return {v*inv,scalar*inv};
    }
    Basis frame()const{
        auto turn=[&](V v){
            const auto q=cross(xyz,v)*2.;
            return v+q*w+cross(xyz,q);
        };
        return {turn(X),turn(Y),turn(Z)};
    }
};
struct Point {
    int16_t position[3]{},oct[2]{};
    uint8_t rgb[3]{},tag=0;
    uint16_t bone[4]{},weight[4]{};
    int count()const{return 1+(tag>>6);}
    Layer layer()const{return Layer(tag&3);}
    int finish()const{return (tag>>2)&15;}
    V rest(double unitSize)const{
        return {position[0]*unitSize,position[1]*unitSize,position[2]*unitSize};
    }
    V normal()const{
        const double a=oct[0]/32767.,b=oct[1]/32767.;
        const double z=1.-std::abs(a)-std::abs(b);
        if(z>=0.)return unit({a,b,z});
        return unit({std::copysign(1.-std::abs(b),a),std::copysign(1.-std::abs(a),b),z});
    }
    uint32_t color()const{return uint32_t(rgb[0])<<16|uint32_t(rgb[1])<<8|rgb[2];}
};
struct Pin {
    V bind{};
    uint16_t a=0,b=0;
    float mix=1.f;
};
struct Binding {uint16_t bone=0,pin=0;};
struct Sheet {wear::PanelFit cut{};size_t first=0;};
struct Joint {V bind{};int parent=-1;};
struct Key {V hip{};std::vector<Rotation> local;};
struct Skin {
    double unitSize=0.,height=0.,stride=0.,period=0.;
    uint32_t seed=0;
    std::vector<Point> points;
    std::vector<uint32_t> sole;
    std::vector<uint32_t> indices;
    std::vector<Joint> rest;
    std::vector<Binding> stitches;
    std::vector<Pin> pins;
    std::vector<Sheet> charts;
    std::array<std::vector<Key>,2> loops;
    bool decode(Input in){
        if(in.left<60||in.left>16u*1024*1024)return false;
        const size_t bytes=in.left;
        if(in.read<uint32_t>()!=0x31534641u || in.read<uint32_t>()!=bytes)return false;
        const uint32_t digest=in.read<uint32_t>();
        if(in.adler()!=digest)return false;
        const size_t vertices=in.read<uint32_t>(),count=in.read<uint32_t>();
        const size_t bones=in.read<uint32_t>(),supports=in.read<uint32_t>();
        const size_t samples=in.read<uint32_t>(),panels=in.read<uint32_t>(),anchors=in.read<uint32_t>();
        seed=in.read<uint32_t>();unitSize=in.read<float>();height=in.read<float>();
        stride=in.read<float>();period=in.read<float>();
        if(!vertices||vertices>800000||!count||count>4800000||count%3||vertices*16+count>in.left||
            !bones||bones>128||!supports||bones+supports>1024||samples<3||samples>128||
            !panels||panels>64||!anchors||anchors>16384||!(unitSize>0.&&unitSize<.005)||
            !(height>=.73&&height<=22.1&&stride>.1&&stride<22.&&period>.1&&period<6.))return false;
        rest.resize(bones);
        for(size_t i=0;i<bones;i++){
            auto& joint=rest[i];
            joint.bind=in.point();joint.parent=in.read<int32_t>();
            if(!in.ok || (!i?joint.parent!=-1:joint.parent<0||size_t(joint.parent)>=i))return false;
        }
        for(auto& clip:loops){
            clip.resize(samples);
            for(auto& key:clip){
                key.hip=in.point();key.local.resize(bones);
                for(auto& q:key.local){
                    q.xyz=in.point();q.w=in.read<float>();
                    if(!in.ok||!(std::abs(dot(q.xyz,q.xyz)+q.w*q.w-1.)<.00001))return false;
                }
            }
        }
        charts.reserve(panels);pins.reserve(anchors);
        for(size_t i=0;i<panels;i++){
            int w=in.read<uint16_t>(),h=in.read<uint16_t>();
            const auto flags=in.read<uint32_t>();const double limit=in.read<float>();
            if(w<4||w>48||h<3||h>48||(flags>3&&flags!=5)||!(limit>0.&&limit<.5)||pins.size()+w*h>anchors)return false;
            const auto cut=(flags&4)?wear::PanelFit::wrap(w,h,limit):
                wear::PanelFit{w,h,limit,bool(flags&1),bool(flags&2)};
            charts.push_back({cut,pins.size()});
            for(int j=0;j<w*h;j++){
                Pin pin{in.point(),in.read<uint16_t>(),in.read<uint16_t>(),in.read<float>()};
                if(!in.ok||pin.a>=bones||pin.b>=bones||!(pin.mix>=0.f&&pin.mix<=1.f))return false;
                pins.push_back(pin);
            }
        }
        if(pins.size()!=anchors)return false;
        stitches.resize(supports);
        for(auto& v:stitches){
            v={in.read<uint16_t>(),in.read<uint16_t>()};
            if(!in.ok||v.bone>=bones||v.pin>=pins.size())return false;
        }
        points.resize(vertices);
        for(auto& v:points){
            for(auto& a:v.position)a=in.read<int16_t>();
            for(auto& a:v.oct)a=in.read<int16_t>();
            for(auto& a:v.rgb)a=in.read<uint8_t>();
            v.tag=in.read<uint8_t>();
            if(v.layer()>Layer::Garment||v.finish()>6)return false;
            int left=65535;
            for(int j=0;j<v.count();j++){
                v.bone[j]=in.read<uint16_t>();
                const int wt=j==v.count()-1?left:in.read<uint16_t>();
                if(!in.ok||v.bone[j]>=bones+supports||wt<=0||wt>left)return false;
                v.weight[j]=uint16_t(wt);left-=wt;
            }
        }
        // Keep the real low toe and claw samples for ground contact.
        for(size_t i=0;i<points.size();i++){
            const auto p=points[i].rest(unitSize);
            if(p.z<height*.046 && p.y> -height*.17)sole.push_back(uint32_t(i));
        }
        if(sole.empty() || count>in.left)return false;
        indices.resize(count);
        int current=0;
        for(auto& index:indices){
            current+=in.delta();
            if(!in.ok||current<0||size_t(current)>=vertices)return false;
            index=uint32_t(current);
        }
        return in.ok&&!in.left;
    }
    bool load(const uint8_t* bytes,size_t count){
        Skin next;
        if(!bytes||!next.decode({bytes,count}))return false;
        *this=std::move(next);return true;
    }
};
} // namespace ain::people::saurian
