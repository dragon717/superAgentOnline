#pragma once
#include "Play/Draw.h"
#include "Play/FieldSound.h"
#include <cassert>
#include <iostream>
#include <string>
#include <vector>
#include <map>

namespace field=ain::play;
using field::Sound;
using ain::V;

// The event consumer uses the same pointer access for either UE bank.
using USoundBase=const char;
struct Wave {
    USoundBase* name;
    Wave(USoundBase* key=nullptr):name(key){}
    USoundBase* Get()const{return name;}
    explicit operator bool()const{return name!=nullptr;}
};
struct Bank:std::vector<Wave> {
    bool IsValidIndex(int n)const{return n>=0 && size_t(n)<size();}
};
struct Played {
    std::string name="-";
    float gain=0,pitch=1;
    bool spatial=false;
};
struct Endpoint {
    Bank Library,ImpactLibrary;
    field::audio::Picker Sounds;
    uint64_t Heard=0;
    std::map<uint64_t,Played> calls;
    explicit Endpoint(bool regularAvailable=true,bool oldAvailable=true){
        for(int i=0;i<field::audio::cueCount;i++){
            auto clips=field::audio::clips(Sound(i));
            for(auto key:clips.files)Library.push_back(regularAvailable?key:nullptr);
        }
        for(auto* key:field::audio::legacy)ImpactLibrary.push_back(oldAvailable?key:nullptr);
    }
    struct UGameplayStatics {
        static void PlaySoundAtLocation(Endpoint* p,const char* key,V,float gain,float pitch){
            assert(!p->calls.count(p->Heard));
            p->calls[p->Heard]={key,gain,pitch,true};
        }
        static void PlaySound2D(Endpoint* p,const char* key,float gain){
            assert(!p->calls.count(p->Heard));
            p->calls[p->Heard]={key,gain,1,false};
        }
    };
    static V FieldCM(V p){return {p.y*100,p.x*100,p.z*100};}
    void regular(const field::Session& S){
        auto& L=*this;
#undef AINCRAD_VISIONOS
#define AINCRAD_VISIONOS 0
#include "dispatch.inl"
    }
    void vision(const field::Session& S){
        auto& L=*this;
#undef AINCRAD_VISIONOS
#define AINCRAD_VISIONOS 1
#include "dispatch.inl"
    }
};
