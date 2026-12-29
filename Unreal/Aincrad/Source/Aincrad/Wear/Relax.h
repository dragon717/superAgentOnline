#pragma once
#include "Pattern.h"
#include "../Deform/NeDO.h"
// Derived from the field-coat NeDO distillation (Apache-2.0, Design/Licenses/NeDO-LICENSE.txt).
// SAO retrains the update on both cloth and rods. Pinned vertices are boundary
// conditions. A soft proposal cannot undo a closed seam or supply kinetic energy.
namespace ain::wear {
inline V bounded(V d,double radius){return nedo::limit(d,radius);}
struct Relax {
    struct Node : nedo::History<V> {
        V gradient{},near{},step{};
        double diag=0;
        unsigned count=0;
    };
    std::vector<Node> state;
    unsigned trials=0,accepted=0;
    double work=0.,energySaved=0.;
    void reset(const Pattern& cut){
        state.assign(cut.vertices.size(),Node{});trials=accepted=0;work=energySaved=0.;
    }
    static double stiffness(EdgeKind kind){
        constexpr double k[]={1.,.8,.32,.14,1.};
        return k[unsigned(kind)];
    }
    bool apply(const Pattern& p,std::vector<V>& pos,double trust=.0026,bool tensionOnly=false){
        constexpr double inertia=.1;
        work=0;
        double total=0;
        for(auto& a:state){
            a.gradient={};a.near={};a.step={};a.diag=inertia;a.count=0;
        }
        for(const auto& l:p.links){
            if(tensionOnly && (l.type==EdgeKind::Bias||l.type==EdgeKind::Bend))continue;
            auto& a=state[l.a];auto& b=state[l.b];
            V d=pos[l.a]-pos[l.b];
            double len=length(d),k=stiffness(l.type);
            ++a.count;++b.count;
            if(tensionOnly && len<=l.natural)continue;
            total+=k*(len-l.natural)*(len-l.natural);
            V u=d*(k*(1.-l.natural/std::max(.0000001,len)));
            a.gradient=a.gradient+u;b.gradient=b.gradient-u;
            a.diag+=k;b.diag+=k;
        }
        double q2=0.;int free=0;
        for(size_t i=0;i<pos.size();i++){
            auto& a=state[i];a.gradient=a.gradient*(p.vertices[i].mobile/a.diag);
            q2+=dot(a.gradient,a.gradient);
            if(p.vertices[i].mobile>0)++free;
        }
        const double scale=std::sqrt(q2/std::max(1,free*3));
        if(scale<.0000005){
            for(auto& a:state){a.last={};a.applied={};}
            return false;
        }
        for(const auto& l:p.links){
            if(tensionOnly && (l.type==EdgeKind::Bias||l.type==EdgeKind::Bend))continue;
            auto& a=state[l.a];auto& b=state[l.b];
            a.near=a.near+b.gradient;b.near=b.near+a.gradient;
        }
        double motion=0.;
        for(size_t i=0;i<pos.size();i++)if(p.vertices[i].mobile>0. && dot(state[i].gradient,state[i].gradient)>1.e-24){
            auto& a=state[i];
            a.step=a.propose(a.gradient,a.near/std::max(1u,a.count),scale,trust);
            if(dot(a.step,a.gradient)>=0)a.step={};
            motion+=dot(a.step,a.step);
        }
        ++trials;
        double gain=0.,saved=0.;
        for(double factor:{1.,.5,.25}){
            double target=inertia*motion*factor*factor;
            for(const auto& l:p.links){
                if(tensionOnly && (l.type==EdgeKind::Bias||l.type==EdgeKind::Bend))continue;
                V d=pos[l.a]-pos[l.b]+(state[l.a].step-state[l.b].step)*factor;
                double strain=length(d)-l.natural;
                if(!tensionOnly || strain>0)target+=stiffness(l.type)*strain*strain;
            }
            if(target<total){gain=factor;saved=total-target;break;}
        }
        for(size_t i=0;i<pos.size();i++){
            auto& a=state[i];
            const auto move=a.step*gain;
            a.commit(a.gradient,move,scale);
            if(gain){pos[i]=pos[i]+move;work+=length(move);}
        }
        if(gain){++accepted;energySaved+=saved;}
        return gain>0.;
    }
};
}
