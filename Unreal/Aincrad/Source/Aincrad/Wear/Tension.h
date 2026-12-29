#pragma once
#include "Pattern.h"
namespace ain::wear {
// Limit only extension. A fold must be able to shorten a projected edge.
// Weld the duplicate seam vertices before projection so that pulling one
// panel transfers load immediately to its neighbour.
struct Tension {
    struct Bound {unsigned i,j;double span,a,b;};
    std::vector<Bound> bounds;
    std::vector<std::pair<unsigned,unsigned>> joins;
    void build(const Pattern& p,double ratio,bool hanging=true){
        std::vector<unsigned> master;
        for(unsigned i=0;i<p.vertices.size();++i)master.push_back(i);
        bounds.clear();joins.clear();
        for(const auto& e:p.links)if(e.type==EdgeKind::Stitch){
            master[e.b]=e.a;joins.emplace_back(e.a,e.b);
        }
        for(const auto& e:p.links)if(e.type==EdgeKind::Warp||e.type==EdgeKind::Weft){
            const auto i=master[e.a],j=master[e.b];
            // A hanging column carries all the mass below it. Bias load
            // propagation towards the free hem, but allow contact to feed back.
            const bool downward=hanging && e.type==EdgeKind::Warp && p.vertices[i].v<p.vertices[j].v;
            const double a=p.vertices[i].mobile*(downward?.085:1.),b=p.vertices[j].mobile;
            if(a+b>0.)bounds.push_back({i,j,e.natural*ratio,a/(a+b),b/(a+b)});
        }
    }
    double sweep(std::vector<V>& x,bool reverse,double gain=1.)const{
        double worst=0.;
        for(size_t k=0;k<bounds.size();k++){
            const auto& e=bounds[reverse?bounds.size()-1-k:k];
            const V d=x[e.j]-x[e.i];
            const double l2=dot(d,d);
            if(l2<=e.span*e.span)continue;
            const double len=std::sqrt(l2);
            const V correction=d*((len-e.span)*gain/len);
            x[e.i]=x[e.i]+correction*e.a;
            x[e.j]=x[e.j]-correction*e.b;
            worst=std::max(worst,len-e.span);
        }
        for(auto seam:joins)x[seam.second]=x[seam.first];
        return worst;
    }
};
}
