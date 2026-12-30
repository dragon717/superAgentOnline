#pragma once
#include "People/Performance.h"
#include "People/HandRig.h"

namespace ain::people {
// On a bare wrist the skinned hand ends in a slanted, open boundary.
// Recover its links once at load; the extension shares the original ring.
struct CourierWrist {
    std::vector<std::pair<unsigned,unsigned>> edge,outline;
    handrig::Rig rim;
    void read(const handrig::Rig& rig){
        const auto axis=handrig::unit(rig.restElbow-rig.rest[0]);
        auto arm=[&](unsigned i){return dot(rig.src[i].v.position-rig.rest[0],axis)>.022f;};
        std::vector<std::pair<unsigned,unsigned>> sides;
        for(size_t i=0;i<rig.indices.size();i+=3)for(unsigned j=0;j<3;j++){
            auto a=rig.indices[i+j],b=rig.indices[i+(j+1)%3];
            if(arm(a)&&arm(b))sides.push_back({std::min(a,b),std::max(a,b)});
        }
        edge.clear();std::sort(sides.begin(),sides.end());
        for(size_t i=0;i<sides.size();){
            size_t end=i+1;while(end<sides.size()&&sides[end]==sides[i])end++;
            if(end==i+1)edge.push_back(sides[i]);
            i=end;
        }
        // Keep a compact skin of only the open wrist loop. At a distance
        // it follows the same twist, scale and exact attachment coordinates
        // as the dense hand, with no need to skin thousands of palm points.
        rim={};rim.rest=rig.rest;rim.restElbow=rig.restElbow;rim.left=rig.left;
        outline.clear();
        std::vector<unsigned> index(rig.src.size(),~0u);
        auto collect=[&](unsigned vertex){
            if(index[vertex]!=~0u)return index[vertex];
            auto point=rig.src[vertex];
            const auto first=rig.weights.begin()+point.start;
            point.start=unsigned(rim.weights.size());
            rim.weights.insert(rim.weights.end(),first,first+point.count);
            index[vertex]=unsigned(rim.src.size());
            rim.src.push_back(point);
            return index[vertex];
        };
        for(auto [a,b]:edge)outline.push_back({collect(a),collect(b)});
    }
    void extend(Mesh& mesh,unsigned base,V wrist,V elbow,double scale,double reach=.66,bool distant=false)const{
        const V axis=unit(elbow-wrist);
        const double end=length(elbow-wrist)*reach;
        const auto& boundary=distant?outline:edge;
        const int count=distant?5:9;
        for(auto [a,b]:boundary){
            auto previous=base+a,other=base+b;
            const auto start=mesh.vertices[previous],next=mesh.vertices[other];
            if(distant){
                // Return this same elliptical rim into the palm. A straight
                // cylinder of constant radius projects through a bent wrist.
                auto cuff=[&](Vertex v){
                    const V d=v.position-wrist;
                    const V radial=d-axis*dot(d,axis);
                    const V out=unit(radial);
                    v.position=wrist+out*std::min(.017*scale,length(radial)*.79)-axis*(.007*scale);
                    v.normal=unit(v.normal+out);
                    return mesh.add(v);
                };
                const auto x=cuff(start),y=cuff(next);
                V normal=cross(next.position-start.position,mesh.vertices[x].position-start.position);
                if(dot(normal,start.normal)>0.)mesh.quad(previous,other,y,x);
                else mesh.quad(other,previous,x,y);
            }
            auto along=[&](Vertex v,double t){
                const V d=v.position-wrist;
                const double h=dot(d,axis);
                const V radial=d-axis*h;
                const V out=unit(radial);
                const double f=t*t*(2.-t),r=.046*scale;
                v.position=wrist+axis*(h+(end-h)*t)+radial*(1.-f)+out*(r*f);
                v.normal=unit(v.normal*(1.-t)+out*t-axis*(2.*t*(r-length(radial))/end));
                v.surface=SurfaceGroup::Skin;
                return mesh.add(v);
            };
            for(int j=1;j<=count;j++){
                const auto x=along(start,double(j)/count),y=along(next,double(j)/count);
                const auto& p=mesh.vertices[previous];
                const V n=cross(mesh.vertices[other].position-p.position,mesh.vertices[x].position-p.position);
                if(dot(n,p.normal)>0.)mesh.quad(previous,other,y,x);
                else mesh.quad(other,previous,x,y);
                previous=x;other=y;
            }
        }
    }
};
} // namespace ain::people
