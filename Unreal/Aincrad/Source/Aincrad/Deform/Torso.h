#pragma once
// Reduced-order compliant torso, in chest-local millimetres (+Y anterior).
// No STL or system calls. The stand-alone editor compiles this exact code to
// WASM and the runtime instantiates it once per wearer, not once per eye.
namespace ain::thorax {
inline float minf(float a,float b){return a<b?a:b;}
inline float maxf(float a,float b){return a>b?a:b;}
inline float clampf(float x,float lo,float hi){return maxf(lo,minf(hi,x));}
inline float ramp(float x){x=clampf(x,0,1);return x*x*(3-2*x);}
inline float sq(float x){return x*x;}
struct Vec {
    float x=0,y=0,z=0;
    Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    Vec operator*(float k)const{return {x*k,y*k,z*k};}
    float norm2()const{return x*x+y*y+z*z;}
};
inline Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Vec normalized(Vec a){return a*(1.f/__builtin_sqrtf(maxf(1.e-12f,a.norm2())));}
inline Vec limit(Vec v,float length){return v.norm2()>length*length?normalized(v)*length:v;}
// Two masses coupled through a Kelvin-Voigt link. The deep muscle anchor
// connects to the ribs. The superficial layer also receives garment support.
// Backward Euler solves the two coupled velocities in one 2-by-2 system.
struct LayerPair {
    float base=0,soft=0,vBase=0,vSoft=0;
    void advance(float dt,float acc,float omega,float compliance,float damping,float support,float lateral){
        const float ha=omega*omega/compliance;
        const float ca=2*damping*__builtin_sqrtf(ha);
        const float kb=ha*7.5f,cb=2.25f*ca;
        const float kg=ha*support*1.72f,cg=ca*support*1.3f;
        const float b=dt*(cb+dt*kb),k=dt*(ca+dt*ha),g=dt*(cg+dt*kg);
        const float ratio=.48f;
        const float rhsBase=vBase+dt*(-kb*base+ratio*ha*(soft-base)-acc);
        const float rhsSoft=vSoft+dt*(-ha*(soft-base)-kg*soft-acc+lateral);
        const float a00=1+b+k*ratio,a11=1+k+g;
        const float det=a00*a11-k*k*ratio;
        vBase=(a11*rhsBase+k*ratio*rhsSoft)/det;
        vSoft=(a00*rhsSoft+k*rhsBase)/det;
        base+=dt*vBase;soft+=dt*vSoft;
    }
};
struct Settings {
    float compliance=1,damping=.34f,support=.24f,bulk=1,subcutis=1;
    float softness()const{
        return clampf(compliance*(.42f+.37f*bulk+.21f*subcutis),.36f,1.73f);
    }
};
struct Site {
    float weight=0,base=0,across=0;
};
struct Body {
    LayerPair axis[2][3]{};
    Settings settings{};
    void clear(){for(auto& r:axis)for(auto& a:r)a={};}
    void advance(float dt,Vec acceleration,Vec angular={}){
        if(!(dt>=0&&dt<=.15f&&acceleration.norm2()<1.e12f&&angular.norm2()<1.e12f)){clear();return;}
        if(dt==0)return;
        int steps=int(dt*120-.0001f)+1;
        float h=dt/steps;
        acceleration=limit(acceleration,16000);
        angular=limit(angular,5500);
        float soft=settings.softness(),d=clampf(settings.damping,.22f,1.f),s=clampf(settings.support,0,1);
        for(int k=0;k<steps;++k){
            for(int j=0;j<3;++j){
                float dep=axis[1][j].soft-axis[0][j].soft;
                for(int i=0;i<2;++i){
                    Vec drive=acceleration+angular*(i?1.f:-1.f);
                    float value=j==0?drive.x:j==1?drive.y:drive.z;
                    axis[i][j].advance(h,value,j==0?26.3f:j==1?24.4f:20.7f,soft,d,s,(i?-1:1)*dep*32);
                }
            }
        }
    }
    Vec offset(int side,bool deep=false)const{
        auto a=axis[side];
        if(deep)return limit({a[0].base,a[1].base,a[2].base},5.f);
        return limit({a[0].soft,a[1].soft,a[2].soft},19.8f);
    }
    // Skin weights are evaluated once at bind time. Both lobes blend into
    // the sternum, axillary fascia and rib margin with zero boundary slope.
    static Site bind(Vec p,float frame=1,float trunk=1){
        float x=__builtin_fabsf(p.x)/frame,z=p.z/trunk;
        float t=ramp((p.y/frame-25)/49);
        float d=sq((x-53.5f)/82)+sq(z/(z>0?108.f:85.f));
        float root=t*ramp(1-(d-.12f)/.88f);
        return {root,t*ramp(1-(sq(x/146)+sq(z/139)))*(1-root),ramp((p.x/frame+25)/50)};
    }
    Vec displacement(Site p)const{
        const Vec superficial=offset(0)*(1-p.across)+offset(1)*p.across;
        const Vec deep=offset(0,true)*(1-p.across)+offset(1,true)*p.across;
        return superficial*p.weight+deep*p.base;
    }
};
struct Probe {
    Vec centre{};
    float radius=0;
    // Contact with a sphere arriving from the front. Limit the front
    // coordinate at each actual sample, allowing tangential slip.
    float clearance(Vec p)const{
        float d=sq(radius)-sq(centre.x-p.x)-sq(centre.z-p.z);
        return d>0?centre.y-__builtin_sqrtf(d)-p.y:10000.f;
    }
};
// The envelope has compliant skin over a stiffer deep layer and a hard rib
// stop. No impulse is applied to a tracked hand or a tracked headset.
struct Compression {
    float surface=0,deep=0;
    static Compression from(float amount,float adipose){
        float fat=clampf(adipose,.6f,1.45f);
        float travel=clampf(amount,0.f,18.f+16.f*fat);
        float deep=travel/(2.85f+2.6f*fat)+maxf(0,travel-16*fat)*.115f;
        return {travel,deep};
    }
};
}
