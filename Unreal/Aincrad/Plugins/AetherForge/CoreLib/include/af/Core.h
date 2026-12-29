#pragma once
#include "AssetScope.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <thread>
#include <type_traits>
#include <vector>

namespace af {
constexpr float pi=3.14159265358979323846f;
struct V3 {
    float x{},y{},z{};
    float& operator[](int i){return i==0?x:(i==1?y:z);}
    float operator[](int i) const{return i==0?x:(i==1?y:z);}
    V3 operator+(V3 b) const {return {x+b.x,y+b.y,z+b.z};}
    V3 operator-(V3 b) const {return {x-b.x,y-b.y,z-b.z};}
    V3 operator-() const {return {-x,-y,-z};}
    V3 operator*(float t) const {return {x*t,y*t,z*t};}
    V3 operator/(float t) const {return *this*(1.f/t);}
    V3 operator*(V3 b) const {return {x*b.x,y*b.y,z*b.z};}
    V3& operator+=(V3 b){*this=*this+b;return *this;}
};
inline float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V3 cross(V3 a,V3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float length(V3 a){return std::sqrt(dot(a,a));}
inline V3 unit(V3 a,V3 fallback={0,0,1}){auto v=dot(a,a);return v>1e-24f?a/std::sqrt(v):fallback;}
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline float lerp(float a,float b,float t){return a+(b-a)*t;}
inline V3 lerp(V3 a,V3 b,float t){return a+(b-a)*t;}
inline float smooth(float t){t=sat(t);return t*t*(3-2*t);}
inline bool finite(V3 a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
inline V3 cubic(V3 a,V3 b,V3 c,V3 d,float u,bool catmull=false) {
    if(catmull)return b+((c-a)+((a*2-b*5+c*4-d)+(b*3-c*3+d-a)*u)*u)*(.5f*u);
    float v=1-u;return a*(v*v*v)+b*(3*v*v*u)+c*(3*v*u*u)+d*(u*u*u);
}
uint64_t hash64(uint64_t x);
uint64_t digestBytes(const void* bytes,size_t n,uint64_t start=14695981039346656037ull);
template<class T> uint64_t digestVec(const std::vector<T>& v,uint64_t h=14695981039346656037ull){
    return digestBytes(v.data(),v.size()*sizeof(T),h);
}
class Arena {
    std::unique_ptr<std::byte[]> storage;
    std::byte* base{};
    size_t capacity{},used{},peakUsed{};
public:
    explicit Arena(size_t bytes);
    Arena(const Arena&)=delete;
    Arena& operator=(const Arena&)=delete;
    template<class T> T* take(size_t n){
        static_assert(std::is_trivially_copyable_v<T> && alignof(T)<=64);
        size_t start=(used+63)&~size_t(63);
        if(start>capacity || n>(capacity-start)/sizeof(T))return nullptr;
        used=start+n*sizeof(T); peakUsed=std::max(peakUsed,used);
        return reinterpret_cast<T*>(base+start);
    }
    void reset(){used=0;}
    size_t peak()const{return peakUsed;}
};
// One producer publishes an immutable batch. Workers claim disjoint indices with fetch_add.
class Jobs {
    using Task=void(*)(void*,size_t);
    struct Impl;
    std::unique_ptr<Impl> impl;
    void dispatch(size_t count,Task fn,void* context);
public:
    explicit Jobs(unsigned threads=0);
    ~Jobs();
    Jobs(const Jobs&)=delete;
    Jobs& operator=(const Jobs&)=delete;
    unsigned count()const;
    template<class F> void run(size_t n,F&& f){
        using T=std::remove_reference_t<F>;
        dispatch(n,[](void* ctx,size_t i){(*static_cast<T*>(ctx))(i);},std::addressof(f));
    }
};
}
