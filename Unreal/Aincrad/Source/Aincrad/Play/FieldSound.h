#pragma once
#include "Play.h"

namespace ain::play::audio {
// Cue names remain stable in play traces. These are the actual Sound Wave names.
inline constexpr int width=3;
inline constexpr int cueCount=int(Sound::Foot)+1;
struct Family { Sound cue; const char* files[width]; };
inline constexpr Family families[]={
    {Sound::Touch,  {"gear_tap"}},
    {Sound::Charge, {"grip_draw"}},
    {Sound::Alert,  {"boar_warning"}},
    {Sound::Rush,   {"boar_hooves_a","boar_hooves_b","boar_hooves_c"}},
    {Sound::Block,  {"guard_iron_a","guard_iron_b","guard_iron_c"}},
    {Sound::Hurt,   {"armor_thump_a","armor_thump_b","armor_thump_c"}},
    {Sound::Edge,   {"blade_bind_a","blade_bind_b","blade_bind_c"}},
    {Sound::Hit,    {"strike_body_a","strike_body_b","strike_body_c"}},
    {Sound::Miss,   {"swipe_light"}}
};
inline Family clips(Sound cue) {
    for(const auto& family:families)if(family.cue==cue)return family;
    return {cue,{cueName(cue)}};
}
inline constexpr const char* legacy[]={
    "Legacy_sweep","Legacy_ash","Legacy_collapse","Legacy_rime","Legacy_fault",
    "Legacy_ink","Legacy_lift","Legacy_plunge","Legacy_pearls"
};
// Physical creek impacts share the regular bank on both platforms.
inline constexpr int creekFoley=-7241;
inline float spellPitch(const Event& e,float base){
    if(e.element==Element::Vortex && e.cue==Sound::Wind)return float(.72+.78*e.level);
    if(e.element==Element::Vortex && e.cue==Sound::Rumble)return .82f;
    if(e.element==Element::Cleave){
        if(e.cue==Sound::Arc)return 1.47f;
        if(e.cue==Sound::Swipe)return 1.34f;
        if(e.cue==Sound::Stone)return .78f;
        if(e.cue==Sound::Timber)return 1.12f;
    }
    if(e.element==Element::Physical && (e.cue==Sound::Stone || e.cue==Sound::Timber))
        return float(.88+.13*std::sin(e.serial*3.743));
    return base;
}
// Only these four legacy waves are needed for the two desktop skills.
inline constexpr bool sharedImpact(int index){return index==0 || index==2 || index==5 || index==6;}
inline int legacyIndex(const Event& e) {
    if(e.id==creekFoley)return -1;
    switch(e.cue) {
        case Sound::Swipe:return 0;
        case Sound::Ignition:return 1;
        case Sound::Rumble:return e.id==4?4:2;
        case Sound::Ice:return 3;
        case Sound::Arc:return 5;
        case Sound::Wind:return 6;
        case Sound::Splash:return inPond(e.pos)?7:8;
        default:return -1;
    }
}

// Each family has its own cursor. Interleaved hits, footsteps and UI cannot repeat the last take.
struct Picker {
    struct History { unsigned last=0,used=0; };
    std::array<History,cueCount> history{};
    template<class Bank> int choose(Sound cue,uint64_t serial,const Bank& bank) {
        const int base=int(cue)*width;
        unsigned available=0;
        for(int i=0;i<width;i++)
            if(bank.IsValidIndex(base+i) && bank[base+i])available|=1u<<i;
        if(!available)return -1;
        auto& h=history[int(cue)];
        if(!(available&~h.used))h.used=0;
        unsigned options=available&~h.used;
        if(options&~h.last)options&=~h.last;
        const int offset=h.last ? int((serial^(serial>>3))%width) : 0;
        for(int i=0;i<width;i++){
            const int take=(offset+i)%width;
            if(!(options&(1u<<take)))continue;
            h.last=1u<<take;h.used|=h.last;
            return base+take;
        }
        return -1;
    }
};
} // namespace ain::play::audio
