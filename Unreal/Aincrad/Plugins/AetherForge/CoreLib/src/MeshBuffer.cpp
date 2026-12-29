#include "af/MeshBuffer.h"
#include <numeric>
namespace af {
Weights weights(V3 p,std::span<const Bone> bones,float softness){
    Weights w;float d[4]{1e30f,1e30f,1e30f,1e30f};
    size_t count=std::min<size_t>(bones.size(),65536);
    for(size_t k=0;k<count;++k){
        const auto& b=bones[k];auto axis=b.b-b.a;
        float t=sat(dot(p-b.a,axis)/std::max(dot(axis,axis),1.e-12f));
        float v=length(p-b.a-axis*t)-b.radius;
        uint16_t id=uint16_t(k);
        for(int j=0;j<4;++j)if(v<d[j]){std::swap(v,d[j]);std::swap(id,w.index[j]);}
    }
    if(!count)return w;
    for(size_t j=0;j<std::min<size_t>(count,4);++j)w.value[j]=std::exp((d[0]-d[j])/std::max(1.e-5f,softness));
    auto sum=w.sum();for(float& v:w.value)v/=sum;return w;
}
void MeshBuffer::reserve(size_t n,size_t facesCount){
    for(auto* p:{&x,&y,&z,&nx,&ny,&nz,&u,&v,&curvature})p->reserve(n);
    finish.reserve(n);material.reserve(n);indices.reserve(facesCount*3);
}
uint32_t MeshBuffer::vertex(V3 p,V3 n,uint8_t mat,float s,float t,float weight){
    const uint32_t id=uint32_t(size());x.push_back(p.x);y.push_back(p.y);z.push_back(p.z);
    nx.push_back(n.x);ny.push_back(n.y);nz.push_back(n.z);
    finish.push_back(Finish::pack(palette(mat),.5f));
    material.push_back(mat);u.push_back(s);v.push_back(t);curvature.push_back(sat(weight));return id;
}
void MeshBuffer::tri(uint32_t a,uint32_t b,uint32_t c){indices.push_back(a);indices.push_back(b);indices.push_back(c);}
std::array<UV,3> MeshBuffer::faceUV(size_t face,SeamRule rule,void* ctx)const{
    std::array<UV,3> out{};
    if(face>=faces())return out;
    float lo=1,hi=0,lv=1,hv=0;bool split=false;
    for(unsigned k=0;k<3;++k){
        uint32_t id=indices[3*face+k];out[k]={u[id],v[id]};
        lo=std::min(lo,u[id]);hi=std::max(hi,u[id]);lv=std::min(lv,v[id]);hv=std::max(hv,v[id]);
        if(rule&&rule(pos(id),pos(indices[3*face+(k+1)%3]),ctx))split=true;
    }
    for(auto& uv:out){if((hi-lo>.5f||split)&&uv.u<.5f)uv.u+=1;if(hv-lv>.5f&&uv.v<.5f)uv.v+=1;}
    for(unsigned k=0;k<3;++k){
        auto& uv=out[k];auto a=out[(k+1)%3],b=out[(k+2)%3];
        if((uv.v==0||uv.v==1)&&a.v==b.v&&a.v!=uv.v)uv.u=(a.u+b.u)*.5f;
    }
    return out;
}
void MeshBuffer::replace(size_t first,size_t offset,const MeshBuffer& from){
    auto copy=[&](auto& target,const auto& source){
        if(target.size()<first+source.size())target.resize(first+source.size());
        std::copy(source.begin(),source.end(),target.begin()+first);
    };
    copy(x,from.x);copy(y,from.y);copy(z,from.z);copy(nx,from.nx);copy(ny,from.ny);copy(nz,from.nz);
    copy(u,from.u);copy(v,from.v);copy(material,from.material);copy(finish,from.finish);copy(curvature,from.curvature);
    if(indices.size()<offset+from.indices.size())indices.resize(offset+from.indices.size());
    for(size_t i=0;i<from.indices.size();++i)indices[offset+i]=uint32_t(first)+from.indices[i];
}
void MeshBuffer::append(const MeshBuffer& from){replace(size(),indices.size(),from);}
uint64_t MeshBuffer::digest()const{
    uint64_t h=digestVec(indices);for(auto* col:{&x,&y,&z,&nx,&ny,&nz,&u,&v,&curvature})h=digestVec(*col,h);
    return digestVec(finish,digestVec(material,h));
}
size_t MeshBuffer::bytes()const{
    size_t n=indices.capacity()*sizeof(uint32_t)+material.capacity()+sizeof(Finish)*finish.capacity();
    for(auto* col:{&x,&y,&z,&nx,&ny,&nz,&u,&v,&curvature})n+=sizeof(float)*col->capacity();
    return n;
}
namespace {
struct UnionSet {
    std::vector<uint32_t> root;
    explicit UnionSet(size_t n):root(n){std::iota(root.begin(),root.end(),0u);}
    uint32_t find(uint32_t i){while(i!=root[i]){root[i]=root[root[i]];i=root[i];}return i;}
    void merge(uint32_t i,uint32_t j){i=find(i);j=find(j);if(i!=j)root[std::max(i,j)]=std::min(i,j);}
};
struct Edge{uint64_t key;uint32_t lowCorner,highCorner;bool forward;};
}
Topology audit(const MeshBuffer& m){
    Topology t;const size_t n=m.size(),k=m.indices.size();
    if(!n||!k||k%3||m.y.size()!=n||m.z.size()!=n||m.nx.size()!=n||m.ny.size()!=n||
        m.nz.size()!=n||m.u.size()!=n||m.v.size()!=n||m.curvature.size()!=n||m.material.size()!=n||m.finish.size()!=n){t.invalid=1;return t;}
    UnionSet fans(k),parts(n);std::vector<Edge> edges;edges.reserve(k);
    std::vector<uint32_t> corner(n,UINT32_MAX);std::vector<uint8_t> counted(n);
    for(size_t i=0;i<n;++i){
        V3 g=m.normal(i);if(!finite(m.pos(i))||!finite(g)||std::abs(dot(g,g)-1)>.005f||
           !std::isfinite(m.u[i]+m.v[i]+m.curvature[i]))++t.invalid;
    }
    for(uint32_t p=0;p<k;p+=3){
        const auto* f=m.indices.data()+p;
        if(f[0]>=n||f[1]>=n||f[2]>=n){++t.invalid;continue;}
        V3 ab=m.pos(f[1])-m.pos(f[0]),ac=m.pos(f[2])-m.pos(f[0]),area=cross(ab,ac);
        if(dot(area,area)<=1.e-20f){++t.degenerate;continue;}
        for(unsigned j=0;j<3;++j){
            unsigned h=(j+1)%3;uint32_t a=f[j],b=f[h];bool up=a<b;
            parts.merge(a,b);
            edges.push_back({(uint64_t(std::min(a,b))<<32)|std::max(a,b),p+(up?j:h),p+(up?h:j),up});
            corner[a]=p+j;
        }
    }
    std::sort(edges.begin(),edges.end(),[](const Edge& a,const Edge& b){return a.key<b.key;});
    uint32_t edgeCount=0;
    for(size_t i=0,j=0;i<edges.size();i=j){
        ++edgeCount;j=i+1;while(j<edges.size()&&edges[j].key==edges[i].key)++j;
        if(j-i==1)++t.boundary;
        else if(j-i>2)++t.nonManifold;
        else {
            if(edges[i].forward==edges[i+1].forward)++t.reversed;
            fans.merge(edges[i].lowCorner,edges[i+1].lowCorner);
            fans.merge(edges[i].highCorner,edges[i+1].highCorner);
        }
    }
    for(uint32_t i=0;i<k;++i){
        auto v=m.indices[i];if(v>=n||corner[v]==UINT32_MAX||counted[v])continue;
        if(fans.find(i)!=fans.find(corner[v])){++t.bowties;counted[v]=1;}
    }
    for(uint32_t i=0;i<n;++i){if(corner[i]==UINT32_MAX)++t.invalid;else if(parts.find(i)==i)++t.components;}
    t.euler=int(n)-int(edgeCount)+int(m.faces());return t;
}
}
