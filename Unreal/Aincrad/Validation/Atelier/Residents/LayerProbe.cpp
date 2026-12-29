// Independent check on the triangles delivered to the character room.
// Float input positions are in millimetres. An AABB hierarchy only rejects
// disjoint pairs. Test all six edges, excluding touches and coplanar seams.
#include <algorithm>
#include <vector>
#include <cstdint>
#include <cmath>
namespace {
using Index=uint32_t;
struct V {double d[3];double operator[](int i)const{return d[i];}
    V operator-(V b)const{return {d[0]-b[0],d[1]-b[1],d[2]-b[2]};}
    V operator+(V b)const{return {d[0]+b[0],d[1]+b[1],d[2]+b[2]};}
    V operator*(double k)const{return {d[0]*k,d[1]*k,d[2]*k};}
};
V cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
double dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
struct Box {
    V lo{1e10,1e10,1e10},hi{-1e10,-1e10,-1e10};
    void add(V p){for(int i=0;i<3;i++){lo.d[i]=std::min(lo[i],p[i]);hi.d[i]=std::max(hi[i],p[i]);}}
    bool overlaps(const Box& b)const{
        for(int i=0;i<3;i++)if(lo[i]>b.hi[i]||hi[i]<b.lo[i])return false;
        return true;
    }
};
struct Triangle {
    Box box;V p[3];Index id=0;
    Triangle(const float* coords,const Index* ids,Index sub):id(sub){
        for(int i=0;i<3;i++){
            auto n=ids[sub*3+i];
            p[i]={coords[n*3],coords[n*3+1],coords[n*3+2]};
            box.add(p[i]);
        }
    }
    bool pass(V a,V b,V& hit)const{
        auto d=b-a,e=p[1]-p[0],g=p[2]-p[0],h=cross(d,g);
        double det=dot(e,h);
        if(std::abs(det)<1.e-11)return false;
        auto r=a-p[0];double u=dot(r,h)/det;if(u<0.||u>1.)return false;
        auto q=cross(r,e);double v=dot(d,q)/det;if(v<0.||u+v>1.)return false;
        double t=dot(g,q)/det;if(t<1.e-8||t>1.-1.e-8)return false;
        hit=a+d*t;return true;
    }
    bool intersects(const Triangle& other,V& hit)const{
        if(!box.overlaps(other.box))return false;
        for(int k=0;k<3;k++)if(pass(other.p[k],other.p[(k+1)%3],hit)||other.pass(p[k],p[(k+1)%3],hit))return true;
        return false;
    }
};
struct BVH {
    struct Node{Box b;int a,c,left=-1,right=-1;};
    std::vector<Triangle> tris;std::vector<Node> nodes;
    int build(int a,int c){
        const int k=nodes.size();nodes.push_back({});
        auto& n=nodes[k];n.a=a;n.c=c;
        for(int i=a;i<c;i++){n.b.add(tris[i].box.lo);n.b.add(tris[i].box.hi);}
        if(c-a>8){
            auto size=n.b.hi-n.b.lo;int j=size[0]>size[1]?0:1;if(size[2]>size[j])j=2;
            const int mid=(a+c)/2;
            std::nth_element(tris.begin()+a,tris.begin()+mid,tris.begin()+c,
                [j](const auto& u,const auto& v){return u.box.lo[j]+u.box.hi[j]<v.box.lo[j]+v.box.hi[j];});
            int x=build(a,mid),y=build(mid,c);nodes[k].left=x;nodes[k].right=y;
        }
        return k;
    }
    int count=0,cap;float* result;
    void visit(int i,const Triangle& f){
        const auto& node=nodes[i];if(!node.b.overlaps(f.box))return;
        if(node.left!=-1){visit(node.left,f);visit(node.right,f);return;}
        for(int k=node.a;k<node.c;k++){
            V hit;
            if(tris[k].intersects(f,hit)){
                if(count<cap){auto t=result+5*count;for(int j=0;j<3;j++)t[j]=float(hit[j]);t[3]=float(tris[k].id);t[4]=float(f.id);}
                count++;
            }
        }
    }
};
}
// Return all hits, recording up to n example locations and triangle IDs.
extern "C" int garmentCrossings(const float* p,const Index* a,int na,const Index* b,int nb,float* out,int n){
    if(!na||!nb)return 0;
    BVH tree;tree.cap=n;tree.result=out;
    tree.tris.reserve(na);tree.nodes.reserve(na/2+1);
    for(int i=0;i<na;i++)tree.tris.emplace_back(p,a,i);
    tree.build(0,na);
    for(int j=0;j<nb;j++)tree.visit(0,Triangle(p,b,j));
    return tree.count;
}
