#pragma once
#include "Play.h"

namespace ain::people::town {
inline V home(const play::Session& s,int index){
    // The witness is the saved actor. Its salvage route and inventory live in
    // Session. Market stalls keep their world marks. The courier is on dry
    // ground to the right of spawn, outside the straight approach to the boar.
    constexpr V market[]={{72.94,-4789,0},{68.7,-4788.4,0},{72.94,-4771.5,0},
                          {68.7,-4770.9,0},{72.1,-4754,0},{68.7,-4753.4,0}};
    if(index==7)return {2.4,2.8,0};
    if(index>0 && index<=6)return market[index-1]-play::origin;
    auto point=s.kept.witness;
    if(s.sim.water(point))point.x=std::max(point.x,-2.43);
    return point;
}
inline V mark(const play::Session& s,int index){
    if(index>=0 && index<int(s.sim.residents.size()) && s.sim.residents[index].displaced)
        return s.sim.residents[index].foot;
    return home(s,index);
}
// Compare the waist capsule with the nearest obstacle. Residents can be the
// actual aim point, including when no destructible wall stands behind them.
inline bool intercept(const play::Session& s,V start,V direction,double limit,V& point){
    bool found=false;
    for(int i=0;i<int(s.sim.residents.size());i++){
        if(s.sim.residents[i].dead())continue;
        const auto base=mark(s,i);
        const double along=dot(base+play::Z*.86-start,direction);
        if(along<.21 || along>=limit)continue;
        const V q=start+direction*along;
        if(length(q-play::closest(q,base+play::Z*.27,base+play::Z*1.49))>.29)continue;
        point=q;limit=along;found=true;
    }
    return found;
}
}
