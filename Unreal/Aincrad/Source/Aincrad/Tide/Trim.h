#pragma once
#include "TideRig.h"
#include "Wear/Panel.h"

namespace ain::tide::rig {
// TIDE v2 preserves the material palette from the AF sculpture. The short
// silk on the side clasps has a body bone but the same flag material slot
// used by the surface baker in Editor/FieldLight/bake_tide.py.
inline bool ribbon(const Point& v){
    return v.w[0]==255&&(v.ids[0]==7||(v.ids[0]==0&&v.ink==0xbd6340));
}
struct Trim {
    struct Bind {uint32_t vertex;float u,v;};
    struct Output {V offset,spin;};
    struct Sheet {
        enum Kind { Beard, Pennant, Streamer };
        Kind kind=Beard;
        std::vector<Bind> skin;
        wear::Panel panel;
        std::vector<Output> output;
        V root{},across{},along{};
        double scale=1.;
        static V pos(const Point& p){return {p.p[0],p.p[1],p.p[2]};}
        void bind(const Mesh& mesh,bool facial){
            V lo{100,100,100},hi=-lo;
            for(auto& ref:skin){
                const auto q=pos(mesh.v[ref.vertex]);
                lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};
                hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};
            }
            const auto span=hi-lo;
            kind=facial?Beard:span.x>span.z?Pennant:Streamer;
            const bool longFlag=kind==Pennant;
            const auto drop=[&](V q){return longFlag?hi.x-q.x:hi.z-q.z;};
            const double reach=std::max(.001,longFlag?span.x:span.z);
            const double anchor=kind==Beard?.285:kind==Pennant?.007:.04;
            auto row=[&](V point){return sat((drop(point)/reach-anchor)/(1.-anchor));};
            V start{},end{};
            double starts=0,ends=0;
            for(auto& ref:skin){
                const V q=pos(mesh.v[ref.vertex]);
                if(row(q)<.055){start=start+q;++starts;}
                if(row(q)>.934){end=end+q;++ends;}
            }
            start=start/std::max(1.,starts);end=end/std::max(1.,ends);
            along=end-start;
            if(facial){
                start.z=hi.z-anchor*span.z;
                along.z=lo.z-start.z;
            }
            const V width=facial?north:longFlag?up:east;
            double low=1.e5,high=-1.e5;
            for(auto& ref:skin){
                const V q=pos(mesh.v[ref.vertex]);
                const double x=dot(q-start-along*row(q),width);
                low=std::min(low,x);high=std::max(high,x);
            }
            const double size=std::max(.01,high-low);
            root=start+width*low;across=width*size;
            scale=std::max(.35,length(along)/.74);
            for(auto& ref:skin){
                const V q=pos(mesh.v[ref.vertex]);
                ref.v=float(row(q));
                ref.u=float(sat(dot(q-root-along*ref.v,width)/size));
            }
        }
        void advance(const Pose& pose,double now,V breeze,double wet){
            const Frame& frame=pose.maps[kind==Beard?1:0];
            const V u=direction(frame,across),v=direction(frame,along);
            const V base=point(frame,root);
            const wear::PanelFit cut=kind==Beard?wear::PanelFit{9,9,.094}:
                kind==Pennant?wear::PanelFit{5,12,.234}:wear::PanelFit{4,7,.132};
            // Solve in a common paper scale. Preserve the sculpted folds
            // and the full metre spans when transferring displacements.
            panel.solve(cut,[&](double a,double b){return (base+u*a+v*b)/scale;},
                        now,breeze,wet);
            const int w=cut.columns,h=cut.rows;
            output.resize(w*h);
            const V eastward=unit(u),down=unit(v);
            for(int j=0;j<h;++j)for(int i=0;i<w;++i){
                const int k=int(panel.at(i,j));
                output[k].offset=panel.field[k].displacement*scale;
                if(!j){output[k].spin={};continue;}
                auto d=[&](int c,int r){return panel.field[panel.at(c,r)].displacement*scale;};
                const int a=std::max(0,i-1),b=std::min(w-1,i+1),next=std::min(h-1,j+1);
                const V spunU=u+(d(b,j)-d(a,j))*((w-1.)/(b-a));
                const V spunV=v+(d(i,next)-d(i,j-1))*((h-1.)/(next-j+1));
                output[k].spin=(cross(eastward,unit(spunU))+cross(down,unit(spunV)))*.5;
            }
        }
        template<class Apply>void transfer(Apply apply)const{
            const int w=panel.fit.columns,h=panel.fit.rows;
            if(output.empty())return;
            for(auto& b:skin)if(b.v>0.f){
                const double x=b.u*(w-1),y=b.v*(h-1);
                const int i=std::min(w-2,int(x)),j=std::min(h-2,int(y));
                auto lerp=[](const Output& a,const Output& b,double t){
                    return Output{blend(a.offset,b.offset,t),blend(a.spin,b.spin,t)};
                };
                auto row=[&](int r){return lerp(output[r*w+i],output[r*w+i+1],x-i);};
                apply(b.vertex,lerp(row(j),row(j+1),y-j));
            }
        }
    };
    std::vector<Sheet> cloth;
    void reset(){for(auto& piece:cloth){piece.panel={};piece.output.clear();}}
    void bind(const Mesh& mesh){
        cloth.clear();
        // Split each long banner and hanging strap on actual index
        // connectivity. Beard shading splits may duplicate strand vertices,
        // so bind the whole rooted region to a shared guide lattice.
        const unsigned count=unsigned(mesh.v.size());
        std::vector<unsigned> parent(count,~0u);
        Sheet hair;
        for(unsigned i=0;i<count;++i){
            const auto& p=mesh.v[i];
            if(ribbon(p))parent[i]=i;
            if(p.ids[0]==5&&p.w[0]==255)hair.skin.push_back({i,0,0});
        }
        auto root=[&](unsigned i){
            while(parent[i]!=i){parent[i]=parent[parent[i]];i=parent[i];}
            return i;
        };
        for(size_t i=0;i<mesh.indices.size();i+=3){
            const auto* tri=mesh.indices.data()+i;
            for(int k=0;k<3;++k){
                const unsigned a=tri[k],b=tri[(k+1)%3];
                if(parent[a]!=~0u&&parent[b]!=~0u)parent[root(b)]=root(a);
            }
        }
        std::vector<unsigned> islands;
        for(unsigned i=0;i<count;++i)if(parent[i]!=~0u){
            const auto id=root(i);
            auto found=std::find(islands.begin(),islands.end(),id);
            const auto index=size_t(found-islands.begin());
            if(found==islands.end()){islands.push_back(id);cloth.emplace_back();}
            cloth[index].skin.push_back({i,0,0});
        }
        for(auto& piece:cloth)piece.bind(mesh,false);
        if(!hair.skin.empty()){hair.bind(mesh,true);cloth.push_back(std::move(hair));}
    }
    void advance(const Pose& pose,double now,V air,double rain){
        for(auto& piece:cloth)piece.advance(pose,now,air,rain);
    }
};
} // namespace ain::tide::rig
