// Deterministic edge collapses for AF. Vertices stay at evaluated AF samples,
// so their colours, lid closure, normals and hair weights retain exact indices.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <queue>
#include <array>

namespace {
struct V {
    double x,y,z;
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    double dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    V cross(V b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    double length2()const{return dot(*this);}
};
struct Q {
    double c[10]{};
    void plane(V n,double w,double gain){
        const double p[]={n.x,n.y,n.z,w};
        for(int i=0,k=0;i<4;++i)for(int j=i;j<4;++j)c[k++]+=gain*p[i]*p[j];
    }
    double error(V p)const{
        return p.x*(c[0]*p.x+2.*(c[1]*p.y+c[2]*p.z+c[3]))+
               p.y*(c[4]*p.y+2.*(c[5]*p.z+c[6]))+p.z*(c[7]*p.z+2.*c[8])+c[9];
    }
    void add(const Q& q){for(int i=0;i<10;++i)c[i]+=q.c[i];}
};
struct Node {
    V p{}; Q q{};
    std::vector<int> ring;
    int rev=0;
    bool rim=false,keep=false,gone=false;
    double w=1;
};
struct Tri {
    int v[3];bool gone=false;
    bool has(int x)const{return v[0]==x||v[1]==x||v[2]==x;}
};
struct Pair {
    double cost;int a,b,av,bv;
    bool operator<(const Pair& p)const{
        if(cost!=p.cost)return cost>p.cost;
        return a==p.a?b>p.b:a>p.a;
    }
};
struct Decimate {
    std::vector<Node> point;
    std::vector<Tri> tri;
    std::priority_queue<Pair> heap;
    int remaining=0;
    V normal(const Tri& t,int a=-1,int b=-1)const{
        auto p=[&](int i){return point[t.v[i]==a?b:t.v[i]].p;};
        return (p(1)-p(0)).cross(p(2)-p(0));
    }
    void edge(int a,int b){
        auto& x=point[a];auto& y=point[b];
        if(x.gone||y.gone||a==b||(x.keep&&y.keep))return;
        const auto d=(x.p-y.p).length2();
        auto value=[&](const Node& start,const Node& end){
            if(start.keep||(start.rim&&!end.rim))return 1.e30;
            return std::max(0.,start.q.error(end.p))+.004*d*start.w*(start.rim?9.:1.);
        };
        auto ab=value(x,y),ba=value(y,x);
        if(std::min(ab,ba)>=1.e30)return;
        if(ab<=ba)heap.push({ab,a,b,x.rev,y.rev});
        else heap.push({ba,b,a,y.rev,x.rev});
    }
    bool valid(int a,int b)const{
        const Node& origin=point[a];const Node& end=point[b];
        // The link condition prevents welding across holes, separate folds
        // and two sides of an eye opening. Preserve edge orientation.
        int common=0;
        for(int i:origin.ring){
            const auto& t=tri[i];if(t.gone)continue;
            if(t.has(b)){++common;continue;}
            auto prev=normal(t),next=normal(t,a,b);
            if(prev.dot(next)<.05*std::sqrt(prev.length2()*next.length2())||next.length2()<1.e-14)return false;
            for(auto v:t.v)if(v!=a){
                bool linked=false;
                for(int h:origin.ring)
                    if(!tri[h].gone&&tri[h].has(b)&&tri[h].has(v)){linked=true;break;}
                if(!linked)for(int h:end.ring)if(!tri[h].gone&&tri[h].has(v))return false;
            }
        }
        return common==(origin.rim&&end.rim?1:2);
    }
    void reduce(int target){
        while(remaining>target&&!heap.empty()){
            Pair e=heap.top();heap.pop();
            auto& a=point[e.a];auto& b=point[e.b];
            if(a.gone||b.gone||a.rev!=e.av||b.rev!=e.bv||!valid(e.a,e.b))continue;
            a.gone=true;b.rev++;b.q.add(a.q);b.w=std::max(a.w,b.w);
            for(int k:a.ring){
                auto& t=tri[k];if(t.gone)continue;
                if(t.has(e.b)){t.gone=true;--remaining;continue;}
                for(auto& v:t.v)if(v==e.a)v=e.b;
                b.ring.push_back(k);
            }
            std::vector<int> adjacent;
            for(int k:b.ring)if(!tri[k].gone)
                for(int v:tri[k].v)if(v!=e.b)adjacent.push_back(v);
            std::sort(adjacent.begin(),adjacent.end());
            adjacent.erase(std::unique(adjacent.begin(),adjacent.end()),adjacent.end());
            for(int v:adjacent)edge(e.b,v);
        }
    }
};
}
extern "C" int reduceAF(int n,const float* vertices,int m,uint32_t* indices,const float* weights,int target){
    if(!n||!m||target<=0)return -1;
    Decimate d;d.point.resize(n);d.tri.resize(m);d.remaining=m;
    for(int i=0;i<n;++i){
        auto& v=d.point[i];v.p={vertices[i*3],vertices[i*3+1],vertices[i*3+2]};
        v.keep=weights[i]<0;v.w=v.keep?1.:weights[i];
    }
    std::vector<uint64_t> edges;edges.reserve(3*m);
    for(int i=0;i<m;++i){
        auto& t=d.tri[i];
        for(int j=0;j<3;++j){
            const uint32_t a=indices[i*3+j],b=indices[i*3+(j+1)%3];
            if(a>=unsigned(n)||b>=unsigned(n))return -2;
            t.v[j]=int(a);d.point[a].ring.push_back(i);
            edges.push_back((uint64_t(std::min(a,b))<<32)|std::max(a,b));
        }
        V r=d.normal(t);double s=std::sqrt(r.length2());
        if(s<1.e-9){t.gone=true;--d.remaining;continue;}
        V z={r.x/s,r.y/s,r.z/s};double w=-z.dot(d.point[t.v[0]].p);
        for(int v:t.v)d.point[v].q.plane(z,w,d.point[v].w);
    }
    std::sort(edges.begin(),edges.end());
    for(size_t i=0,j;i<edges.size();i=j){
        j=i+1;while(j<edges.size()&&edges[j]==edges[i])++j;
        if(j-i==1)d.point[edges[i]>>32].rim=d.point[uint32_t(edges[i])].rim=true;
    }
    edges.erase(std::unique(edges.begin(),edges.end()),edges.end());
    for(auto k:edges)d.edge(int(k>>32),int(uint32_t(k)));
    d.reduce(target);int written=0;
    for(auto& t:d.tri)if(!t.gone){for(int k=0;k<3;++k)indices[written*3+k]=t.v[k];++written;}
    return written;
}
