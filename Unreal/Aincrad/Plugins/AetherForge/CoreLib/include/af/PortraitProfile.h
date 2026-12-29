#pragma once
#include "GeoSynth.h"
namespace af {
// Four pairs specify mouth half-width/height, smile/scale, eye location and eye half-width/iris radius.
// Local coordinates are centimetres. A single field shapes the cheek, lips and orbital rim.
struct PortraitProfile {
    float mouthX,mouthZ,lift,scale,eyeX,eyeZ,eyeHalf,iris,globe,centreY,arch;
    explicit PortraitProfile(const Part& p):mouthX(p.profile[0].radius),mouthZ(p.profile[0].axial),
        lift(p.profile[1].radius),scale(p.profile[1].axial),eyeX(p.profile[2].radius),eyeZ(p.profile[2].axial),
        eyeHalf(p.profile[3].radius),iris(p.profile[3].axial),
        globe(p.profile.size()==8?p.profile[7].radius:0),centreY(p.profile.size()==8?p.profile[7].axial:0),arch(p.d.x*.1f){}
    static float bell(float x){return std::abs(x)>4.1f?0.f:std::exp(-x*x);}
    static float bump(float x,float z,float cx,float cz,float sx,float sz){
        return bell((x-cx)/sx)*bell((z-cz)/sz);
    }
    struct Lip {float contact,upper,lower,fall;};
    Lip vermilion(float x) const {
        float r=std::abs(x)/mouthX;
        float arc=std::min(1.f,r*r);
        float h=std::max(.01f,1-r*r);
        float upper=scale*(.60f+.111f*bell((r-.225f)/.215f)-.035f*bell(r/.115f))*h;
        float lower=scale*.934f*std::pow(h,1.38f);
        float contact=mouthZ+lift*arc*arc-.053f*scale*bell(r/.216f)+.011f*std::sin(9*r);
        return {contact,upper,lower,smooth((1.06f-r)/.22f)};
    }
    struct Lids {float upper,lower,factor;};
    Lids aperture(float x) const{
        float u=sat((std::abs(x)-eyeX+eyeHalf)/(2*eyeHalf));
        float s=std::max(.0001f,4*u*(1-u));
        float line=eyeZ+scale*(-.437f+.486f*u);
        return {line+scale*.702f*std::pow(s,.93f)*(1.20f-.40f*u),
                line-scale*.308f*std::pow(s,.892f)*(.85f+.30f*u),s};
    }
    float irisDistance(float x,float z)const{return std::hypot(std::abs(x)-eyeX,z-eyeZ-.012f*scale);}
    // Positive distances point towards the viewer. The front corneal cap
    // meets the sclera at the limbus. This same envelope seats the lid margins.
    float cornea(float d) const {
        if(d>=iris||!globe)return 0;
        float rc=iris*1.356f;
        auto rise=[&](float r){return std::sqrt(r*r-d*d)-std::sqrt(r*r-iris*iris);};
        return (rise(rc)-rise(globe))*smooth((iris-d)/(.105f*iris));
    }
    float opticalDepth(float x,float z)const {
        float d=irisDistance(x,z);
        return -centreY+std::sqrt(std::max(0.f,globe*globe-d*d))+cornea(d);
    }
    float socket(float x,float z,float surface)const{
        if(globe==0)return surface;
        const float u=(std::abs(x)-eyeX)/eyeHalf;
        const float dz=z-eyeZ;
        if(std::abs(u)>1.5f||std::abs(dz)>1.77f*scale||irisDistance(x,z)>=globe)return surface;
        auto lids=aperture(x);
        float above=(z-lids.upper)/scale,below=(lids.lower-z)/scale;
        float dist=std::max(above,below);
        const float sphere=opticalDepth(x,z);
        const float opening=smooth((1.037f-std::abs(u))/.229f);
        const float roll=.115f*bell((above-.137f)/.218f)+.098f*bell((below-.124f)/.231f);
        const float thickness=roll+.075f*smooth(dist/.23f);
        float visible=smooth((.077f-dist)/.151f)*opening;
        float target=sphere+scale*(thickness-.296f*visible);
        float seat=smooth((1.49f-std::abs(dz/scale))/1.04f)*smooth((1.052f-std::abs(u))/.271f);
        seat*=smooth((.62f-dist)/.49f)*smooth((globe-irisDistance(x,z))/(.423f*scale));
        // The lacrimal lake is a short, moist continuation of the lower
        // rim. Its medial boundary is not a continuation of the black lash.
        float lake=bump(u,dz/scale,-.865f,-.318f,.167f,.124f);
        float underside=surface+(target-surface)*seat*(1-.168f*smooth((-u-.58f)/.32f))+.087f*scale*lake;
        underside-=.053f*scale*bump(u,dz/scale,-.911f,-.258f,.186f,.285f);
        // Outside the opening, keep upper and lower lids in front of the globe.
        const float safe=sphere+scale*(.035f-.304f*visible);
        float gap=underside-safe;
        return .5f*(underside+safe+std::sqrt(gap*gap+.0036f*scale*scale));
    }
    static float naris(float a){return 2.01f+.125f*(a-.77f)-.69f*(a-.79f)*(a-.79f);}
    float browFraction(float x)const{return sat(((std::abs(x)-eyeX)/eyeHalf+1.34f)/3.03f);}
    float browHeight(float x)const{
        float t=browFraction(x);
        float peak=bell((t-.619f)/.415f);
        return eyeZ+scale*(1.594f+.211f*t+.308f*peak-.302f*smooth((t-.68f)/.387f)+arch*peak);
    }
    float depth(float x,float z)const {
        const float ax=std::abs(x),per=(ax-eyeX)/eyeHalf;
        const float a=ax/scale,b=(z-mouthZ)/scale,e=(z-eyeZ)/scale;
        // The malar plane carries the outside corner. Keep this separate from the
        // local lid rolls, or a change to the eye opening will also flatten the cheek.
        float d=.437f*bump(a,e,4.84f,-1.52f,1.48f,2.17f)
               +.268f*bump(a,e,4.64f,1.03f,1.37f,1.07f)
               +.103f*bump(a,e,0,.65f,1.35f,1.077f)
               +.11f*bump(a,e,0,-1.64f,.98f,.97f)
               +.188f*bump(a,e,4.53f,-2.89f,1.09f,1.28f)
               -.090f*bump(a,b,0,-1.74f,1.59f,.84f)
               +.103f*bump(a,b,3.56f,.96f,1.146f,1.12f)
               -.057f*bump(a,b,2.92f,.306f,.203f,.279f);
        if(std::abs(e)<3.4f&&std::abs(per)<2){
            const auto lid=aperture(x);
            const float above=(z-lid.upper)/scale,below=(lid.lower-z)/scale;
            float wrap=smooth((1.20f-std::abs(per))/.31f);
            d+=.184f*bell((above-.127f)/.222f)*wrap;
            d-=.097f*bell((above-.322f)/.099f)*wrap;
            d+=.097f*bell((below-.065f)/.221f)*wrap;
            d+=.068f*bell((below-.27f)/.44f)*bell(per/.81f);
            d-=.026f*bell((below-.58f)/.23f)*bell(per/.74f);
            d-=.086f*bump(per,e,-.87f,-.51f,.33f,.33f);
            d-=.099f*bump(per,e,.99f,.088f,.261f,.187f);
            d+=.255f*bump(per,e,.32f,-1.165f,.91f,.99f);
        }
        if(std::abs(b)<2.8f && a<4.6f){
            auto l=vermilion(ax);
            float dy=(z-l.contact)/scale;
            float top=l.upper/scale,low=l.lower/scale;
            float softness=bell(ax/(mouthX*.91f));
            // Separate the two convex lip pads with a recessed line of contact.
            // Make their projections die out before the corners of the smile.
            float crest=.372f*bell((dy-.81f*top)/(.069f+top*.56f));
            float cushion=.357f*bell((dy+.526f*low)/(.081f+low*.57f));
            const float seal=.065f*bell(dy/.123f);
            d+=(crest+cushion-seal)*l.fall*(.46f+.54f*softness);
            d+=.136f*bump(a,b,.42f,1.12f,.75f,.46f);
            d-=.075f*bump(a,b,.16f,-1.09f,1.24f,.279f);
            d-=.140f*bump(ax,dy,mouthX*.99f,.018f,.205f,.191f);
            d-=.093f*bump(ax,b,mouthX+1.38f,.393f,.201f,.327f);
            d-=.021f*bump(a,b,0,1.082f,.207f,.57f);
            d+=.033f*bump(a,b,.358f,1.15f,.19f,.645f);
            d+=.073f*bump(a,b,1.46f,.37f,.68f,.991f);
            d-=.029f*bump(a,b,0,-1,.92f,.372f);
        }
        if(a<3.2f && b>.7f && b<8.1f){
            // Form the alar wing on either side of the tip. The crease wraps round
            // it, and the sill rises towards the outside of each nostril.
            const float sill=naris(a);
            const float rim=1.418f+.045f*(b-2.36f)-.52f*(b-2.36f)*(b-2.36f);
            d+=.533f*bump(a,b,1.123f,2.39f,.322f,.474f);
            d-=.108f*bump(a,b,.779f,2.36f,.24f,.42f);
            d+=.069f*bump(a,b,.38f,2.99f,.311f,.341f);
            d-=.221f*bump(a,b,.787f,sill,.226f,.105f);
            d-=.175f*bump(a,b,rim+.051f,2.344f,.127f,.461f);
            d+=.165f*bump(a,b,.026f,1.937f,.264f,.276f);
            d-=.212f*bump(a,b,0,1.749f,.86f,.24f);
            d+=.069f*bump(a,b,.46f,3.66f,.223f,1.116f);
        }
        return d*scale;
    }
    // The underside of the chin rises towards the hyoid before the profile
    // descends down the throat. The mandibular angle rises towards the ramus.
    // A paired, shallow SCM contour travels from the mastoid towards the
    // medial clavicles. The head and entire visible neck share the same rings.
    static void jawAndNeck(const Part& p,V3& v,float anterior,float side,float apex,float back){
        const float chin=p.profile[6].axial;
        float h=v.z-chin;
        if(h>5.58f)return;
        const float f=sat(anterior);
        const float under=1.177f*bell((h+.66f)/.417f);
        const float returnPlane=2.11f*bell((h+.71f)/3.27f)*smooth((3.57f-h)/1.81f);
        // The submental pad belongs to the anterior arc only. Outside that
        // arc compute neck depth independently, so the nape cannot buckle.
        if(h<3.73f){
            float plane=h+returnPlane*side*side*smooth((anterior+.472f)/1.07f);
            float core=p.profile[6].radius+.032f*h+4.93f*smooth((plane+.53f)/4.37f);
            float extend=(apex-core)*smooth((3.73f-h)/1.42f)*smooth((h+2.12f)/1.23f);
            float upper=apex-extend;
            float projected=.5f*(upper-back)+.5f*(upper+back)*anterior;
            projected+=extend*f*f*(.56f+.44f*f);
            v.y=-projected;
        }
        v.z+=under*f*f*f+returnPlane*side*side*smooth((anterior+.472f)/1.07f);
        const float angle=std::acos(std::clamp(anterior,-1.f,1.f));
        const float sternum=sat((4.74f-h)/10.7f);
        const float axis=1.711f-1.128f*sternum;
        const float scm=(.126f*bell((angle-axis)/.26f)-.026f*bell((angle-axis+.271f)/.185f))*
                         smooth((3.68f-h)/1.8f)*smooth((h+6.9f)/1.7f);
        const float larynx=.089f*bell(angle/.278f)*bell((h+2.32f)/1.31f);
        const float nape=.147f*bell((angle-2.67f)/.38f)*bell((h+2.21f)/4.f);
        const float pad=scm+larynx+nape;
        // Leave a small hollow below the mandibular angle. The width
        // returns towards the trapezius, preserving the neck base dimensions.
        float hollow=.401f*bell((v.z-chin+.89f)/2.28f)*smooth((3.33f-h)/1.72f);
        v.x+=side*(pad-hollow);v.y-=anterior*pad;
    }
    // Let the cervical fascia soften the planar transition into the
    // masseter. Filter by chord length, not by ring index: the lip and chin
    // sections are deliberately much denser than those down the nape.
    static void fairNeck(MeshBuffer& mesh,const Part& p,int rows){
        const float chin=p.profile[6].axial,unit=p.profile[6].radius/4.26f;
        std::vector<V3> strip(rows);
        for(int j=0;j<p.sides;++j){
            int last=0;
            while(last<rows){
                V3 v=mesh.pos(last*p.sides+j);
                strip[last++]=v;
                if(v.z>chin+5.8f*unit)break;
            }
            for(int i=1;i+1<last;++i){
                V3 v=strip[i];
                float z=(v.z-chin)/unit;
                if(z>4.47f||z<-5.94f)continue;
                float side=smooth((std::abs(v.x)/unit-1.37f)/2.16f);
                float back=smooth((v.y/unit+1.95f)/3.4f);
                float weight=smooth((z+6.01f)/1.27f)*smooth((4.44f-z)/1.27f)*
                             std::max(side,back);
                if(weight<=0)continue;
                float sigma=unit*(.44f+.26f*side+.29f*bell((z-2.75f)/1.26f)+.59f*back);
                V3 total{};float mass=0;
                for(int k=i;;--k){
                    if(k<1)break;
                    float d=length(strip[k]-v)/sigma;
                    if(d>2.65f)break;
                    float t=bell(d)*length(strip[k+1]-strip[k-1]);
                    total+=strip[k]*t;mass+=t;
                }
                for(int k=i+1;k+1<last;++k){
                    float d=length(strip[k]-v)/sigma;
                    if(d>2.65f)break;
                    float t=bell(d)*length(strip[k+1]-strip[k-1]);
                    total+=strip[k]*t;mass+=t;
                }
                if(mass>.001f){
                    V3 out=lerp(v,total/mass,weight*.87f);int idx=i*p.sides+j;
                    mesh.x[idx]=out.x;mesh.y[idx]=out.y;mesh.z[idx]=out.z;
                }
            }
        }
    }
    // Lift the mandibular angle in Cartesian space *after* fairing. Applying
    // this to the original ring heights instead folds the submental return.
    static void mandibularAngle(MeshBuffer& m,const Part& p){
        for(size_t i=0;i<m.size();++i){
            float x=std::abs(m.x[i]),z=m.z[i]-p.profile[6].axial;
            float side=smooth((x-1.9f)/2.8f);
            float h=bell((z-.49f)/2.7f)*smooth((4.4f-z)/1.6f);
            m.z[i]+=.69f*side*h*bell((m.y[i]+2.23f)/3.67f);
        }
    }
    uint8_t tint(float x,float z,uint8_t base) const {
        if(std::abs(x)>mouthX*1.04f||std::abs(z-mouthZ)>1.33f*scale)return base;
        const auto l=vermilion(x);
        auto h=z-l.contact;
        if(std::abs(h)<.064f*scale)return 14;
        if(h<l.upper&&h>-l.lower)return 13;
        return base;
    }
};
inline bool hasPortrait(const Part& p){return p.shape==Shape::Loft&&(p.profile.size()==4||p.profile.size()==6||p.profile.size()==8);}
}
