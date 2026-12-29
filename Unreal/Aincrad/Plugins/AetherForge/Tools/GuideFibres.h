#pragma once
#include "af/GeoSynth.h"
#include <fstream>
#include <string>
#include <array>
namespace af::review {
// Filaments are sampled from the swept solid sections. No images or templates are read by this pass.
inline bool fibres(std::ostream& out,const GeoRecipe& recipe,const MeshBuffer& mesh){
    if(recipe.owner!=AssetKind::Character||mesh.owner!=recipe.owner)return false;
    if(!out)return false;
    constexpr unsigned steps=32;
    uint32_t lines=0;
    const uint32_t header[]={0x31474641U,0,steps};
    out.write(reinterpret_cast<const char*>(header),sizeof(header));
    size_t first=0,index=0;
    for(const auto& p:recipe.parts){
        if(p.shape==Shape::Figure||p.shape==Shape::Capelet||p.shape==Shape::Solid)break;
        const unsigned count=p.sides;
        unsigned rings=p.steps+1;
        if(p.shape==Shape::Oval)rings=p.steps-1;
        if(p.shape==Shape::Loft)rings=unsigned((p.sections.size()-1)*p.steps)+1;
        if(p.shape==Shape::Cap)rings=p.steps*2;
        if(p.shape==Shape::Ring)rings=p.steps;
        if(p.shape==Shape::Lathe)rings=unsigned(p.profile.size());
        unsigned childSteps=std::min(24,p.steps*2/3);
        size_t size=rings*count+(p.shape==Shape::Ring?0:2)+p.children*((childSteps+1)*5+2);
        if(!index&&recipe.joinedNeck())--size;
        if(first+size>mesh.size())return false;
        const bool brow=p.shape==Shape::Sweep&&p.material==21&&p.a.z>30.f;
        const bool lash=p.shape==Shape::Sweep&&p.material==3&&p.sections.empty();
        const bool isHair=p.shape==Shape::Sweep&&(p.material==1||p.material==2||p.material==16||p.material==17);
        const size_t base=first;first+=size;index++;
        if(!isHair&&!brow&&!lash)continue;
        std::vector<V3> center(rings);
        for(unsigned i=0;i<rings;++i){
            for(unsigned j=0;j<count;++j)center[i]+=mesh.pos(base+i*count+j);
            center[i]=center[i]/float(count);
        }
        auto section=[&](int r,float theta){
            unsigned row=unsigned(std::clamp(r,0,int(rings)-1));
            auto get=[&](int col){return mesh.pos(base+row*count+(col+int(count))%int(count));};
            float f=(theta-std::floor(theta))*count;int j=int(f);
            return cubic(get(j-1),get(j),get(j+1),get(j+2),f-j,true);
        };
        float width=length(mesh.pos(base+(rings/2)*count)-center[rings/2]);
        float total=0;
        for(unsigned i=1;i<rings;++i)total+=length(center[i]-center[i-1]);
        if(isHair&&(total<1.2f||width<.017f))continue;
        int amount=brow?int(7+7*smooth((std::abs(p.a.x)-.94f)/1.11f)):lash?8:std::clamp(int(103*width+11),9,172);
        for(int strand=0;strand<amount;++strand){
            auto random=[&](int key){
                return float(hash64(recipe.seed^(index*131071u+strand*128u+key))>>40)/16777216.f;
            };
            float theta=(strand+.92f*random(0))/amount;
            float phase=random(1)*2*pi,drift=(random(2)-.5f)*.135f;
            float lift=(.067f+.118f*random(3))*std::min(1.f,width*2);
            float width0=.0041f+.0046f*random(5);
            bool stray=(strand%13)==2;
            if(stray){lift+=.126f*random(6);width0*=.77f;}
            float limit=.838f+.161f*random(7);
            uint16_t meta[]={uint16_t(p.material),uint16_t(65535*random(8))};
            out.write(reinterpret_cast<const char*>(meta),sizeof(meta));
            for(unsigned step=0;step<steps;++step){
                float f=float(step)/(steps-1),t=f*limit;
                float turn=theta+drift*f+.018f*std::sin(5*f+phase);
                float u=t*(rings-1);int i=std::min(int(u),int(rings)-2);float h=u-i;
                V3 at=cubic(section(i-1,turn),section(i,turn),section(i+1,turn),section(i+2,turn),h,true);
                V3 c=lerp(center[i],center[i+1],h);
                V3 outward=unit(at-c);
                float amountOut=lift*(.67f+.38f*std::sin((5.f+5*random(9))*t+phase));
                at+=outward*(lerp(-.081f,amountOut,smooth(f*8.f))*(1-.31f*t));
                if(stray)at+=outward*((.09f+.41f*random(11))*std::sin(pi*f));
                float freeTip=smooth((f-.54f)/.46f)*std::min(1.f,total/15.f);
                const float curl=2*pi*(f+random(12));
                at+=V3{std::sin(curl),std::cos(curl),-1.2f}*(freeTip*(stray?.86f:.27f)*random(13));
                if(brow||lash){
                    const float sign=c.x<0?-1.f:1.f;
                    const float span=brow?.249f:.049f;
                    const float skew=(random(16)-.5f)*span;
                    const float bend=(random(17)-.5f)*span;
                    float rise=(random(18)-.5f)*span*.75f;
                    float dx=(skew+f*bend)*.91f;
                    float slope=(center.back().y-center.front().y)/std::max(.096f,std::abs(center.back().x-center.front().x));
                    at=c+V3{sign*dx,(brow?slope*dx:0.f)-.013f*std::sin(pi*f)+.011f*(1-f),
                        (brow?1.46f:1.0f)*(rise+.65f*f*skew)*std::sin(1.49f*f+.68f)};
                    width0=(brow?.0042f:.0046f)*(.71f+.75f*random(19));
                    if(brow){
                        float tip=smooth((std::abs(c.x)-4.05f)/1.03f);
                        at=lerp(at,c,.63f*tip);
                        width0*=(.39f+.61f*smooth((std::abs(c.x)-.94f)/1.12f))*(1-.58f*tip);
                    }
                }
                float radius=width0*(.99f-.915f*f*f);
                const float coords[]={at.x,at.y,at.z,radius};
                out.write(reinterpret_cast<const char*>(coords),sizeof(coords));
            }
            ++lines;
        }
    }
    out.seekp(4);out.write(reinterpret_cast<const char*>(&lines),sizeof(lines));out.seekp(0,std::ios::end);
    return bool(out);
}
inline bool fibres(const std::string& file,const GeoRecipe& recipe,const MeshBuffer& mesh){
    std::ofstream out(file,std::ios::binary);
    if(!fibres(out,recipe,mesh))return false;
    out.close();
    return bool(out);
}
}
