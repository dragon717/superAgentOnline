#pragma once
#include "Pattern.h"
#include <array>
#include <vector>

namespace ain::wear {
// Constraints for a render surface carried by a coarser cloth. All input
// positions are rest metres. A probe names the same four nodes and weights
// as the renderer. Seams may map several logical nodes to one variable.
struct LayerContact {
    static constexpr int sections=64,planes=48;
    struct Probe {
        V rest{};
        std::array<unsigned,4> node{};
        std::array<double,4> weight{};
        int direction=0;
        double reserve=0.;
    };
    struct Obstacle {
        V normal{},right{},up{},low{},high{};
        double correction(V p)const{
            // Only the inward face of a side bag bears against the dress.
            const double x=dot(p,right),z=dot(p,up);
            if(x<low.x-.004||x>high.x+.004||z<low.z-.004||z>high.z+.004)return 0.;
            return std::max(0.,dot(p,normal)-low.y+.003);
        }
    } bag;
    std::array<V,planes> axis{};
    std::array<std::array<double,planes>,sections> support{};
    struct Span {unsigned a,b;double length,share;};
    std::vector<Span> stencil;
    std::vector<Probe> probes;
    std::vector<unsigned> master;
    std::vector<double> free;
    double bottom=0.,top=0.,scale=0.,peak=0.,residual=0.;
    unsigned corrections=0;

    int level(double z)const{return std::clamp(int((z-bottom)*scale+.5),0,sections-1);}
    void prepare(const std::vector<V>& surface,const Pattern& garment){
        bottom=top=surface.front().z;
        for(auto p:surface){bottom=std::min(bottom,p.z);top=std::max(top,p.z);}
        scale=(sections-1)/std::max(.001,top-bottom);
        for(int i=0;i<planes;i++){
            double a=2.*pi*i/planes;
            axis[i]={std::cos(a),std::sin(a),0};
        }
        for(auto& row:support)row.fill(-1.e6);
        for(const auto& p:surface){
            auto& row=support[level(p.z)];
            for(int i=0;i<planes;++i)row[i]=std::max(row[i],dot(axis[i],p));
        }
        // Interpolate over missing low-resolution rings, then include both
        // ends of a sloping triangle around each slice.
        int first=0;
        for(int j=1;j<sections;++j)if(support[j][0]>-1.e5){
            for(int k=first+1;k<j;k++){
                double t=double(k-first)/(j-first);
                for(int i=0;i<planes;++i)
                    support[k][i]=support[first][i]+t*(support[j][i]-support[first][i]);
            }
            first=j;
        }
        auto previous=support.front();
        for(int j=0;j<sections;++j){
            const auto current=support[j];
            const auto& next=support[std::min(j+1,sections-1)];
            for(int i=0;i<planes;++i)support[j][i]=std::max({previous[i],current[i],next[i]});
            previous=current;
        }
        master.resize(garment.vertices.size());free.resize(master.size());
        for(unsigned i=0;i<master.size();++i){
            master[i]=i;
            free[i]=garment.vertices[i].mobile;
        }
        for(auto& e:garment.links)if(e.type==EdgeKind::Stitch)master[e.b]=e.a;
        stencil.clear();
        for(auto& e:garment.links)if(e.type==EdgeKind::Warp||e.type==EdgeKind::Weft){
            const auto a=master[e.a],b=master[e.b];
            if(free[a]+free[b]>0.)stencil.push_back({a,b,e.natural,free[a]/(free[a]+free[b])});
        }
        for(auto& p:probes){
            for(auto& id:p.node)id=master[id];
            double best=-1.e6;
            const auto& row=support[level(p.rest.z)];
            for(int i=0;i<planes;i++){
                const double d=dot(p.rest,axis[i])-row[i];
                if(d>best){best=d;p.direction=i;}
            }
            p.reserve=std::clamp(best,.0,.0035);
        }
    }
    V correction(const Probe& sample,V p)const{
        double squeeze=bag.correction(p);
        if(squeeze>0.)return -bag.normal*squeeze;
        if(p.z>top+.003 || p.z<bottom-.003)return {};
        const auto& row=support[level(p.z)];
        // Tangential slip changes the supporting plane. Test the original
        // direction first, then find the closest open side of this section.
        int k=sample.direction;
        double best=dot(p,axis[k])-row[k];
        if(best>=sample.reserve)return {};
        for(int i=0;i<planes;i++){
            const double d=dot(p,axis[i])-row[i];
            if(d>=sample.reserve)return {};
            if(d>best){k=i;best=d;}
        }
        return axis[k]*(sample.reserve-best);
    }
    double sweep(std::vector<V>& offsets,bool reverse,bool audit=false){
        double worst=0.;
        for(size_t j=0;j<probes.size();j++){
            const auto& p=probes[reverse?probes.size()-1-j:j];
            V x=p.rest;
            for(int i=0;i<4;i++)x=x+offsets[p.node[i]]*p.weight[i];
            V delta=correction(p,x);
            double d2=dot(delta,delta);
            if(d2<1.e-16)continue;
            worst=std::max(worst,d2);
            if(audit)continue;
            double inv=0.;
            for(int i=0;i<4;i++)inv+=free[p.node[i]]*p.weight[i]*p.weight[i];
            if(inv<1.e-10)continue;
            for(int i=0;i<4;i++){
                const auto k=p.node[i];
                offsets[k]=offsets[k]+delta*(free[k]*p.weight[i]/inv);
            }
            ++corrections;
        }
        for(size_t i=0;i<master.size();i++)if(master[i]!=i)offsets[i]=offsets[master[i]];
        return std::sqrt(worst);
    }
    // In a double layer the two render meshes share the same interpolated
    // displacement field. Bound its local slope, not the travel of the
    // whole hem, so an obstacle cannot fold one wall through the other.
    double smooth(std::vector<V>& offsets,bool reverse)const{
        constexpr double slope=.8;
        double peak2=0.;
        for(size_t j=0;j<stencil.size();j++){
            const Span& e=stencil[reverse?stencil.size()-1-j:j];
            const V v=offsets[e.b]-offsets[e.a];
            const double limit=e.length*slope,d2=dot(v,v);
            if(d2<=limit*limit)continue;
            const double length=std::sqrt(d2);
            const V excess=v*((length-limit)/length);
            offsets[e.a]=offsets[e.a]+excess*e.share;
            offsets[e.b]=offsets[e.b]-excess*(1.-e.share);
            peak2=std::max(peak2,dot(excess,excess));
        }
        return std::sqrt(peak2);
    }
    void project(std::vector<V>& offsets){
        if(probes.empty())return;
        for(int i=0;i<6;i++){
            const double gradient=smooth(offsets,i%2);
            const double d=sweep(offsets,i%2);
            peak=std::max(peak,d);
            if(d<1.e-8&&gradient<.00002)return;
            if(std::max(gradient,d)<.00002)break;
        }
        residual=std::max(residual,sweep(offsets,false,true));
    }
};
} // namespace ain::wear
