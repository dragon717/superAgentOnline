// One validation translation unit. Reuse the existing triangle test but
// keep the BVH of the stationary outfit across the whole animation.
#include "../LayerProbe.cpp"

namespace {
struct P {
    float x,y,z;
    P operator+(P b) const{return {x+b.x,y+b.y,z+b.z};}
    P operator-(P b) const{return {x-b.x,y-b.y,z-b.z};}
    P operator*(float k) const{return {x*k,y*k,z*k};}
};
P product(P a,P b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
P transformed(const float* q,P p){
    const P r{q[0],q[1],q[2]},d{q[4],q[5],q[6]};
    const auto h=product(r,p)*2.f;
    return p+h*q[3]+product(r,h)+d;
}
struct Mesh {
    BVH bvh;
    std::vector<float> world;
    std::vector<Index> active;
};
}

extern "C" void* makeGroomProbe(const float* points,int n,const Index* outfit,int m,const Index* active,int count){
    if(!m||!count)return nullptr;
    auto* mesh=new Mesh;
    auto& bvh=mesh->bvh;
    mesh->world.resize(3*n);
    mesh->active.assign(active,active+count);
    bvh.tris.reserve(m);bvh.nodes.reserve(m/2+1);
    for(int i=0;i<m;i++)bvh.tris.emplace_back(points,outfit,i);
    bvh.build(0,m);
    return mesh;
}

extern "C" void freeGroomProbe(void* p){delete static_cast<Mesh*>(p);}

// Match the preview's two rotated copies of a *rest vertex*. Do not
// project a centreline radius or reuse the solver's own contact field.
extern "C" int testGroomProbe(void* probe,const float* rest,const Index* hairs,int n,
            const int* offsets,const float* mix,const float* transform,const float* pivot,
            float angle,float* examples,int capacity){
    auto& mesh=*static_cast<Mesh*>(probe);
    auto& bvh=mesh.bvh;
    const float c=std::cos(angle),s=std::sin(angle);
    auto* world=mesh.world.data();
    for(auto i:mesh.active){
        P p{rest[i*3],rest[i*3+1],rest[i*3+2]};
        if(transform&&offsets[i]>=0){
            auto q=transform+offsets[i]*8;
            auto a=transformed(q,p);
            p=a+(transformed(q+8,p)-a)*mix[i];
        }
        const float x=p.x-pivot[0],y=p.y-pivot[1];
        world[3*i]=(pivot[0]+c*x-s*y)*1000.f;
        world[3*i+1]=(pivot[1]+s*x+c*y)*1000.f;
        world[3*i+2]=p.z*1000.f;
    }
    bvh.result=examples;bvh.cap=capacity;bvh.count=0;
    const float top=float(bvh.nodes[0].b.hi[2]);
    for(int i=0;i<n;i++){
        const Index* face=hairs+3*i;
        if(world[3*face[0]+2]>top&&world[3*face[1]+2]>top&&world[3*face[2]+2]>top)continue;
        bvh.visit(0,Triangle(world,hairs,i));
    }
    return bvh.count;
}
