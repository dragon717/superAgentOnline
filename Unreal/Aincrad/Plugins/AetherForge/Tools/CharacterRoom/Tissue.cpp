// Fixed-topology, single-subject binding for the room. The same torso state
// is projected into all cameras. Coordinates are wearer-local millimetres.
#include "Deform/Torso.h"
using namespace ain::thorax;
using Index=unsigned;
namespace {
constexpr Index Max=95000,MaxTri=Max*3;
struct Input {Vec position,normal;};
struct Vertex {Vec pos,normal;float strain,deep;};
struct Face {Index i,j,k;};
static Input input[Max];
static Vertex output[Max];
static Site sites[Max];
static Face faces[MaxTri];
static Index count,triangles;
static Body body;
static float sx=1,sz=1,originZ=0;
static float scores[16];
static float reserve[Max],volumeGradient[Max];
static Vec original(Index i){return input[i].position;}
static double wedge(Vec a,Vec b,Vec c){
    // Integral y dx dz. The patch boundary is fixed, so its change equals
    // the signed difference in enclosed volume even with an open neck.
    return double((b.z-a.z)*(c.x-a.x)-(b.x-a.x)*(c.z-a.z))/6.;
}
static double restVolume=0;
static void recalc(){
    for(Index i=0;i<count;++i)output[i].normal={};
    for(Index i=0;i<triangles;++i){
        Face f=faces[i];
        auto &a=output[f.i],&b=output[f.j],&c=output[f.k];
        Vec n=cross(b.pos-a.pos,c.pos-a.pos);
        a.normal=a.normal+n;b.normal=b.normal+n;c.normal=c.normal+n;
    }
    for(Index i=0;i<count;++i){
        auto& a=output[i];
        if(a.normal.norm2()<1.e-10f)a.normal=input[i].normal;
        else a.normal=normalized(a.normal);
    }
}
}
extern "C" {
void* tissueInput(){return input;}
void* tissueOutput(){return output;}
void* tissueFaces(){return faces;}
void* tissueStats(){return scores;}
unsigned tissueMax(){return Max;}
unsigned tissueFaceMax(){return MaxTri;}
int tissueBind(unsigned n,unsigned nt,float xScale,float zScale,float height){
    count=triangles=0;
    if(!n||n>Max||nt>MaxTri||!nt||!(xScale>.65f&&xScale<1.4f&&zScale>.55f&&zScale<1.8f))return 0;
    sx=xScale;sz=zScale;originZ=height;
    body.clear();restVolume=0;
    float apex=-1000;
    for(Index i=0;i<n;++i){
        Vec p=original(i);
        if(!(p.norm2()<1.e8f))return 0;
        p.z-=originZ;
        sites[i]=Body::bind(p,sx,sz);
        if(sites[i].weight>.6f)apex=maxf(apex,p.y);
    }
    if(apex<30)return 0;
    for(Index i=0;i<nt;++i){
        Face f=faces[i];if(f.i>=n||f.j>=n||f.k>=n)return 0;
        Vec a=original(f.i),b=original(f.j),c=original(f.k);
        restVolume+=wedge(a,b,c)*(a.y+b.y+c.y);
    }
    count=n;triangles=nt;scores[0]=apex;return 1;
}
void tissueReset(){body.clear();}
void tissueTune(float compliance,float damping,float support,float bulk,float subcutis){
    body.settings={compliance,damping,support,bulk,subcutis};
}
void tissueStep(float dt,float x,float y,float z,float roll){
    body.advance(dt,{x,y,z},{0,0,roll});
}
// The calibration platen has a 47 mm rounded nose. The front contact is
// distributed between layers and compensating expansion is returned to the
// surrounding low-pressure area. Do not correct pinned skin at the edge.
void tissueSolve(float x,float y,float z,float radius){
    if(!count)return;
    const Probe pad{{x,y,z},radius>0?radius+.25f:0.f};
    float maxPush=0,deep=0;
    const auto l=body.offset(0),r=body.offset(1);
    for(Index i=0;i<count;++i){
        auto& a=output[i];auto b=sites[i];
        a.pos=original(i)+body.displacement(b);a.strain=a.deep=0;
        float movable=b.weight+b.base;
        reserve[i]=movable;
        if(radius>0&&movable>.0001f){
            const float gap=pad.clearance(a.pos);
            // A soft edge avoids a hard ring just outside contact.
            float depth=.5f*(__builtin_sqrtf(gap*gap+6.25f)-gap);
            if(gap>8)depth*=1-ramp((gap-8)/8);
            auto load=Compression::from(depth,body.settings.subcutis);
            a.pos.y-=load.surface;
            a.strain=load.surface;a.deep=load.deep;
            maxPush=maxf(maxPush,a.strain);deep=maxf(deep,a.deep);
            reserve[i]*=ramp((gap-2)/17);
        }
        volumeGradient[i]=0;
    }
    // The sphere is convex. Keep the corners of every nearby facet on
    // the outside of a common tangent plane. Projecting just the vertices
    // otherwise leaves an intersecting chord through the middle of the face.
    if(radius>0)for(Index i=0;i<triangles;++i){
        Face f=faces[i];
        auto& a=output[f.i];auto& b=output[f.j];auto& c=output[f.k];
        if(a.strain+b.strain+c.strain<=.025f)continue;
        auto delta=(a.pos+b.pos+c.pos)*(1.f/3)-pad.centre;
        if(delta.norm2()>sq(radius+4))continue;
        Vec n=normalized(delta);
        if(n.y>-.37f)continue;
        auto push=[&](Index j){
            auto& v=output[j];
            auto u=v.pos-pad.centre;
            float depth=(pad.radius-(u.x*n.x+u.y*n.y+u.z*n.z))/(-n.y);
            if(depth<=0||sites[j].weight+sites[j].base<.001f)return;
            auto load=Compression::from(v.strain+depth,body.settings.subcutis);
            v.pos.y-=load.surface-v.strain;
            v.strain=load.surface;v.deep=load.deep;
            maxPush=maxf(maxPush,load.surface);deep=maxf(deep,load.deep);
            reserve[j]=0;
        };
        push(f.i);push(f.j);push(f.k);
    }
    double newVolume=0;
    for(Index i=0;i<triangles;++i){
        Face f=faces[i];
        Vec a=output[f.i].pos,b=output[f.j].pos,c=output[f.k].pos;
        double g=wedge(a,b,c);
        newVolume+=g*(a.y+b.y+c.y);
        volumeGradient[f.i]+=float(g);volumeGradient[f.j]+=float(g);volumeGradient[f.k]+=float(g);
    }
    double freeArea=0;
    for(Index i=0;i<count;++i)freeArea+=volumeGradient[i]*reserve[i];
    float recovery=__builtin_fabs(freeArea)>1.?clampf(float((restVolume-newVolume)/freeArea),-9,9):0;
    float penetration=0;
    for(Index i=0;i<count;++i){
        auto& a=output[i];float shift=reserve[i]*recovery;
        if(radius>0&&reserve[i]>0)shift=minf(shift,pad.clearance(a.pos));
        float was=a.pos.y;a.pos.y+=shift;
        newVolume+=volumeGradient[i]*(a.pos.y-was);
        if(radius>0)penetration=maxf(penetration,radius-__builtin_sqrtf((a.pos-pad.centre).norm2()));
    }
    recalc();
    scores[1]=l.z;scores[2]=r.z;scores[3]=r.x;scores[4]=r.y;
    scores[5]=maxPush;scores[6]=deep;scores[7]=penetration;
    scores[8]=float(__builtin_fabs(restVolume-newVolume)*.001);
    scores[9]=recovery;scores[10]=body.offset(1,true).z;
}
}
