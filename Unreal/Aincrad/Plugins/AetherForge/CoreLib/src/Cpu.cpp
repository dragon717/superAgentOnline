#include "TextureInternal.h"
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#endif
namespace af::texture {
bool hasAvx2(){
#if defined(AF_AVX_BACKEND) && defined(AF_AVX_TEST_HOST)
    return true;
#elif defined(AF_AVX_BACKEND) && defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
    int info[4]{};__cpuid(info,1);
    if((info[2]&(1<<27))==0||(info[2]&(1<<28))==0||(_xgetbv(0)&6)!=6)return false;
    __cpuidex(info,7,0);return (info[1]&(1<<5))!=0;
#elif defined(AF_AVX_BACKEND) && (defined(__i386__)||defined(__x86_64__))
    return __builtin_cpu_supports("avx2");
#else
    return false;
#endif
}
bool hasNeon(){
#if defined(AF_NEON_BACKEND) && (defined(__aarch64__)||defined(_M_ARM64))
    return true;
#else
    return false;
#endif
}
#if !defined(AF_AVX_BACKEND)
void avxRows(Target& target,int first,int end,Scratch& scratch){scalarRows(target,first,end,scratch);}
#endif
#if !defined(AF_NEON_BACKEND)
void neonRows(Target& target,int first,int end,Scratch& scratch){scalarRows(target,first,end,scratch);}
#endif
}
