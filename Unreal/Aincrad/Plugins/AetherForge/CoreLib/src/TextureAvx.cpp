#if defined(AF_AVX_BACKEND)
#include "TextureRows.inl"
#include <immintrin.h>
namespace af::texture {
namespace {
struct XFloat {
    __m256 q;
    XFloat()=default;
    XFloat(float s):q(_mm256_set1_ps(s)){}
    XFloat(__m256 v):q(v){}
    friend XFloat operator+(XFloat a,XFloat b){return _mm256_add_ps(a.q,b.q);}
    friend XFloat operator-(XFloat a,XFloat b){return _mm256_sub_ps(a.q,b.q);}
    friend XFloat operator*(XFloat a,XFloat b){return _mm256_mul_ps(a.q,b.q);}
    friend XFloat operator/(XFloat a,XFloat b){return _mm256_div_ps(a.q,b.q);}
};
struct XUint {
    __m256i q;
    XUint(uint32_t s):q(_mm256_set1_epi32(int32_t(s))){}
    XUint(__m256i v):q(v){}
    friend XUint operator+(XUint a,XUint b){return _mm256_add_epi32(a.q,b.q);}
    friend XUint operator*(XUint a,XUint b){return _mm256_mullo_epi32(a.q,b.q);}
    friend XUint operator^(XUint a,XUint b){return _mm256_xor_si256(a.q,b.q);}
    friend XUint operator&(XUint a,XUint b){return _mm256_and_si256(a.q,b.q);}
    friend XUint operator>>(XUint a,int s){return _mm256_srl_epi32(a.q,_mm_cvtsi32_si128(s));}
};
struct Avx {
    using F=XFloat;using U=XUint;
    static constexpr int width=8;
    static F lo(F a,F b){return _mm256_min_ps(a.q,b.q);}
    static F hi(F a,F b){return _mm256_max_ps(a.q,b.q);}
    static F sqrt(F a){return _mm256_sqrt_ps(a.q);}
    static F floor(F a){return _mm256_floor_ps(a.q);}
    static F step(F a,F b){return _mm256_and_ps(_mm256_cmp_ps(a.q,b.q,_CMP_GE_OQ),_mm256_set1_ps(1));}
    static U integer(F f){return _mm256_cvttps_epi32(f.q);}
    static F real(U v){return _mm256_cvtepi32_ps(v.q);}
    static U wrap(U i,int shift,int n){
        auto x=_mm256_add_epi32(i.q,_mm256_set1_epi32(shift)),limit=_mm256_set1_epi32(n);
        x=_mm256_add_epi32(x,_mm256_and_si256(_mm256_srai_epi32(x,31),limit));
        return _mm256_sub_epi32(x,_mm256_and_si256(_mm256_cmpgt_epi32(x,_mm256_set1_epi32(n-1)),limit));
    }
    static F load(const float* p){return _mm256_loadu_ps(p);}
    static void store(float* p,F a){_mm256_storeu_ps(p,a.q);}
};
}
void avxRows(Target& target,int first,int end,Scratch& s){Field<Avx>::rows(target,first,end,s);}
}
#endif
