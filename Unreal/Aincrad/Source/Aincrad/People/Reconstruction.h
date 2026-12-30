#pragma once
#include "People/Performance.h"
#include "../../../Plugins/AetherForge/CoreLib/include/af/Reconstruction.h"

namespace ain::people::rebuild {
using af::reconstruction::Frame;
using af::reconstruction::Layer;
using af::reconstruction::Stage;
using af::reconstruction::Timeline;
using af::reconstruction::ramp;
using af::reconstruction::scatter;

// A shot may be sampled by the game or by the offline camera. Everything
// below is in world metres. The camera is the centre of the headset.
struct Subject {
    V foot{},eye{};
    double height=1.;
    uint32_t seed=0;
    const char* digits="0123456789";
    double elevation(V q)const{return sat((q.z-foot.z)/height);}
    double sweep(V q)const{
        const auto p=(q-foot)/height;
        return .035+.93*sat(1.-p.z+.105*p.x-.055*p.y);
    }
};
inline uint32_t dye(uint32_t a,uint32_t b,double t){
    auto channel=[&](int bit){
        return uint32_t((a>>bit&255)*(1.-t)+(b>>bit&255)*t+.5)<<bit;
    };
    return channel(0)|channel(8)|channel(16);
}
constexpr uint32_t porcelain=0xbac5d3,thread=0xffc663;
struct Surface {
    Layer layer=Layer::Form;
    // Remove an interim mannequin as the corresponding cloth arrives.
    bool underneath=false;
    // Optional signed cut coordinate for an authored origin (palm, horn,
    // clasp). A negative value hides a vertex until the front arrives.
    double cut=2.;
};
struct Pattern {
    const Subject& actor;
    const Frame& f;
    Mesh& mesh;
    static constexpr uint32_t missing=~0u;
    struct Point { double distance=0.;uint32_t index=missing; };
    std::vector<Point> samples;
    V right,up,facing;
    double glyphScale=1.,threadWidth=0.;
    Pattern(const Subject& subject,const Frame& frame,Mesh& result):actor(subject),f(frame),mesh(result){
        mesh.clear();
        facing=unit(actor.eye-actor.foot-Z*(actor.height*.53));
        if(length(facing)<.8)facing=Y;
        right=unit(cross(Z,facing));
        if(length(right)<.8)right=X;
        up=unit(cross(facing,right));
        const auto range=length(actor.eye-actor.foot)/actor.height;
        glyphScale=std::clamp(.60*range,1.,1.34);
        threadWidth=actor.height*.00155*glyphScale;
    }
    void mark(V a,V b,double radius,uint32_t rgb){
        const auto side=unit(cross(b-a,facing))*radius;
        if(dot(side,side)<1.e-15)return;
        const uint32_t i=uint32_t(mesh.vertices.size());
        for(V p:{a-side,b-side,b+side,a+side})
            mesh.add({p,facing,0.,0.,rgb,.08f,0.,SurfaceGroup::Trace});
        mesh.quad(i,i+1,i+2,i+3);
    }
    void symbol(V p,char c,double size,uint32_t rgb){
        const auto mask=af::reconstruction::glyph(c);
        const V x=right*(size*.277),y=up*(size*.50);
        const V pts[]={p-x+y,p+x+y,p+x,p+x-y,p-x-y,p-x};
        for(int j=0;j<6;++j)if(mask&(1u<<j))mark(pts[j],pts[(j+1)%6],size*.073,rgb);
        if(mask&64u)mark(pts[2],pts[5],size*.073,rgb);
        if(mask&128u)mark(p-y,p-y+up*size*.14,size*.087,rgb);
    }
    // Values come from the recipe. The surface, including its animation,
    // supplies the endpoints. Stable addresses keep digits on the same
    // patch when the camera moves or the frame is evaluated a second time.
    void print(const Mesh& source,unsigned count,const uint16_t* sites=nullptr){
        if(f.code<.001||!count||source.indices.empty()||!actor.digits||!*actor.digits)return;
        size_t chars=0;while(actor.digits[chars])++chars;
        for(unsigned i=0;i<count;++i){
            const unsigned k=actor.seed+i*7u;
            const auto tri=sites?sites[i]:af::reconstruction::hash(k)%(source.indices.size()/3);
            const auto* ids=source.indices.data()+3*tri;
            const auto& v=source.vertices[ids[0]];
            const double a0=std::sqrt(scatter(k+13)),b0=scatter(k+19);
            const V anchor=v.position*(1.-a0)+source.vertices[ids[1]].position*(a0*b0)+
                           source.vertices[ids[2]].position*(a0*(1.-b0));
            const double h=actor.elevation(anchor);
            const double delay=.106*scatter(k+1);
            const double pull=ramp(f.t-delay*.11,.0,.045+.034*h);
            const double emit=f.code*(1.-ramp(f.form,h-.096+delay,h+.042+delay));
            if(emit<.018)continue;
            const double a=2.*pi*scatter(k+2)+3.2*pull;
            const V orbit=actor.foot+Z*(actor.height*(.015+.94*scatter(k+3)))+
                radial(a)*(actor.height*(.22+.17*scatter(k+4)));
            const auto p=orbit+(anchor-orbit)*pull+v.normal*(.0036*actor.height);
            const uint32_t colour=dye(0xffab34,0xfff0b0,scatter(k+5));
            symbol(p,actor.digits[(i+actor.seed)%chars],actor.height*(.0115+.0065*scatter(k+6))*emit*glyphScale,colour);
        }
    }
    // A ribbon of metrology values winds onto the cross-section while
    // the surface is being spun, sewn or dyed.
    void stream(){
        if(f.code<=.002||!actor.digits||!*actor.digits)return;
        const double level=f.garment>0.?.78*(1.-f.garment):f.feature>0.?1.-f.feature*.22:f.form;
        const double scale=actor.height;
        size_t chars=0;while(actor.digits[chars])++chars;
        for(int strand=0;strand<3;++strand)for(int j=0;j<22;++j){
            const double v=j/22.;
            const double t=f.t*5.4+strand*.37+v;
            const double u=t-std::floor(t);
            const double a=(strand+f.t)*pi*.667+u*2.13;
            const double distance=(.116+.41*(1.-u)*(1.-u))*scale;
            const double z=.022+.850*level+.046*strand+.102*std::sin(u*pi)-.064*(1.-u);
            const auto p=actor.foot+Z*(scale*z)+radial(a)*distance;
            const double size=.019*scale*f.code*glyphScale*ramp(u,0.,.18)*(1.-ramp(u,.82,1.));
            if(size>.0002)symbol(p,actor.digits[(j+strand*11)%chars],size,thread);
        }
    }
    double edge(V p,Surface tag)const{
        if(tag.cut<1.5)return tag.cut;
        const auto layer=tag.layer;
        double q=layer==Layer::Form?.021+.951*actor.elevation(p):actor.sweep(p);
        if(layer==Layer::Feature)q=.025+.95*sat((q-.019)*2.47);
        const double delta=f.front(layer)-q;
        if(!tag.underneath)return delta;
        return std::min(delta,actor.sweep(p)+.018-f.garment);
    }
    Vertex shade(Vertex v,double dist)const{
        const double u=f.dye-actor.sweep(v.position);
        const double paint=ramp(u,-.027,.027);
        const double finish=ramp(f.light*(1.+.08*actor.elevation(v.position)),0.,1.);
        const double seam=1.-ramp(std::min(std::abs(u),std::abs(dist)),.001,.010);
        v.color=dye(dye(porcelain,v.color,paint),thread,seam);
        v.rough=float(.69+(v.rough-.69)*finish);
        v.metal=float(v.metal*finish);
        if(finish<.01){
            v.finish=ClothFinish::None;v.damp=0;
            v.surface=SurfaceGroup::Clay;
        }
        return v;
    }
    template<class Classify>void draw(const Mesh& source,Classify classify){
        if(source.indices.empty())return;
        const auto& vertices=source.vertices;
        samples.resize(vertices.size());
        for(size_t i=0;i<vertices.size();++i)samples[i]={edge(vertices[i].position,classify(i)),missing};
        auto shared=[&](uint32_t i){
            auto& v=samples[i];
            if(v.index==missing)v.index=mesh.add(shade(vertices[i],v.distance));
            return v.index;
        };
        // Clip actual indexed triangles. A moving edge crosses long sleeves
        // continuously instead of exposing a row of disconnected faces.
        for(size_t j=0;j+2<source.indices.size();j+=3){
            const auto* tri=&source.indices[j];
            const bool a=samples[tri[0]].distance>=0.,b=samples[tri[1]].distance>=0.,c=samples[tri[2]].distance>=0.;
            if(!a&&!b&&!c)continue;
            if(a&&b&&c){
                const auto x=shared(tri[0]),y=shared(tri[1]),z=shared(tri[2]);
                mesh.tri(x,y,z);continue;
            }
            uint32_t face[4];int n=0;
            V seam[2];int ends=0;
            for(int i=0;i<3;++i){
                const auto x=tri[i],y=tri[(i+1)%3];
                const double s=samples[x].distance,t=samples[y].distance;
                if(s>=0.)face[n++]=shared(x);
                if((s>=0.)==(t>=0.))continue;
                const double q=s/(s-t);
                auto v=vertices[x];const auto& w=vertices[y];
                v.position=v.position+(w.position-v.position)*q;
                v.normal=unit(v.normal+(w.normal-v.normal)*q);
                v.u+=(w.u-v.u)*q;v.v+=(w.v-v.v)*q;
                seam[ends++]=v.position;
                face[n++]=mesh.add(shade(v,0.));
            }
            for(int k=2;k<n;++k)mesh.tri(face[0],face[k-1],face[k]);
            if(ends==2){
                const auto front=facing*(threadWidth*.91);
                mark(seam[0]+front,seam[1]+front,threadWidth,0xffc45f);
            }
        }
    }
};
} // namespace ain::people::rebuild
