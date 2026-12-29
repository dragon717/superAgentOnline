#if defined(AF_NEON_BACKEND)
#include "TextureRows.inl"
#include <arm_neon.h>
namespace af::texture {
namespace {
struct NFloat {
    float32x4_t q;
    NFloat()=default;
    NFloat(float s):q(vdupq_n_f32(s)){}
    NFloat(float32x4_t v):q(v){}
    friend NFloat operator+(NFloat x,NFloat y){return vaddq_f32(x.q,y.q);}
    friend NFloat operator-(NFloat x,NFloat y){return vsubq_f32(x.q,y.q);}
    friend NFloat operator*(NFloat x,NFloat y){return vmulq_f32(x.q,y.q);}
    friend NFloat operator/(NFloat x,NFloat y){return vdivq_f32(x.q,y.q);}
};
struct NUint {
    uint32x4_t q;
    NUint(uint32_t s):q(vdupq_n_u32(s)){}
    NUint(uint32x4_t v):q(v){}
    friend NUint operator+(NUint x,NUint y){return vaddq_u32(x.q,y.q);}
    friend NUint operator*(NUint x,NUint y){return vmulq_u32(x.q,y.q);}
    friend NUint operator^(NUint x,NUint y){return veorq_u32(x.q,y.q);}
    friend NUint operator&(NUint x,NUint y){return vandq_u32(x.q,y.q);}
    friend NUint operator>>(NUint x,int s){return vshlq_u32(x.q,vdupq_n_s32(-s));}
};
struct Neon {
    using F=NFloat;using U=NUint;
    static constexpr int width=4;
    static F lo(F a,F b){return vminq_f32(a.q,b.q);}
    static F hi(F a,F b){return vmaxq_f32(a.q,b.q);}
    static F sqrt(F a){return vsqrtq_f32(a.q);}
    static F floor(F a){return vrndmq_f32(a.q);}
    static F step(F a,F b){return vreinterpretq_f32_u32(vandq_u32(vcgeq_f32(a.q,b.q),vdupq_n_u32(0x3f800000)));}
    static U integer(F f){return vcvtq_u32_f32(f.q);}
    static F real(U v){return vcvtq_f32_u32(v.q);}
    static U wrap(U i,int delta,int n){
        int32x4_t x=vaddq_s32(vreinterpretq_s32_u32(i.q),vdupq_n_s32(delta)),limit=vdupq_n_s32(n);
        x=vaddq_s32(x,vandq_s32(vshrq_n_s32(x,31),limit));
        return vreinterpretq_u32_s32(vsubq_s32(x,vandq_s32(vreinterpretq_s32_u32(vcgeq_s32(x,limit)),limit)));
    }
    static F load(const float* p){return vld1q_f32(p);}
    static void store(float* p,F a){vst1q_f32(p,a.q);}
};
}
void neonRows(Target& target,int first,int end,Scratch& s){Field<Neon>::rows(target,first,end,s);}
}
#endif
