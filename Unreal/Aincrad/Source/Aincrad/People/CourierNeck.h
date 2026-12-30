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
    V centreMm{};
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
        centreMm=centre;
        auto angle=[&](uint16_t i){
            const auto q=piece.points[i].point();
            return std::atan2((q.y-centre.y)/radius.y,(q.x-centre.x)/radius.x);
        };
        std::sort(ids.begin(),ids.end(),[&](uint16_t a,uint16_t b){return angle(a)<angle(b);});
        for(size_t i=0;i<ids.size();++i)
            if(!std::binary_search(exposed.begin(),exposed.end(),key(ids[i],ids[(i+1)%ids.size()])))return;
        rim.reserve(ids.size());
        for(auto i:ids){auto a=angle(i);rim.push_back({i,std::cos(a),std::sin(a)});}
    }
    // The collar and skin use the same curve between skull and torso.
    static V axis(const BodyPose& pose,V a,double t){
        const V lower=pose.neck+pose.chest.world({0,.002,-.029})*pose.scale;
        const double reach=std::clamp(dot(a-lower,pose.chest.z),.045,.21);
        const V c1=a-pose.skull.z*(reach*.33),c2=lower+pose.chest.z*(reach*.30);
        const double u=1.-t;
        return a*(u*u*u)+c1*(3*t*u*u)+c2*(3*t*t*u)+lower*(t*t*t);
    }
    void extend(Mesh& mesh,uint32_t first,const BodyPose& pose,Local role,bool fine)const{
        if(rim.empty())return;
        const auto& size=dimensions[int(role)];
        const uint32_t n=uint32_t(rim.size()),rings=fine?8u:6u;
        const auto added=uint32_t(mesh.vertices.size());
        auto index=[&](uint32_t row,uint32_t u){
            return row?added+(row-1)*n+u:first+rim[u].id;
        };
        const V lower=pose.neck+pose.chest.world({0,.002,-.029})*pose.scale;
        mesh.vertices.reserve(added+rings*n);
        mesh.indices.reserve(mesh.indices.size()+6*n*rings);
        for(uint32_t j=1;j<=rings;++j){
            const double v=double(j)/rings;
            for(uint32_t i=0;i<n;++i){
                const Site& site=rim[i];
                Vertex base=mesh.vertices[index(0,i)];
                // Start at the actual posed ring, with its changes from AF
                // and expression. End inside the shirt. Tangents follow the
                // skull and chest, so turning does not slide either seam.
                const V a=base.position;
                const V radial={site.x*size.neckX,site.y*size.neckY,0};
                const V finish=lower+pose.chest.world({radial.x*1.14,radial.y*1.12,0});
                const double reach=std::clamp(dot(a-finish,pose.chest.z),.045,.21);
                const V c1=a-pose.skull.z*(reach*.33)-pose.skull.world(radial)*.08;
                const V c2=finish+pose.chest.z*(reach*.30)-pose.chest.world(radial)*.31;
                const double u=1.-v;
                const double scm=gauss((std::abs(site.x)-(.88-.58*v))/.18)*std::max(site.y,0.);
                base.position=a*(u*u*u)+c1*(3*v*u*u)+c2*(3*v*v*u)+finish*(v*v*v)
                              +pose.chest.world(radial)*(.20*scm*u*v);
                base.normal=pose.chest.world({site.x,site.y,0});
                base.color=tailoring::tint(base.color,.98+.05*v);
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
