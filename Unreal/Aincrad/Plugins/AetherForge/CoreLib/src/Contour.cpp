#include "GeometryPrivate.h"
namespace af {
namespace {
struct Coord {
    int x,y,z;
    int& operator[](int i){return i==0?x:i==1?y:z;}
    Coord operator+(Coord b)const{return {x+b.x,y+b.y,z+b.z};}
    V3 world(V3 origin,float step)const{return origin+V3{float(x),float(y),float(z)}*step;}
};
constexpr Coord bit(int i){return {i&1,(i>>1)&1,(i>>2)&1};}
constexpr int sampleId(int x,int y,int z){return x+9*y+81*z;}
constexpr int cellId(int x,int y,int z){return x+8*y+64*z;}
struct Octant{Coord lo;int width;};
struct Tile {
    Coord lo;
    float* distances;
    int32_t* ids;
    uint32_t first,count,merged;
};
struct Qef {
    float xx{},xy{},xz{},yy{},yz{},zz{};
    V3 rhs{},sum{},gradient{};
    float n{};
    void plane(V3 p,V3 g){
        xx+=g.x*g.x;xy+=g.x*g.y;xz+=g.x*g.z;yy+=g.y*g.y;yz+=g.y*g.z;zz+=g.z*g.z;
        rhs+=g*dot(p,g);sum+=p;gradient+=g;n+=1;
    }
    void combine(const Qef& b){
        xx+=b.xx;xy+=b.xy;xz+=b.xz;yy+=b.yy;yz+=b.yz;zz+=b.zz;rhs+=b.rhs;
        sum+=b.sum;gradient+=b.gradient;n+=b.n;
    }
    V3 solve(V3 lo,float extent)const{
        // Centering preserves the null space of planar and rank-two features.
        V3 mean=sum/n;
        const double lambda=.00035*n;
        const double a=xx+lambda,b=xy,c=xz,d=yy+lambda,e=yz,f=zz+lambda;
        const double h00=d*f-e*e,h01=c*e-b*f,h02=b*e-c*d,h11=a*f-c*c,h12=b*c-a*e,h22=a*d-b*b;
        const double det=a*h00+b*h01+c*h02;
        const double x=rhs.x+lambda*mean.x,y=rhs.y+lambda*mean.y,z=rhs.z+lambda*mean.z;
        V3 position=mean;
        if(det>1.e-15){
            position={float((h00*x+h01*y+h02*z)/det),float((h01*x+h11*y+h12*z)/det),float((h02*x+h12*y+h22*z)/det)};
        }
        for(int k=0;k<3;++k)position[k]=std::clamp(position[k],lo[k]+extent*.00025f,lo[k]+extent*.99975f);
        return position;
    }
};
struct Active {
    Coord lo;
    Qef qef;
    V3 p;
    uint32_t parent;
    uint8_t sign;
};
int signMask(const float* field,int start,int stride=1){
    int mask=0;
    for(int j=0;j<8;++j){
        Coord q=bit(j);
        if(field[start+stride*sampleId(q.x,q.y,q.z)]<0)mask|=1<<j;
    }
    return mask;
}
bool safeParent(const float* d,int off){
    // Reject hidden double crossings, face saddles and closed loops inside a face.
    const int stride[3]{1,9,81};
    int mask=signMask(d,off,2);if(!mask||mask==255)return false;
    for(int axis=0;axis<3;++axis){
        int u=stride[(axis+1)%3],v=stride[(axis+2)%3];
        for(int s=0;s<2;++s){
            int base=off+2*s*stride[axis];int change=0;
            for(int k=0;k<4;++k){
                int i=base+(k&1)*2*u+(k>>1)*2*v;
                int inc=(k&1)?v:u;
                int start=(k==0?base:k==1?base+2*u:k==2?base+2*v:base);
                if(k==3)inc=v;
                bool a=d[start]<0,b=d[start+inc]<0,c=d[start+2*inc]<0;
                if(a==c&&a!=b)return false;
                if(a!=c)++change;
                if(k==3&&change==0&&(d[i]<0)!=(d[base+u+v]<0))return false;
            }
            if(change>2)return false;
        }
    }
    return true;
}
void reduceTile(Tile& t,Active* cells,float tolerance,V3 origin,float h){
    if(tolerance<=0)return;
    for(int z=0;z<8;z+=2)for(int y=0;y<8;y+=2)for(int x=0;x<8;x+=2){
        int32_t ids[8];unsigned count=0;
        for(int k=0;k<8;++k){Coord a=bit(k);int id=t.ids[cellId(x+a.x,y+a.y,z+a.z)];if(id>=0)ids[count++]=id;}
        if(count<2||count>7||!safeParent(t.distances,sampleId(x,y,z)))continue;
        Qef q;for(unsigned j=0;j<count;++j)q.combine(cells[ids[j]].qef);
        V3 normal=unit(q.gradient);
        V3 p=q.solve((t.lo+Coord{x,y,z}).world(origin,h),2*h);
        bool ok=true;
        for(unsigned j=0;j<count;++j){
            const Active& c=cells[ids[j]];V3 g=unit(c.qef.gradient),delta=p-c.p;
            const Qef& e=c.qef;
            float residual=e.xx*delta.x*delta.x+e.yy*delta.y*delta.y+e.zz*delta.z*delta.z+
                2*(e.xy*delta.x*delta.y+e.xz*delta.x*delta.z+e.yz*delta.y*delta.z);
            if(dot(normal,g)<.96f||residual>e.n*tolerance*tolerance*h*h){ok=false;break;}
        }
        if(!ok)continue;
        for(unsigned j=1;j<count;++j)cells[ids[j]].parent=uint32_t(ids[0]);
        auto& root=cells[ids[0]];root.qef=q;root.p=p;t.merged+=count-1;
    }
}
}
MeshBuffer contour(const Part& part,Jobs& jobs,BuildStats& stats){
    MeshBuffer mesh;
    const auto& field=part.field;
    const int n=part.sides,grid=n/8;
    if(!field.valid()||n<16||n>256||!std::has_single_bit(unsigned(n))||!(part.radius>0))return mesh;
    const float h=part.radius*2/n;
    const V3 origin=part.a-V3{1,1,1}*part.radius;
    const float bound=field.lipschitz(length(part.a)+1.733f*part.radius);
    std::vector<Tile> tiles;tiles.reserve(size_t(grid)*grid*grid);
    std::vector<int32_t> lookup(size_t(grid)*grid*grid,-1);
    Octant stack[64];unsigned depth=1;stack[0]={{0,0,0},n};
    while(depth){
        auto node=stack[--depth];int half=node.width/2;
        V3 center=(node.lo+Coord{half,half,half}).world(origin,h);
        if(std::abs(field.sample(center).d)>bound*h*half*1.73206f){
            ++stats.pruned;continue;
        }
        if(node.width>8){
            for(int i=7;i>=0;--i){
                auto c=bit(i);stack[depth++]={node.lo+Coord{half*c.x,half*c.y,half*c.z},half};
            }
        }else{
            auto a=node.lo;lookup[a.x/8+grid*(a.y/8+grid*(a.z/8))]=int32_t(tiles.size());
            tiles.push_back({a,nullptr,nullptr,0,0,0});
        }
    }
    if(tiles.empty())return mesh;
    Arena arena(tiles.size()*(729*sizeof(float)+512*sizeof(int32_t))+192);
    float* distances=arena.take<float>(tiles.size()*729);int32_t* ids=arena.take<int32_t>(tiles.size()*512);
    stats.arenaBytes=std::max(stats.arenaBytes,arena.peak());stats.sampled+=tiles.size()*729;
    jobs.run(tiles.size(),[&](size_t k){
        Tile& t=tiles[k];t.distances=distances+k*729;t.ids=ids+k*512;
        for(int z=0;z<=8;++z)for(int y=0;y<=8;++y)for(int x=0;x<=8;++x){
            const V3 p=(t.lo+Coord{x,y,z}).world(origin,h);
            t.distances[sampleId(x,y,z)]=field.sample(p).d;
        }
        for(int z=0;z<8;++z)for(int y=0;y<8;++y)for(int x=0;x<8;++x){
            int mask=signMask(t.distances,sampleId(x,y,z));
            if(mask!=0&&mask!=255)++t.count;
            t.ids[cellId(x,y,z)]=mask;
        }
    });
    uint32_t total=0;
    for(auto& t:tiles){t.first=total;total+=t.count;}
    stats.active+=total;
    std::vector<Active> cells(total);
    jobs.run(tiles.size(),[&](size_t ti){
        auto& t=tiles[ti];uint32_t row=t.first;
        for(int z=0;z<8;++z)for(int y=0;y<8;++y)for(int x=0;x<8;++x){
            int32_t& entry=t.ids[cellId(x,y,z)];int mask=entry;
            if(mask==0||mask==255){entry=-1;continue;}
            auto& c=cells[row];entry=int32_t(row);c.parent=row++;c.sign=uint8_t(mask);c.lo=t.lo+Coord{x,y,z};
            V3 lo=c.lo.world(origin,h);
            for(int j=0;j<8;++j)for(int axis=0;axis<3;++axis){
                int step=1<<axis;
                if((j&step)||!(((mask>>j)^(mask>>(j|step)))&1))continue;
                Coord q=bit(j);int base=sampleId(x+q.x,y+q.y,z+q.z);
                float a=t.distances[base],b=t.distances[base+(axis==0?1:axis==1?9:81)];
                V3 p=(c.lo+q).world(origin,h);const float left=p[axis];p[axis]+=h*sat(a/(a-b));
                auto sample=field.sample(p);
                if(std::abs(sample.g[axis])>1.e-5f)p[axis]=std::clamp(p[axis]-sample.d/sample.g[axis],left,left+h);
                c.qef.plane(p,unit(sample.g));
            }
            c.p=c.qef.solve(lo,h);
        }
        reduceTile(t,cells.data(),part.tip,origin,h);
    });
    uint32_t merged=0;for(const auto& t:tiles)merged+=t.merged;stats.merged+=merged;
    mesh.reserve(total-merged,(total-merged)*2+32);
    std::vector<uint32_t> index(total);
    for(uint32_t i=0;i<total;++i) {
        const auto& c=cells[i];if(c.parent!=i){index[i]=index[c.parent];continue;}
        V3 q=unit(c.p-part.a),normal=unit(field.sample(c.p).g,unit(c.qef.gradient));
        float u=.5f+std::atan2(q.y,q.x)/(2*pi),v=.5f-std::asin(std::clamp(q.z,-1.f,1.f))/pi;
        float curvature=std::sqrt(std::max(0.f,1-length(c.qef.gradient)/c.qef.n))*4;
        index[i]=mesh.vertex(c.p,normal,part.material,u,v,curvature);
    }
    auto at=[&](Coord c)->uint32_t{
        if(unsigned(c.x)>=unsigned(n)||unsigned(c.y)>=unsigned(n)||unsigned(c.z)>=unsigned(n))return UINT32_MAX;
        int k=lookup[c.x/8+grid*(c.y/8+grid*(c.z/8))];
        if(k<0)return UINT32_MAX;
        int id=tiles[size_t(k)].ids[cellId(c.x&7,c.y&7,c.z&7)];
        return id<0?UINT32_MAX:index[size_t(id)];
    };
    for(const auto& c:cells){
        for(int axis=0;axis<3;++axis){
            if(!((c.sign^(c.sign>>(1<<axis)))&1))continue;
            Coord q=c.lo;uint32_t poly[4];int nverts=0;
            for(int j=0;j<4;++j){
                if(j==1)--q[(axis+1)%3];if(j==2)--q[(axis+2)%3];if(j==3)++q[(axis+1)%3];
                uint32_t id=at(q);
                if(id==UINT32_MAX){++stats.rejected;nverts=0;break;}
                if(nverts==0||(id!=poly[nverts-1]&&id!=poly[0]))poly[nverts++]=id;
            }
            if(nverts<3)continue;
            if(!(c.sign&1))std::swap(poly[1],poly[nverts-1]);
            if(nverts==4){
                auto a=mesh.pos(poly[0]),b=mesh.pos(poly[1]),d=mesh.pos(poly[2]),e=mesh.pos(poly[3]);
                auto sub=[&](V3 p,V3 u,V3 v){float s=cross(u-p,v-p)[axis];return c.sign&1?s:-s;};
                float first=std::min(sub(a,b,d),sub(a,d,e)),other=std::min(sub(a,b,e),sub(b,d,e));
                if(other>first){mesh.tri(poly[0],poly[1],poly[3]);mesh.tri(poly[1],poly[2],poly[3]);continue;}
                mesh.tri(poly[0],poly[2],poly[3]);
            }
            mesh.tri(poly[0],poly[1],poly[2]);
        }
    }
    return mesh;
}
}
