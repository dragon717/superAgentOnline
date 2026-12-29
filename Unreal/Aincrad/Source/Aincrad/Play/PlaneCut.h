#pragma once
#include "Play.h"

// CPU cut geometry stays in metres. Stream pages supply the original triangles;
// opposite windings close both halves along each individual intersection loop.
namespace ain::play::slice {
using Mesh=std::vector<Tri>;
struct Edge {V a,b;};
struct Fan {
    V from,first,last,n,forward,plane;
    Fan(V p,V a,V b):from(p),first(a),last(b),n(unit(cross(a,b))),forward(unit(a+b)),plane(p){}
    // Pivot the material plane around the stroke at the depth of contact.
    // Passing it through the pupil makes the cap project to a single pixel.
    Fan through(V at,double slope)const{
        auto local=*this;
        if(slope>0.){
            local.plane=from+forward*dot(at-from,forward);
            local.n=unit((n.z<0.?-n:n)-forward*slope);
        }
        return local;
    }
    bool touches(V a,V b)const{
        a=a-from;b=b-from;
        double lo=0,hi=1;
        const auto sweep=unit(cross(first,last));
        for(const V side:{cross(sweep,first),cross(last,sweep),forward}){
            const double x=dot(a,side),y=dot(b,side);
            if(x<0 && y<0)return false;
            if(x<0)lo=std::max(lo,x/(x-y));
            if(y<0)hi=std::min(hi,x/(x-y));
        }
        if(lo>hi)return false;
        const V near=closest({},a+(b-a)*lo,a+(b-a)*hi);
        return length(near)<36. && dot(near,forward)>.05;
    }
};
inline bool same(V a,V b){return dot(a-b,a-b)<1.e-12;}
inline void triangle(Mesh& out,V a,V b,V c,double tone){
    if(length(cross(b-a,c-a))>1.e-10)out.push_back({a,b,c,tone});
}
inline bool cap(std::vector<V>& loop,V n,Mesh (&sides)[2]){
    // Remove midpoints introduced by the diagonal of each triangulated quad.
    for(size_t i=0;i<loop.size() && loop.size()>3;){
        V a=loop[(i+loop.size()-1)%loop.size()],b=loop[i],c=loop[(i+1)%loop.size()];
        if(length(cross(b-a,c-b))<1.e-8)loop.erase(loop.begin()+i);
        else ++i;
    }
    V area{};
    for(size_t i=1;i+1<loop.size();i++)area=area+cross(loop[i]-loop[0],loop[i+1]-loop[0]);
    if(length(area)<.0001)return false;
    if(dot(area,n)<0.)std::reverse(loop.begin(),loop.end());
    // Ear clipping also handles a concave moulding without filling the notch.
    while(loop.size()>=3){
        const size_t before=loop.size();
        for(size_t i=0;i<before;++i){
            V a=loop[(i+before-1)%before],b=loop[i],c=loop[(i+1)%before];
            if(dot(cross(b-a,c-a),n)<=1.e-10)continue;
            bool blocked=false;
            for(auto q:loop){
                if(same(q,a)||same(q,b)||same(q,c))continue;
                if(dot(cross(b-a,q-a),n)>=-1.e-10 && dot(cross(c-b,q-b),n)>=-1.e-10 &&
                   dot(cross(a-c,q-c),n)>=-1.e-10){blocked=true;break;}
            }
            if(blocked)continue;
            triangle(sides[0],a,b,c,1.);triangle(sides[1],a,c,b,1.);
            loop.erase(loop.begin()+i);break;
        }
        if(loop.size()==before)return false;
    }
    return true;
}
// A hollow vessel cuts two contours. Sealing them separately paints a solid
// lid across the mouth. Join opposite sides of the rim before triangulating.
inline bool closeLoops(std::vector<std::vector<V>>& loops,V n,Mesh (&sides)[2]){
    if(loops.size()==2){
        auto area=[&](auto& ring){
            double a=0.;
            for(size_t k=1;k+1<ring.size();++k)a+=dot(n,cross(ring[k]-ring[0],ring[k+1]-ring[0]));
            if(a<0.)std::reverse(ring.begin(),ring.end());
            return std::abs(a);
        };
        if(area(loops[0])<area(loops[1]))std::swap(loops[0],loops[1]);
        const auto& outside=loops[0];const auto& inside=loops[1];
        bool nested=true;
        for(size_t i=0;i<outside.size() && nested;++i)for(auto q:inside){
            const auto a=outside[i],b=outside[(i+1)%outside.size()];
            if(dot(n,cross(b-a,q-a))< -1.e-8){nested=false;break;}
        }
        if(nested){
            auto nearest=[&](V p){
                auto d=[&](V q){return dot(q-p,q-p);};
                return size_t(std::min_element(outside.begin(),outside.end(),[&](V a,V b){return d(a)<d(b);})-outside.begin());
            };
            const size_t i=inside.size()/2,a=nearest(inside[0]),b=nearest(inside[i]);
            if(a==b)return false;
            auto bridge=[&](size_t from,size_t to,size_t first,size_t last){
                std::vector<V> strip{outside[from]};
                while(from!=to){from=(from+1)%outside.size();strip.push_back(outside[from]);}
                strip.push_back(inside[first]);
                while(first!=last){first=(first+inside.size()-1)%inside.size();strip.push_back(inside[first]);}
                return cap(strip,n,sides);
            };
            return bridge(a,b,i,0) && bridge(b,a,0,i);
        }
    }
    for(auto& loop:loops)if(!cap(loop,n,sides))return false;
    return true;
}
inline bool bisect(const Mesh& source,const Fan& fan,Mesh (&sides)[2],V& point){
    if(source.empty() || source.size()>breakage::Section::faceLimit)return false;
    std::vector<Edge> edges;
    double low=0.,high=0.,best=1.e6;
    for(const auto& f:source){
        const V v[]={f.a,f.b,f.c};
        V cut[3],poly[2][5];int count=0,k[2]={};
        for(int i=0;i<3;i++){
            const V a=v[i],b=v[(i+1)%3];
            const double da=dot(a-fan.plane,fan.n),db=dot(b-fan.plane,fan.n);
            low=std::min(low,da);high=std::max(high,da);
            const int side=da>0.;
            poly[side][k[side]++]=a;
            if(side!=(db>0.)){
                V q=a+(b-a)*(da/(da-db));
                cut[count++]=q;
                for(int j:{0,1})poly[j][k[j]++]=q;
            }
        }
        if(count==2 && !same(cut[0],cut[1])){
            edges.push_back({cut[0],cut[1]});
            if(fan.touches(cut[0],cut[1])){
                const V q=(cut[0]+cut[1])*.5;
                const double score=length(q-fan.from)+2.*length(cross(q-fan.from,fan.forward));
                if(score<best){point=q;best=score;}
            }
        }
        for(int j:{0,1})for(int i=2;i<k[j];i++)
            triangle(sides[j],poly[j][0],poly[j][i-1],poly[j][i],f.tone);
    }
    if(best==1.e6 || low>-.016 || high<.016 || edges.size()<3 || edges.size()>512)return false;
    std::vector<std::vector<V>> loops;
    while(!edges.empty()){
        std::vector<V> loop{edges.back().a,edges.back().b};edges.pop_back();
        while(!same(loop.front(),loop.back())){
            auto it=std::find_if(edges.begin(),edges.end(),[&](const Edge& e){
                return same(e.a,loop.back()) || same(e.b,loop.back());
            });
            if(it==edges.end())return false; // open/disconnected page boundary
            loop.push_back(same(it->a,loop.back())?it->b:it->a);
            *it=edges.back();edges.pop_back();
        }
        loop.pop_back();
        if(loop.size()<3)return false;
        loops.push_back(std::move(loop));
    }
    if(!closeLoops(loops,fan.n,sides))return false;
    for(const auto& side:sides)if(side.size()<4 || side.size()>breakage::Section::faceLimit)return false;
    return true;
}
inline Pose pose(const breakage::Section& piece){
    return {piece.p,axes(piece.angle.z,piece.angle.x,piece.angle.y)};
}
inline double radius(const Mesh& mesh){
    double r2=0.;
    for(auto& f:mesh)for(const auto& p:{f.a,f.b,f.c})r2=std::max(r2,dot(p,p));
    return std::sqrt(r2);
}
inline breakage::Section shard(Mesh& faces,const breakage::Section& body,const Fan& fan,double sign,double now){
    auto piece=body;
    V centre{};
    for(const auto& f:faces)centre=centre+f.a+f.b+f.c;
    centre=centre/(3.*faces.size());
    for(auto& f:faces)for(auto q:{&f.a,&f.b,&f.c})*q=*q-centre;
    piece.radius=radius(faces);
    piece.faces=std::make_shared<const Mesh>(std::move(faces));
    piece.p=centre+fan.n*(sign*.031);
    piece.v=body.v*.62+fan.n*(sign*2.24)+fan.forward*1.13+Z*1.16;
    piece.angle={};piece.spin=V{.53,.88,-.62}*(sign/std::max(.7,piece.radius));
    piece.born=now;piece.resting=false;
    return piece;
}
inline double ray(const breakage::Section& piece,V start,V dir,double maxT){
    const auto frame=pose(piece);
    const V o=frame.local(start),d=frame.r.local(dir);
    if(length(closest({},o,o+d*maxT))>piece.radius)return maxT;
    for(auto& f:*piece.faces)maxT=std::min(maxT,breakage::Face{f.a,f.b,f.c}.ray(o,d));
    return maxT;
}
} // namespace ain::play::slice
