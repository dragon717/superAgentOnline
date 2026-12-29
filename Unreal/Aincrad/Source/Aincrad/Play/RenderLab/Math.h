#pragma once
// Scalar helpers use the same IEEE arithmetic on arm64 and freestanding Wasm.
// No allocation, IO, host timer, network or third-party shader runtime.
namespace ain::lesson {
constexpr float piL=3.14159265358979323846f,tau=2.f*piL;
inline float low(float x,float y){return x<y?x:y;}
inline float high(float x,float y){return x>y?x:y;}
inline float clamp(float x,float a=0.f,float b=1.f){return low(b,high(a,x));}
inline int limit(int x,int a,int b){return x<a?a:x>b?b:x;}
inline float absf(float x){return __builtin_fabsf(x);}
inline float root(float x){return __builtin_sqrtf(high(x,0.f));}
inline float sq(float x){return x*x;}
inline float fifth(float x){return sq(sq(x))*x;}
inline float floorL(float x){return __builtin_floorf(x);}
inline float fract(float x){return x-floorL(x);}
inline float ramp(float a,float b,float x){
    float s=clamp((x-a)/(b-a));return s*s*(3-2*s);
}
inline float blend(float a,float b,float t){return a+(b-a)*t;}
inline float rad(float x){return x*(piL/180.f);}
inline float sine(float x){
    x-=floorL(x/tau+.5f)*tau;
    if(x>piL*.5f)x=piL-x;
    if(x< -piL*.5f)x=-piL-x;
    const float u=x*x;
    return x*(1.f+u*(-.16666666667f+u*(.00833333333f+u*(-.0001984127f+u*(.00000275573f-u*.0000000250521f)))));
}
inline float cosine(float x){return sine(x+piL*.5f);}
inline float angle(float y,float x){
    float a=absf(x),b=absf(y);
    if(a+b<1.e-15f)return 0;
    float t=low(a,b)/high(a,b),s=t*t;
    float phi=t*(.999866f+s*(-.3302995f+s*(.180141f+s*(-.085133f+s*.0208351f))));
    if(b>a)phi=piL*.5f-phi;
    if(x<0)phi=piL-phi;
    return y<0?-phi:phi;
}
inline float naturalExp(float x){
    x=clamp(x,-80,80);
    int n=int(floorL(x*1.44269504f+.5f));
    float t=x-n*.69314718056f;
    unsigned u=unsigned(n+127)<<23;float a;__builtin_memcpy(&a,&u,4);
    return a*(1+t*(1+t*(.5f+t*(1.f/6+t*(1.f/24+t*(1.f/120+t/720))))));
}
inline float logL(float v){
    if(v<=1.e-30f)return -69.07755f;
    unsigned bits;__builtin_memcpy(&bits,&v,4);
    int n=int(bits>>23)-127;
    bits=(bits&0x7fffffu)|0x3f800000u;float m;__builtin_memcpy(&m,&bits,4);
    float x=(m-1)/(m+1),s=x*x;
    return n*.69314718056f+2*x*(1+s*(1.f/3+s*(1.f/5+s*(1.f/7+s*(1.f/9+s/11)))));
}
inline float power(float a,float e){return a<=0?0:naturalExp(logL(a)*e);}
inline float fall(float r){return naturalExp(-r);}
inline float length2(float x,float y){return root(x*x+y*y);}
inline unsigned mixBits(unsigned k){
    k^=k>>16;k*=0x7feb352du;k^=k>>15;k*=0x846ca68bu;return k^(k>>16);
}
inline float randf(unsigned k){return float(mixBits(k)>>8)*(1.f/16777216);}
inline float random2(int x,int y){return randf(unsigned(x)*0x6c8e9cf5u^unsigned(y)*0xa3b19535u);}
struct V2 {
    float x,y;
    constexpr V2():x(0),y(0){}
    constexpr V2(float a,float b):x(a),y(b){}
    V2 operator+(V2 v)const{return {x+v.x,y+v.y};}
    V2 operator-(V2 v)const{return {x-v.x,y-v.y};}
    V2 operator-()const{return {-x,-y};}
    V2 operator*(float s)const{return {x*s,y*s};}
    V2 operator/(float s)const{return *this*(1/s);}
    V2& operator+=(V2 v){x+=v.x;y+=v.y;return *this;}
    V2& operator-=(V2 v){x-=v.x;y-=v.y;return *this;}
};
inline V2 polar(float a,float r=1){return {cosine(a)*r,sine(a)*r};}
inline V2 turn(V2 v,float a){V2 r=polar(a);return {r.x*v.x-r.y*v.y,r.y*v.x+r.x*v.y};}
inline V2 perp(V2 v){return {-v.y,v.x};}
inline float dot(V2 a,V2 b){return a.x*b.x+a.y*b.y;}
inline float cross(V2 a,V2 b){return a.x*b.y-a.y*b.x;}
inline float mag(V2 v){return root(dot(v,v));}
inline V2 unit(V2 v){return v/high(.000001f,mag(v));}
inline V2 blend(V2 a,V2 b,float t){return a+(b-a)*t;}
struct Vec {
    float x,y,z;
    constexpr Vec():x(0),y(0),z(0){}
    constexpr explicit Vec(float a):x(a),y(a),z(a){}
    constexpr Vec(float a,float b,float c):x(a),y(b),z(c){}
    constexpr Vec(V2 a,float b):x(a.x),y(a.y),z(b){}
    Vec operator+(Vec v)const{return {x+v.x,y+v.y,z+v.z};}
    Vec operator-(Vec v)const{return {x-v.x,y-v.y,z-v.z};}
    Vec operator-()const{return {-x,-y,-z};}
    Vec operator*(float s)const{return {x*s,y*s,z*s};}
    Vec operator*(Vec v)const{return {x*v.x,y*v.y,z*v.z};}
    Vec operator/(float s)const{return *this*(1/s);}
    Vec& operator+=(Vec v){x+=v.x;y+=v.y;z+=v.z;return *this;}
    Vec& operator*=(float s){x*=s;y*=s;z*=s;return *this;}
    V2 xy()const{return {x,y};}
};
inline float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float mag(Vec v){return root(dot(v,v));}
inline Vec unit(Vec v){return v/high(mag(v),1.e-9f);}
inline Vec reflect(Vec v,Vec n){return v-n*(2*dot(n,v));}
inline Vec blend(Vec a,Vec b,float t){return a+(b-a)*t;}
inline Vec rotY(Vec p,float u){V2 r=turn({p.x,p.z},u);return {r.x,p.y,r.y};}
inline Vec rotX(Vec p,float u){V2 r=turn({p.y,p.z},u);return {p.x,r.x,r.y};}
inline float luma(Vec c){return dot(c,{.2126f,.7152f,.0722f});}
inline Vec linear(Vec c){return c*c;}
inline Vec display(Vec c){return {root(c.x),root(c.y),root(c.z)};}
inline float reinhard(float a){return a/(1+high(0,a));}
inline Vec tone(Vec c){return display({reinhard(c.x),reinhard(c.y),reinhard(c.z)});}
inline constexpr Vec rgb(unsigned c){return {float((c>>16)&255)/255.f,float((c>>8)&255)/255.f,float(c&255)/255.f};}
inline constexpr Vec night=rgb(0x0b1523),slate=rgb(0x20364a),sky=rgb(0x74cafa),aqua=rgb(0x52e2ba),
    ivory=rgb(0xf5f6e9),amber=rgb(0xffbf63),rose=rgb(0xff7067),lilac=rgb(0xb791fc),sea=rgb(0x167e84);
inline float boxDist(V2 p,V2 halfSize){
    float x=absf(p.x)-halfSize.x,y=absf(p.y)-halfSize.y;
    return length2(high(x,0),high(y,0))+low(high(x,y),0);
}
inline float checker(float x,float y){return float((int(floorL(x))+int(floorL(y)))&1);}
inline float noise(float x,float y){
    int i=int(floorL(x)),j=int(floorL(y));float fx=x-i,fy=y-j;
    auto fade=[](float t){return t*t*t*(10+t*(6*t-15));};
    auto g=[&](int a,int b){
        // Eight equally spaced unit gradient directions.
        int r=int(random2(i+a,j+b)*8);
        float u=fx-a,v=fy-b;
        if(r&1){float k=u;u=v;v=k;}
        return (r&2?-1.f:1.f)*(r&4?.70710678f*(u+(r&1?-v:v)):u);
    };
    float u=fade(fx);
    return blend(blend(g(0,0),g(1,0),u),blend(g(0,1),g(1,1),u),fade(fy));
}
inline float fractal(float x,float y,int n=4){
    float c=0,a=.72f;
    for(int j=0;j<n;++j){
        c+=noise(x,y)*a;a*=.5f;
        float u=1.6f*x+1.2f*y+2.53f;y=1.6f*y-1.2f*x+6.57f;x=u;
    }return c+.5f;
}
} // namespace ain::lesson
