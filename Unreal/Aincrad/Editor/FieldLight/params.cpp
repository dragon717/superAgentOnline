// Export directly from the player slider definitions. No UE SDK is needed.
#include "../../Source/Aincrad/Play/SpatialSettings.h"
#include <cctype>
#include <cstdio>
#include <string>
int main(){
    namespace field=ain::play;
    const field::SpatialSettings defaults;
    std::putchar('{');
    for(int i=0;i<field::worldCount;++i){
        const auto r=field::rangeFor(field::surfaceTab+i/field::worldRows,i%field::worldRows);
        std::string key=field::worldKeys[i];
        key[0]=char(std::tolower(static_cast<unsigned char>(key[0])));
        std::printf("%s\"%s\":[%g,%g,%g,%g,%g]",i?",":"",key.c_str(),defaults.*r.member,r.lo,r.hi,r.quantum,r.nudge);
    }
    std::puts("}");
}
