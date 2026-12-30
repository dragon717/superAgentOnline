#pragma once
#include "People/TownStyle.h"
#include <algorithm>
#include <vector>
#include <cmath>
namespace ain::people::town {
// The AF head keeps an irregular open ring below the jaw. Recover its actual topology once on load.
// The first row of the extension uses the original vertex ids, including their skin attributes.
struct ResidentNeck {
    struct Site {uint16_t id;double x,y;};
    std::vector<Site> rim;
    static uint32_t key(uint16_t a,uint16_t b){
        return (uint32_t(std::min(a,b))<<16)|std::max(a,b);
    }
    template<class Source>void read(const Source& piece,double chin){
        rim.clear();
        std::vector<uint32_t> edges,exposed;
        edges.reserve(1536);
        for(size_t i=0;i+2<piece.triangles.size();i+=3){
            auto* f=piece.triangles.data()+i;
            for(int k=0;k<3;++k){
                auto a=f[k],b=f[(k+1)%3];
                // Only edges lying entirely below the chin can be on the cut.
                if(!piece.points[a].kind&&!piece.points[b].kind&&
                   std::max(piece.points[a].xyz[2],piece.points[b].xyz[2])<(chin-10.)*32.)
                    edges.push_back(key(a,b));
            }
        }
        std::sort(edges.begin(),edges.end());
        std::vector<uint16_t> ids;
        for(size_t i=0,j;i<edges.size();i=j){
            j=i+1;while(j<edges.size()&&edges[j]==edges[i])++j;
            if(j!=i+1)continue;
            auto a=uint16_t(edges[i]>>16),b=uint16_t(edges[i]&65535);
            exposed.push_back(edges[i]);ids.push_back(a);ids.push_back(b);
        }
        std::sort(ids.begin(),ids.end());ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        if(ids.size()<16||ids.size()>256||ids.size()!=exposed.size())return;
        // Derive the neck ellipse from the actual AF cut at this level.
        // A short chin and a long chin can put their edges 28 mm apart.
        V lo=piece.points[ids.front()].point(),hi=lo;
        for(auto i:ids){
            auto q=piece.points[i].point();
            lo.z=std::min(lo.z,q.z);hi.z=std::max(hi.z,q.z);
            lo.x=std::min(lo.x,q.x);lo.y=std::min(lo.y,q.y);
            hi.x=std::max(hi.x,q.x);hi.y=std::max(hi.y,q.y);
        }
        const V centre=(hi+lo)*.5,radius=(hi-lo)*.5;
        if(radius.x<5.||radius.y<5.)return;
        auto angle=[&](uint16_t i){
            const auto q=piece.points[i].point();
            return std::atan2((q.y-centre.y)/radius.y,(q.x-centre.x)/radius.x);
        };
        std::sort(ids.begin(),ids.end(),[&](uint16_t a,uint16_t b){return angle(a)<angle(b);});
        for(size_t i=0;i<ids.size();++i)
            if(!std::binary_search(exposed.begin(),exposed.end(),key(ids[i],ids[(i+1)%ids.size()])))return;
        rim.reserve(ids.size());
        // A horizontal cut can cross consecutive triangles at virtually
        // the same azimuth. Keep their order and assign a distinct arc to
        // each original edge so no side of the first strip collapses.
        std::vector<double> arc(ids.size()+1);
        for(size_t i=0;i<ids.size();i++){
            const V step=piece.points[ids[(i+1)%ids.size()]].point()-piece.points[ids[i]].point();
            const V chord{step.x/radius.x,step.y/radius.y,step.z/std::max(radius.x,radius.y)};
            arc[i+1]=arc[i]+std::max(.003,length(chord));
        }
        double offset=0.;
        for(size_t i=0;i<ids.size();i++)
            offset+=angle(ids[i])-2.*pi*arc[i]/arc.back();
        offset/=double(ids.size());
        for(size_t i=0;i<ids.size();i++){
            const double a=offset+2.*pi*arc[i]/arc.back();
            rim.push_back({ids[i],std::cos(a),std::sin(a)});
        }
    }
    void extend(Mesh& mesh,uint32_t first,const BodyPose& pose,Local role,bool fine)const{
        if(rim.empty())return;
        const ShoulderFrame bind(pose,role);
        const uint32_t n=uint32_t(rim.size()),rings=fine?8u:6u;
        const auto added=uint32_t(mesh.vertices.size());
        auto index=[&](uint32_t row,uint32_t u){
            return row?added+(row-1)*n+u:first+rim[u].id;
        };
        const auto* section=bind.fit.neck;
        mesh.vertices.reserve(added+rings*n);
        mesh.indices.reserve(mesh.indices.size()+6*n*rings);
        for(uint32_t j=1;j<=rings;++j){
            const double v=double(j)/rings;
            const double under=smooth((v-.49)/.51);
            const double h=section[0].height+(section[3].height-section[0].height)*v;
            for(uint32_t i=0;i<n;++i){
                const Site& site=rim[i];
                Vertex base=mesh.vertices[index(0,i)];
                const V joint=bind.section(pose,h,site.x,site.y);
                const V natural=bind.section(pose,section[0].height,site.x,site.y);
                // Carry only the radial residual of the irregular cut.
                // Copying its tangential offset would swap adjacent points
                // on a tight ring during a compound tilt and turn.
                const V direction=bind.axes0.world({site.x,site.y,0.});
                const V correction=direction*dot(base.position-natural,direction);
                const V seated=pose.neck+pose.chest.world({site.x*section[3].radiusX*1.21,
                    site.y*section[3].radiusY*1.16,-.024*pose.scale});
                base.position=tailoring::between(joint+correction*(1.-smooth(v/.66)),seated,under);
                base.normal=direction;
                base.color=tailoring::tint(base.color,.99+.04*v);
                mesh.add(base);
            }
        }
        auto pos=[&](uint32_t j,uint32_t i){return mesh.vertices[index(j,i)].position;};
        for(uint32_t j=0;j<=rings;++j)for(uint32_t i=0;i<n;++i){
            const uint32_t k=(i+1)%n;
            const V across=pos(j,k)-pos(j,(i+n-1)%n);
            const V up=pos(j?j-1:j,i)-pos(std::min(j+1,rings),i);
            auto& v=mesh.vertices[index(j,i)];
            V normal=unit(cross(across,up));
            if(dot(normal,v.normal)<0)normal=-normal;
            if(length(normal)>.95)v.normal=j?normal:unit(v.normal*.78+normal*.22);
            if(j)mesh.quad(index(j-1,i),index(j,i),index(j,k),index(j-1,k));
        }
    }
};
}
