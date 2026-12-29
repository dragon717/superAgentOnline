#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace ain::play {
// Per-device controls, deliberately independent of the v6 adventure save.
struct SpatialSettings {
    double blur=3.,blurMix=.82,refraction=1.,thickness=1.,response=1.;
    // The world shares one setup. 0.5 roughness keeps the source material;
    // a relative multiplier of 1 preserves the authored response.
    double roughness=.50,fresnel=.72,ambient=1.12,scatter=1.,contact=.94;
    double rake=.50,occlusion=1.,rim=.73,air=1.46;
#define SAO_ENV(key,defaultValue,lo,hi,step,click,unit,cn,tw,en) double key=defaultValue;
#include "EnvironmentRows.inl"
#undef SAO_ENV
    bool reducedCloudSampling=false; // desktop render policy, not a new GM rail
    double sensitivity=1.;
    double reach=.48,duration=2.35;
    bool bones=false,diagnostics=false,guide=true,direct=true,reduceMotion=false,contacts=false;
    static double safe(double x,double lo,double hi,double fallback){
        return std::isfinite(x)?std::clamp(x,lo,hi):fallback;
    }
    void clamp(){
        sensitivity=safe(sensitivity,.5,2.,1.);
        blur=safe(blur,0.,8.,3.);blurMix=safe(blurMix,0.,1.,.82);
        refraction=safe(refraction,0.,1.6,1.);thickness=safe(thickness,.55,1.55,1.);
        response=safe(response,.35,1.5,1.);reach=safe(reach,.36,.58,.48);
        duration=safe(duration,.8,4.5,2.35);
        roughness=safe(roughness,0,1,.5);fresnel=safe(fresnel,0,2,.72);
        ambient=safe(ambient,0,2,1.12);scatter=safe(scatter,0,2,1);contact=safe(contact,0,1,.94);
        rake=safe(rake,0,1,.50);occlusion=safe(occlusion,0,1,1);
        rim=safe(rim,0,2,.73);air=safe(air,0,3,1.46);
#define SAO_ENV(key,defaultValue,lo,hi,step,click,unit,cn,tw,en) key=safe(key,lo,hi,defaultValue);
#include "EnvironmentRows.inl"
#undef SAO_ENV
    }
};
// One range per property for the game slider, buttons, and live readout.
struct SettingRange {
    double SpatialSettings::*member;
    double lo,hi,quantum,nudge;
    double amount(const SpatialSettings& p)const{return std::clamp((p.*member-lo)/(hi-lo),0.,1.);}
    double value(double raw)const{
        return std::clamp(lo+std::round((raw-lo)/quantum)*quantum,lo,hi);
    }
    bool set(SpatialSettings& p,double amount)const{
        if(!std::isfinite(amount))return false;
        const double v=value(lo+std::clamp(amount,0.,1.)*(hi-lo));
        if(std::abs(v-p.*member)<.00001)return false;
        p.*member=v;return true;
    }
};
inline constexpr int surfaceTab=4,lightingTab=5,giantTab=6,environmentTab=8;
inline constexpr bool worldTab(int tab){return tab==surfaceTab || tab==lightingTab;}
inline constexpr bool worldRail(int id){return id>=121 && id<=125;}
inline constexpr int worldRows=5;
inline constexpr const char* worldKeys[]={
    "Roughness","Fresnel","Ambient","Scatter","Contact","Rake","Occlusion","Rim","Air"
};
inline constexpr int worldCount=int(sizeof(worldKeys)/sizeof(worldKeys[0]));
inline constexpr int worldRowCount(int tab){return tab==lightingTab?worldCount-worldRows:worldRows;}
inline SettingRange rangeFor(int tab,int row){
    using S=SpatialSettings;
    constexpr SettingRange ranges[]={
        {&S::blur,0,8,.1,.5},{&S::blurMix,0,1,.01,.1},{&S::refraction,0,1.6,.01,.1},
        {&S::thickness,.55,1.55,.01,.1},{&S::response,.35,1.5,.01,.1},
        {&S::reach,.36,.58,.01,.02},{&S::sensitivity,.5,2.,.01,.10},
        {&S::duration,.8,4.5,.05,.15},
        {&S::roughness,0,1,.01,.05},{&S::fresnel,0,2,.01,.10},{&S::ambient,0,2,.01,.10},
        {&S::scatter,0,2,.01,.10},{&S::contact,0,1,.01,.05},
        {&S::rake,0,1,.01,.05},{&S::occlusion,0,1,.01,.05},
        {&S::rim,0,2,.01,.10},{&S::air,0,3,.01,.10}};
    if(worldTab(tab))return ranges[8+(tab-surfaceTab)*worldRows+std::clamp(row,0,worldRowCount(tab)-1)];
    return ranges[tab==0?std::clamp(row,0,4):tab==1?5+std::clamp(row,0,1):7];
}
enum class EnvUnit { Percent,Angle,DecimalAngle,Kelvin,Ev,Cm,Metre,Fraction,Mps,Second,Fps };
struct EnvParameter {
    const char* key;
    SettingRange range;
    EnvUnit unit;
    const char* cn;
    const char* tw;
    const char* en;
};
inline constexpr EnvParameter environmentParameters[]={
#define SAO_ENV(key,d,lo,hi,step,click,unit,cn,tw,en) {#key,{&SpatialSettings::key,lo,hi,step,click},EnvUnit::unit,cn,tw,en},
#include "EnvironmentRows.inl"
#undef SAO_ENV
};
inline constexpr int environmentCount=int(sizeof(environmentParameters)/sizeof(EnvParameter));
inline constexpr int environmentPages=environmentCount/worldRows;
static_assert(environmentPages==10 && environmentCount==environmentPages*worldRows);
inline const EnvParameter& environmentRow(int page,int row){
    return environmentParameters[std::clamp(page,0,environmentPages-1)*worldRows+std::clamp(row,0,worldRows-1)];
}
inline void resetClimate(SpatialSettings& p,bool original){
    p.reducedCloudSampling=false;
    const SpatialSettings ref;
    for(int i=0;i<worldCount+environmentCount;++i){
        auto m=i<worldCount?rangeFor(surfaceTab+i/worldRows,i%worldRows).member:
            environmentParameters[i-worldCount].range.member;
        p.*m=ref.*m;
    }
    if(original){
        p.rake=.18;p.ambient=p.fresnel=p.air=p.rim=p.skyGain=1.;p.contact=.65;
        p.canopy=0.;p.leafChroma=p.leafValue=p.transmission=1.;
        p.shadowReach=environmentRow(3,4).range.hi>40.?180.:19.;p.fogReach=115;
    }
}
// This preset only changes the rendering budget. Movement, combat, scale,
// colour and wind speed use the same simulation at every quality setting.
inline void lighterEnvironment(SpatialSettings& p){
    const bool desktop=environmentRow(3,4).range.hi>40.;
    p.shadowReach=desktop?65.:14.;p.fogReach=55.;p.leafReach=.72;
    // The Mac mesh LODs keep a sparse fringe beyond the main grass bed.
    // Mobile uses its original patch budget and forward renderer.
    p.groundReach=desktop?.90:.62;
    p.poseRate=30.;p.windReach=48.;p.reducedCloudSampling=true;
}
template<class Settings,class Apply>
inline void eachWorldSetting(Settings& params,Apply fn){
    for(int i=0;i<worldCount;++i)
        fn(worldKeys[i],params.*(rangeFor(surfaceTab+i/worldRows,i%worldRows).member));
    for(const auto& row:environmentParameters)fn(row.key,params.*(row.range.member));
}
}
