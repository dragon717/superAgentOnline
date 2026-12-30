#pragma once
#include <cstdint>
namespace af::garment {
// Base cut on a measured mannequin. Lengths remain in mm until evaluated
// against the moving skeleton. Dyes are unlit sRGB values.
struct Workwear {
    const char* name;
    double roll,hem,boot,ease;
    uint32_t sleeve,trouser,leather,body,trim;
    constexpr bool valid()const{
        return roll>=0.&&roll<=1.&&hem>0.&&hem<1600.&&boot>80.&&boot<750.&&ease>=0.&&ease<80.&&
            (sleeve|trouser|leather|body|trim)<=0xffffffu;
    }
    constexpr bool rolled()const{return roll<1.;}
};
constexpr uint32_t srgb(const char (&s)[7]){
    uint32_t out=0;
    for(int i=0;i<6;++i){
        const char c=s[i];
        if(c>='a'&&c<='f')out=out*16u+10u+unsigned(c-'a');
        else if(c>='0'&&c<='9')out=out*16u+unsigned(c-'0');
        else return 0x1000000u;
    }
    return out;
}
}
