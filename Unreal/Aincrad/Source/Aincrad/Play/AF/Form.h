#pragma once
// Numeric controls shared between the native GM and the freestanding viewer.
// Units are thousandths of a millimetre, degree or dimensionless coefficient.
namespace ain::afedit {
enum class Key {
#define AF_ROW(key,...) key,
#include "Parameters.inl"
#undef AF_ROW
    Count
};
struct Range {
    const char *id,*cn,*tw,*en,*unit;
    int lo,hi,step,seed[8];
};
constexpr int count=int(Key::Count);
inline constexpr Range rows[count]={
#define AF_ROW(key,cn,tw,en,unit,lo,hi,step,...) {#key,cn,tw,en,unit,lo,hi,step,{__VA_ARGS__}},
#include "Parameters.inl"
#undef AF_ROW
};
static_assert(count==50);
inline constexpr int starts[]={0,9,19,29,39,50};
constexpr int rowCount(int section){return starts[section+1]-starts[section];}
struct Form {
    int delta[count]{};
    unsigned revision=0;
    bool active()const{for(int n:delta)if(n)return true;return false;}
    int value(int actor,int index)const{return rows[index].seed[actor]+delta[index];}
    double fraction(int actor,int index)const{
        const auto& r=rows[index];return double(value(actor,index)-r.lo)/(r.hi-r.lo);
    }
    bool set(int actor,int index,int measured){
        if(actor<0||actor>=8||index<0||index>=count)return false;
        const auto& r=rows[index];
        int next=(measured<r.lo?r.lo:measured>r.hi?r.hi:measured)-r.seed[actor];
        if(delta[index]==next)return false;
        delta[index]=next;revision++;return true;
    }
    bool rail(int actor,int index,double t){
        if(index<0||index>=count||!__builtin_isfinite(t))return false;
        const auto& r=rows[index];t=t<=0.?0.:t>=1.?1.:t;
        return set(actor,index,r.lo+int(t*(r.hi-r.lo)/r.step+.5)*r.step);
    }
    void clear(int section=-1){
        if(section>=5)return;
        for(int i=section<0?0:starts[section];i<(section<0?count:starts[section+1]);i++)delta[i]=0;
        revision++;
    }
};
struct BoundPoint {unsigned short data[8];};
struct Proportions {float values[15];};
static_assert(sizeof(BoundPoint)==16&&sizeof(Proportions)==60);
// IEEE binary16 storage, converted exactly on platforms without native FP16.
inline float scalar(unsigned short v){
    const int exponent=(v>>10)&31;
    const int fraction=v&1023;
    if(!exponent)return (v&32768?-fraction:fraction)*(1.f/16777216.f);
    unsigned bits=(unsigned(v&32768)<<16)|(unsigned(exponent+112)<<23)|(unsigned(fraction)<<13);
    float x;__builtin_memcpy(&x,&bits,4);return x;
}
struct vec2 {
    float x,y;
    vec2(float a=0,float b=0):x(a),y(b){}
    vec2 operator+(vec2 v)const{return {x+v.x,y+v.y};}
    vec2 operator-(vec2 v)const{return {x-v.x,y-v.y};}
    vec2 operator/(float f)const{return {x/f,y/f};}
    vec2 operator*(float f)const{return {x*f,y*f};}
    vec2& operator/=(float f){*this=(*this)/f;return *this;}
};
struct vec3 {
    float x,y,z;
    vec3(float a=0,float b=0,float c=0):x(a),y(b),z(c){}
    vec3(vec2 v,float c):x(v.x),y(v.y),z(c){}
    vec3 operator+(vec3 v)const{return {x+v.x,y+v.y,z+v.z};}
    vec3 operator-(vec3 v)const{return {x-v.x,y-v.y,z-v.z};}
    vec3 operator*(float f)const{return {x*f,y*f,z*f};}
};
struct vec4 {float x,y,z,w;};
struct BrowSurface {
    static constexpr int width=289,height=81;
    float ink[4]{};
    unsigned short depth[width*height]{};
};
struct Field {
    const BrowSurface* surface=nullptr;
    vec4 browDye{};
    vec4 sizes{},mouthFrame{},browFrame{},changed{},nativePoint{};
    vec3 heights{};
    float control[count][2]{};
    bool active=false;
    Field(const Proportions& traits,const Form* form,int actor,const BrowSurface* support=nullptr){
        if(!form||actor<0||actor>=8)return;
        active=form->active();surface=support;
        if(!active&&!surface)return;
        if(surface)browDye={surface->ink[0],surface->ink[1],surface->ink[2],surface->ink[3]};
        const auto* a=traits.values;
        sizes={a[0],a[1],a[2],a[3]};mouthFrame={a[4],a[5],a[6],a[7]};
        browFrame={a[8],a[9],a[10],a[11]};heights={a[12],a[13],a[14]};
        for(int i=0;i<count;i++){
            const int base=rows[i].seed[actor];
            control[i][0]=float(base)*.001f;control[i][1]=float(base+form->delta[i])*.001f;
            if(!form->delta[i])continue;
            if(i<9)changed.x=1;
            else if(i<29)changed.y=1;
            else if(i<39)changed.z=1;
            else changed.w=1;
        }
    }
    static float min(float a,float b){return a<b?a:b;}
    static float max(float a,float b){return a>b?a:b;}
    static float abs(float a){return __builtin_fabsf(a);}
    static float sign(float v){return v<0?-1.f:v>0?1.f:0.f;}
    static float round(float a){return float(int(a+(a<0?-.5f:.5f)));}
    static float radians(float a){return a*.017453292519943295f;}
    static float clamp(float a,float lo,float hi){return min(hi,max(lo,a));}
    static float length(vec2 a){return __builtin_sqrtf(a.x*a.x+a.y*a.y);}
    static vec2 mix(vec2 a,vec2 b,float w){return a+(b-a)*w;}
    static float mix(float a,float b,float w){return a+(b-a)*w;}
    // The freestanding build has no libc. Range reduction keeps the
    // exponent polynomial within ±ln(2)/2 and the angle within ±pi.
    static float exp(float x){
        if(x< -80.f)return 0.f;
        int n=int(round(min(x,80.f)*1.44269504089f));
        float y=min(x,80.f)-n*.69314718056f;
        unsigned bits=unsigned(127+n)<<23;
        float factor;__builtin_memcpy(&factor,&bits,4);
        return factor*(1.f+y*(1.f+y*(.5f+y*(1.f/6.f+y*(1.f/24.f+y*(1.f/120.f+y*(1.f/720.f+y/5040.f)))))));
    }
    static float log(float x){
        // Only used for log(1+exp(-abs(t))). Input is in [1,2].
        float a=(x-1.f)/(x+1.f),v=a*a;
        return 2.f*a*(1.f+v*(1.f/3.f+v*(1.f/5.f+v*(1.f/7.f+v*(1.f/9.f+v/11.f)))));
    }
    static float tanh(float x){float f=exp(-2.f*x);return (1.f-f)/(1.f+f);}
    static float sin(float x){
        x-=round(x*.15915494309f)*6.28318530718f;
        if(x>1.57079633f)x=3.14159265f-x;
        if(x< -1.57079633f)x=-3.14159265f-x;
        float v=x*x;
        return x*(1.f-v*(1.f/6.f-v*(1.f/120.f-v*(1.f/5040.f-v*(1.f/362880.f-v/39916800.f)))));
    }
    static float cos(float x){return sin(1.57079633f-x);}
    static float tan(float x){return sin(x)/cos(x);}
    float skinY(float x,float z)const{
        if(!surface)return 0;
        constexpr int width=BrowSurface::width;
        const float u=clamp((x+72.f)*2.f,0.f,288.f),v=clamp(z*2.f,0.f,80.f);
        const int i=int(min(287.f,u)),j=int(min(79.f,v));
        auto* p=surface->depth+j*width+i;
        return mix(mix(scalar(p[0]),scalar(p[1]),u-i),
                   mix(scalar(p[width]),scalar(p[width+1]),u-i),v-j);
    }
#define AF_VALUE(id) control[int(Key::id)][key]
#define AF_BASE(id) control[int(Key::id)][0]
#include "Field.inl"
#undef AF_VALUE
#undef AF_BASE
    vec2 rootLayer(const BoundPoint& point,vec3 local,vec3 displacement){
        if(!surface||point.data[3]!=0||local.z<=-6||local.z>=48||abs(local.x)>=79||
           local.y+mouthFrame.z<53.f)return {};
        return browCoat(local,displacement,1);
    }
    unsigned recolor(const BoundPoint& point,vec3 p,vec3 offset,unsigned rgb){
        if(!active||changed.z+changed.w==0.f)return rgb;
        const float factor=rootLayer(point,p,offset).x;
        if(!factor)return rgb;
        auto byte=[&](int shift,float dye){
            float current=float((rgb>>shift)&255);
            return unsigned(clamp(mix(current,255.f*dye,factor),0.f,255.f)+.5f)<<shift;
        };
        return byte(16,browDye.x)|byte(8,browDye.y)|byte(0,browDye.z);
    }
    vec3 evaluate(const BoundPoint& point,vec3 local){
        if(!active)return {};
        auto* a=point.data;
        nativePoint={scalar(a[0]),scalar(a[1]),scalar(a[2]),scalar(a[3])};
        vec3 src(nativePoint.x,nativePoint.y,nativePoint.z);
        if(nativePoint.w>=61.f){
            if(changed.z+changed.w==0.f)return {};
            vec3 centre(scalar(a[4]),scalar(a[5]),scalar(a[6]));
            float t=scalar(a[7]);
            return moveFibre(local,src,centre,t);
        }
        if(changed.x==0.f&&(src.y<=39.f||src.z< -114.357f||src.z>61.643f||abs(src.x)>=87.f))return {};
        if(changed.x+changed.y==0.f&&abs(src.z)>44.f)return {};
        return shift(src,{scalar(a[4]),scalar(a[5]),scalar(a[6])});
    }
};
} // ain::afedit
