#pragma once
#include "Figure.h"
#include <string_view>
namespace af {
// One coherent set of rest proportions and live controls. Use apply() to
// validate correlated edits (stature, arm span) before publishing the result.
struct CharacterAdjuster {
    Figure body{};
    float tail=1,mood=0,compliance=1,damping=.34f,support=.24f,pressMm=20,pitchDeg=78,ipdMm=63;
    struct Change {std::string_view id;float value;};
    static constexpr int version=1;
    CharacterAdjuster(){
#define AF_CONTROL(key,target,label,lo,hi,step,initial,unit,section) target=float(initial);
#include "CharacterControls.def"
#undef AF_CONTROL
        body.dressed=false;
    }
    bool assign(std::string_view name,float value){
#define AF_CONTROL(key,target,label,lo,hi,step,initial,unit,section) \
        if(name==key){if(!(value>=float(lo)&&value<=float(hi)))return false;target=value;return true;}
#include "CharacterControls.def"
#undef AF_CONTROL
        return false;
    }
    bool valid()const{
#define AF_CONTROL(key,target,label,lo,hi,step,initial,unit,section) if(!(target>=float(lo)&&target<=float(hi)))return false;
#include "CharacterControls.def"
#undef AF_CONTROL
        return body.valid();
    }
    bool apply(std::initializer_list<Change> edits){
        auto copy=*this;
        for(auto change:edits)if(!copy.assign(change.id,change.value))return false;
        if(!copy.valid())return false;
        *this=copy;return true;
    }
};
}
