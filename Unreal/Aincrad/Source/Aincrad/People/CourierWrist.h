#pragma once
#include "People/Performance.h"
#include "People/HandRig.h"

namespace ain::people {
// On a bare wrist the skinned hand ends in a slanted, open boundary.
// Recover its links once at load; the extension shares the original ring.
struct CourierWrist {
    std::vector<std::pair<unsigned,unsigned>> edge,outline;
    handrig::Rig reduced;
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
        // Collapse one adjacent ring at a time in rest space. The
        // representative is an actual skinned vertex, retaining all its
        // weights. Never fuse different digits just because they touch.
        reduced={};reduced.rest=rig.rest;reduced.restElbow=rig.restElbow;reduced.left=rig.left;
        std::vector<unsigned> index(rig.src.size(),~0u);
        auto collect=[&](unsigned vertex){
            if(index[vertex]!=~0u)return index[vertex];
            auto point=rig.src[vertex];
            const auto first=rig.weights.begin()+point.start;
            point.start=unsigned(reduced.weights.size());
            reduced.weights.insert(reduced.weights.end(),first,first+point.count);
            index[vertex]=unsigned(reduced.src.size());
            reduced.src.push_back(point);
            return index[vertex];
        };
        outline.clear();
        for(auto [a,b]:edge)outline.push_back({collect(a),collect(b)});
        std::vector<std::vector<unsigned>> neighbours(rig.src.size());
        for(size_t i=0;i<rig.indices.size();i+=3)for(unsigned k=0;k<3;++k){
            const auto a=rig.indices[i+k],b=rig.indices[i+(k+1)%3];
            neighbours[a].push_back(b);neighbours[b].push_back(a);
        }
        for(auto vertex:rig.indices)if(index[vertex]==~0u){
            const auto group=collect(vertex);
            const auto& v=rig.src[vertex].v;
            for(auto k:neighbours[vertex]){
                if(index[k]!=~0u)continue;
                const auto& q=rig.src[k].v;
                const auto d=q.position-v.position;
                if(dot(v.normal,q.normal)>.64f&&dot(d,d)<.0075f*.0075f)index[k]=group;
            }
        }
        for(size_t i=0;i<rig.indices.size();i+=3){
            auto a=index[rig.indices[i]],b=index[rig.indices[i+1]],c=index[rig.indices[i+2]];
            if(a!=b&&b!=c&&a!=c)reduced.indices.insert(reduced.indices.end(),{a,b,c});
        }
    }
    void extend(Mesh& mesh,unsigned base,V wrist,V elbow,double scale,double reach=.66,bool distant=false)const{
        const V axis=unit(elbow-wrist);
        const double end=length(elbow-wrist)*reach;
        const auto& boundary=distant?outline:edge;
        const int count=distant?5:9;
        for(auto [a,b]:boundary){
            auto previous=base+a,other=base+b;
            const auto start=mesh.vertices[previous],next=mesh.vertices[other];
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
