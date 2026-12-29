#include "af/Render.h"
namespace af {
namespace {
struct ViewVertex{float x,y,z;V3 n;};
struct Pixel{float z=-1.e5f;V3 normal,pigment;uint8_t mat{};float wire{},along{},around{};};
inline float orient(const ViewVertex& p,const ViewVertex& q,float x,float y){
    return (q.x-p.x)*(y-p.y)-(q.y-p.y)*(x-p.x);
}
inline float inverseLen(ViewVertex p,ViewVertex q){
    return 1.f/std::max(.0001f,std::sqrt((p.x-q.x)*(p.x-q.x)+(p.y-q.y)*(p.y-q.y)));
}
V3 shade(const Pixel& p,float cavity,float edge,bool wire,bool clay){
    if(wire)return lerp({42,56,67},{194,220,215},.88f*p.wire+.12f*edge);
    auto n=unit(p.normal);if(n.z<0)n=-n;
    const auto light=unit(V3{-.55f,.75f,.57f}),halfway=unit(light+V3{0,0,1});
    float diffuse=dot(n,light),broad=sat(.54f+.5f*diffuse),rim=1-sat(n.z);
    rim*=rim;
    V3 color=clay?V3{209,203,193}:p.pigment;
    const bool metal=!clay&&(p.mat==9||p.mat==20);
    const bool hair=!clay&&(p.mat==1||p.mat==2||p.mat==16||p.mat==17||p.mat==21);
    const bool skin=!clay&&(p.mat==0||p.mat==15||p.mat==13);
    float spec=std::pow(sat(dot(n,halfway)),metal?42.f:hair?32.f:skin?20.f:12.f);
    V3 shadow=skin?V3{.69f,.54f,.51f}:V3{.4f,.435f,.54f};
    V3 result=color*lerp(shadow,{1.08f,1.037f,1.012f},.96f*broad+.04f*smooth((diffuse+.08f)*4));
    if(hair){
        float phase=2*pi*p.around+.083f*std::sin(p.along*5.3f+2.7f*std::sin(p.around*2*pi));
        float grain=.43f*std::sin(15*phase+std::sin(p.along*7))+.28f*std::cos(23*phase)+.18f*std::sin(47*phase+.9f)+.11f*std::sin(67*phase);
        float shine=n.y-.27f+.23f*n.x+.048f*grain;
        result=result*(.955f+.247f*grain+.067f*std::cos(7*phase));
        result+=V3{21,12,6}*std::pow(sat(.5f+.65f*grain),4.f);
        result+=V3{29,20,14}*(std::exp(-74*shine*shine)*sat(n.z+.14f)*(.85f+.59f*grain));
    }
    if(metal)result=result*(.68f+.56f*smooth((n.y+.17f)*4))+
        V3{122,112,95}*(.72f*std::pow(sat(1-std::abs(n.y+.44f)),7.f));
    if(!clay&&(p.mat==7||p.mat==22))result=color*1.07f;
    result+=V3{1,.94f,.88f}*(spec*(metal?150.f:hair?17.f:skin?15.f:6.f));
    result+=V3{.74f,.94f,1}*(rim*sat(n.x+.35f*n.y+.14f)*(metal?135.f:hair?102.f:55.f));
    if(!clay&&p.mat==19)result=result*.83f;
    return result*((1-cavity*(skin?.51f:.69f))*(1-edge*(clay?.07f:skin?.013f:.074f)));
}
std::vector<uint8_t> frame(const MeshBuffer& mesh,int size,float degrees,bool wire,bool clay,bool close,int plate=0){
    if(mesh.finish.size()!=mesh.size()||!allowed(mesh.owner)||size<32||size>2048||mesh.size()==0)return {};
    int ss=size<=1024?2:1,W=size*ss;
    V3 low=mesh.pos(0),high=low;
    for(size_t i=1;i<mesh.size();++i){auto q=mesh.pos(i);for(int c=0;c<3;++c){low[c]=std::min(low[c],q[c]);high[c]=std::max(high[c],q[c]);}}
    V3 center=(low+high)*.5f;
    center.y=0;
    float wide=0;
    for(size_t i=0;i<mesh.size();++i){V3 v=mesh.pos(i)-center;wide=std::max(wide,v.x*v.x+v.y*v.y);}
    float span=std::max(std::sqrt(wide)*2,high.z-low.z)*1.085f;
    if(close){center.z=low.z+.652f*(high.z-low.z);span=(high.z-low.z)*.55f;}
    if(plate){
        float pixel=19.71045f/435.f;
        span=724*pixel;
        center={0,0,20.f+186.f*pixel};
        if(plate==1&&degrees==-90){span*=435.f/430.f;center.z=20+181*pixel*(435.f/430.f);}
        if(plate==2){span=19.71045f/429*724;center.z=20.f+180.f*span/724;}
    }
    const float theta=degrees*pi/180.f,cs=std::cos(theta),sn=std::sin(theta);
    auto rotate=[&](V3 p){return V3{cs*p.x+sn*p.y,p.z,sn*p.x-cs*p.y};};
    const float scale=W/std::max(.001f,span);
    std::vector<Pixel> g(size_t(W)*W);std::vector<ViewVertex> vertices(mesh.size());

    for(size_t i=0;i<mesh.size();++i){
        V3 p=rotate(mesh.pos(i)-center)*scale;
        float shift=0;
        if(plate==1){
            const float u=19.71045f/435.f;
            shift=degrees==0?12.f*u:(degrees==-90?-8.f*u:133.f*u-8.55f*.707107f);
        }
        if(plate==2)shift=(degrees==0?68.f:(degrees==-90?26.f:35.f))*(span/724);
        vertices[i]={p.x+W*.5f+shift*scale,W*.5f-p.y,p.z,rotate(mesh.normal(i))};
    }
    for(size_t face=0;face<mesh.indices.size();face+=3){
        const auto id=mesh.indices.data()+face;
        auto& a=vertices[id[0]];auto& b=vertices[id[1]];auto& c=vertices[id[2]];
        const float area=orient(a,b,c.x,c.y);
        if(std::abs(area)<1.e-6f)continue;
        const auto uv=mesh.faceUV(face/3);
        int x0=std::max(0,int(std::floor(std::min({a.x,b.x,c.x})))),x1=std::min(W-1,int(std::ceil(std::max({a.x,b.x,c.x}))));
        int y0=std::max(0,int(std::floor(std::min({a.y,b.y,c.y})))),y1=std::min(W-1,int(std::ceil(std::max({a.y,b.y,c.y}))));
        float iz=1/area;
        float sa=wire?inverseLen(b,c):0,sb=wire?inverseLen(c,a):0,sc=wire?inverseLen(a,b):0;
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
            float ea=orient(b,c,x+.5f,y+.5f),eb=orient(c,a,x+.5f,y+.5f);
            float u=ea*iz,v=eb*iz,w=1-u-v;if(std::min({u,v,w})<-.00001f)continue;
            auto& p=g[y*W+x];float d=u*a.z+v*b.z+w*c.z;if(d<=p.z)continue;
            p.z=d;p.normal=a.n*u+b.n*v+c.n*w;p.mat=mesh.material[id[0]];
            p.pigment=mesh.finish[id[0]].color()*u+mesh.finish[id[1]].color()*v+mesh.finish[id[2]].color()*w;
            p.around=uv[0].u*u+uv[1].u*v+uv[2].u*w;
            p.along=uv[0].v*u+uv[1].v*v+uv[2].v*w;
            if(wire)p.wire=sat(1.23f-std::min({std::abs(ea)*sa,std::abs(eb)*sb,std::abs(w*area)*sc})/(.47f*ss));
        }
    }
    std::vector<uint8_t> out(size_t(size)*size*3);
    for(int row=0;row<size;++row)for(int col=0;col<size;++col){
        V3 total{};
        for(int oy=0;oy<ss;++oy)for(int ox=0;ox<ss;++ox){
            int x=col*ss+ox,y=row*ss+oy;
            auto& p=g[y*W+x];float dx=float(x)/W-.48f,dy=float(y)/W-.44f;
            if(p.z<-99999){
                if(plate){total+=V3{216.f,218.f,229.f};continue;}
                auto shadeBG=wire?V3{19,28,36}:V3{35,47,55};
                total+=shadeBG+(wire?V3{15,22,27}:V3{66,74,72})*std::max(0.f,1-2.14f*(dx*dx+dy*dy));
                continue;
            }
            float cavity=0,edge=0;
            constexpr int dir[8][2]={{1,0},{0,1},{-1,0},{0,-1},{1,1},{-1,1},{-1,-1},{1,-1}};
            for(auto& a:dir){
                for(int step:{ss,ss*4,ss*12}){
                    int tx=std::clamp(x+a[0]*step,0,W-1),ty=std::clamp(y+a[1]*step,0,W-1);
                    float dz=g[ty*W+tx].z-p.z;
                    if(step==ss&&dz<-3.1f*step)edge=1;
                    float facing=p.normal.x*(tx-x)+p.normal.y*(y-ty)+dz*std::abs(p.normal.z);
                    cavity+=sat((facing-.08f*step)/step)*sat(1-std::abs(dz)/(step*7.f));
                }
            }
            total+=shade(p,cavity/15.f,edge,wire,clay);
        }
        for(int i=0;i<3;++i)out[(row*size+col)*3+i]=uint8_t(std::clamp(total[i]/(ss*ss)+.5f,0.f,255.f));
    }
    return out;
}
}
std::vector<uint8_t> renderPNG(const MeshBuffer& mesh,int size,float degrees,bool wire,bool clay){
    auto pixels=frame(mesh,size,degrees,wire,clay,false);if(pixels.empty())return {};
    return makePNG(pixels.data(),size,size,3);
}
bool renderPlate(const std::string& root,const MeshBuffer& mesh,bool hair){
    if(!allowed(mesh.owner))return false;
    constexpr int size=724;
    std::vector<uint8_t> sheet(size*size*9);
    const float angles[]{0,-45,-90};
    for(int i=0;i<3;++i){
        auto rgb=frame(mesh,size,angles[i],false,false,false,hair?2:1);if(rgb.empty())return false;
        for(int y=0;y<size;++y)std::copy_n(rgb.data()+y*size*3,size*3,sheet.data()+(3*y+i)*size*3);
    }
    return writeBytes(root+(hair?"hair.png":"bare.png"),makePNG(sheet.data(),3*size,size,3));
}
bool renderViews(const std::string& root,const MeshBuffer& mesh,int size){
    if(size<64||size>2048)return false;
    const char* names[]{"front","angle","side","back","wire","gray","portrait"};
    const float angles[]{0,-45,-90,180,-32,0,-14};
    const int thumb=std::min(520,size);
    std::vector<uint8_t> sheet(size_t(thumb)*thumb*4*3);
    for(int k=0;k<7;++k){
        auto rgb=frame(mesh,size,angles[k],k==4,k==5,k==6);
        if(rgb.empty()||!writeBytes(root+names[k]+".png",makePNG(rgb.data(),size,size,3)))return false;
        if(k<4)for(int y=0;y<thumb;++y)for(int x=0;x<thumb;++x)for(int c=0;c<3;++c){
            int u=x*size/thumb,v=y*size/thumb,q=std::min(u+1,size-1),r=std::min(v+1,size-1);
            auto get=[&](int i,int j){return rgb[(j*size+i)*3+c];};
            int value=size==thumb?get(u,v):(get(u,v)+get(q,v)+get(u,r)+get(q,r)+2)/4;
            sheet[(((y+k/2*thumb)*2*thumb+x+(k%2)*thumb)*3)+c]=uint8_t(value);
        }
    }
    return writeBytes(root+"views.png",makePNG(sheet.data(),2*thumb,2*thumb,3));
}
}
