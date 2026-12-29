#pragma once
#include "Protection.h"
#include <cstring>

namespace ain::wear {
// Abstract game units. No anatomical injury thresholds, diagnostic inference
// or sex-based damage multipliers. The armour calculation owns HP accounting.
enum class Side : unsigned char { Centre, Left, Right };
enum class Tissue : unsigned char { Skin, Subcutis, Muscle, Skeleton };
// An address travels with a bind-pose vertex. Classifying the animated
// point in world space would make a raised hand indistinguishable from a head.
struct SkinSite {
    Zone zone=Zone::Chest;
    Side side=Side::Centre;
    bool valid()const{return unsigned(zone)<=unsigned(Zone::Head)&&unsigned(side)<=unsigned(Side::Right);}
};
struct ContactAtlas {
    // AFS1 is indexed by the original OBJ vertex. Reject stale topology,
    // invalid calibration and unbound accessories before any gameplay call.
    static bool read(const uint8_t* data,size_t bytes,uint32_t vertices,uint32_t vertex,SkinSite& site,float& soft){
        if(!data||vertex>=vertices||bytes<12||uint64_t(bytes)!=12+uint64_t(vertices)*2)return false;
        auto word=[&](size_t o){
            return uint32_t(data[o])|(uint32_t(data[o+1])<<8)|(uint32_t(data[o+2])<<16)|(uint32_t(data[o+3])<<24);
        };
        if(word(0)!=0x31534641u||word(4)!=vertices)return false;
        uint32_t raw=word(8);float factor;
        static_assert(sizeof(raw)==sizeof(factor));
        std::memcpy(&factor,&raw,sizeof(raw));
        size_t off=12+size_t(vertex)*2;
        SkinSite found{Zone(data[off]),Side(data[off+1])};
        if(!(factor>=.6f&&factor<=1.45f)||!found.valid())return false;
        site=found;soft=factor;return true;
    }
    // Input is the neutral wearer frame in millimetres, X wearer-right,
    // Y anterior, Z up. The caller supplies measured body landmarks.
    template<class Shape>static SkinSite locate(const Shape& f,double x,double y,double z){
        Side side=x>12?Side::Right:x< -12?Side::Left:Side::Centre;
        const double radius=std::abs(x),arm=f.shoulder(),hip=f.hip(),knee=f.knee();
        const double shoulderX=f.reach(117.57f);
        if(z>arm+61.)return {Zone::Head,side};
        if(std::abs(z-arm)<86.&&radius>shoulderX*.9){
            if(radius>=f.wrist())return {Zone::Hand,side};
            if(std::abs(radius-f.elbow())<32.)return {Zone::Elbow,side};
            return {radius<f.elbow()?Zone::Shoulder:Zone::Forearm,side};
        }
        if(z<knee-34.)return {Zone::Shin,side};
        if(z<knee+34.)return {Zone::Knee,side};
        if(z<hip-63.)return {Zone::Thigh,side};
        if(z<hip+93.)return {Zone::Hip,side};
        if(radius>83*f.frame&&std::abs(y-16.)<77.)return {Zone::Flank,side};
        return {y<0?Zone::Back:Zone::Chest,side};
    }
};
struct TissueProfile {
    double skin,soft,muscle,bone;
};
struct Afference {
    double touch=1,nociception=1,perception=1;
};
struct SensoryEvent {
    Zone zone=Zone::Chest;
    Side side=Side::Centre;
    std::array<double,4> load{};
    double touch=0,nociceptive=0,pain=0;
    bool felt=false,painful=false;
    double received()const{return load[0]+load[1]+load[2]+load[3];}
};
struct SensoryMap {
    static constexpr size_t count=size_t(Zone::Head)+1;
    // A character may have reduced touch with intact nociception, or the
    // converse. A mechanical signal is not a claim about conscious pain.
    std::array<Afference,3*count> pathways{};
    double softScale=1;
    static constexpr size_t route(Zone z,Side side){return 3*size_t(z)+size_t(side);}
    static TissueProfile layers(Zone zone){
        switch(zone){
        case Zone::Chest:case Zone::Back:case Zone::Flank:return {1,2.1,2.2,1.7};
        case Zone::Hip:case Zone::Thigh:case Zone::Shoulder:return {1,2.3,3.1,1.1};
        case Zone::Forearm:case Zone::Shin:return {1,1.4,2.4,1.7};
        default:return {1,1.2,1.5,2.4};
        }
    }
    static double bounded(double x){return std::isfinite(x)?std::clamp(x,0.,1.):0.;}
    SensoryEvent sample(Impact hit,Side side=Side::Centre,double pressure=0.)const{
        SensoryEvent event;
        if(size_t(hit.zone)>=count||size_t(side)>2)return event;
        event.zone=hit.zone;event.side=side;
        const auto& nerve=pathways[route(hit.zone,side)];
        auto tissue=layers(hit.zone);
        tissue.soft*=std::clamp(std::isfinite(softScale)?softScale:1.,.45,1.85);
        const double force=std::isfinite(hit.received)?std::max(0.,hit.received):0.;
        const double total=tissue.skin+tissue.soft+tissue.muscle+tissue.bone;
        event.load={force*tissue.skin/total,force*tissue.soft/total,force*tissue.muscle/total,force*tissue.bone/total};
        // The delivered pulse and surface pressure are separate. Light touch
        // can be noticed even when no damage was delivered.
        event.touch=bounded(nerve.touch)*std::max(bounded(pressure),bounded(force/7.));
        const double signal=(event.load[0]+.53*event.load[1]+.75*event.load[2]+.72*event.load[3])/12.;
        event.nociceptive=bounded(nerve.nociception)*bounded(signal);
        event.pain=bounded(nerve.perception)*ease(event.nociceptive);
        event.felt=event.touch>.025;event.painful=event.pain>.027;
        return event;
    }
};
}
