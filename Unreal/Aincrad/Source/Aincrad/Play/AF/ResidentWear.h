#pragma once
#include "../../../../Plugins/AetherForge/CoreLib/include/af/Workwear.h"
#include "ResidentCards.h"
#include <string_view>
namespace ain::afedit {
inline constexpr af::garment::Workwear patterns[]={
#define AF_CUT(key,roll,hem,boot,ease,sleeve,trouser,leather,body,trim,...) \
    {key,roll,hem,boot,ease,af::garment::srgb(sleeve),af::garment::srgb(trouser), \
        af::garment::srgb(leather),af::garment::srgb(body),af::garment::srgb(trim),__VA_ARGS__},
#include "ResidentWear.inl"
#undef AF_CUT
};
constexpr auto bindWorkwear(){
    std::array<const af::garment::Workwear*,residents.size()> bindings{};
    for(unsigned i=0;i<residents.size();++i){
        for(const auto& pattern:patterns){
            if(std::string_view(residents[i].pattern)!=pattern.name)continue;
            if(bindings[i]||!pattern.valid())return decltype(bindings){};
            bindings[i]=&pattern;
        }
    }
    return bindings;
}
inline constexpr auto workwear=bindWorkwear();
static_assert([](){for(auto p:workwear)if(!p)return false;return true;}(),
              "Every AF resident needs one valid occupational cut");
}
