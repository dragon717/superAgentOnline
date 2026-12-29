#pragma once
#include "PortraitProfile.h"

namespace af {
// Pigment and wetness change across the same eyelid margin, lip seal and nasal
// sill used to model the skin. No reference image coordinates enter this pass.
// The A02 swatches are lit sRGB clusters (Tools/courier_palette.py), interpreted
// as colour targets, not calibrated reflectance measurements.
inline Finish portraitFinish(const PortraitProfile& h,V3 p,bool optical){
    const float x=std::abs(p.x),z=p.z;
    const float u=(x-h.eyeX)/h.eyeHalf, e=(z-h.eyeZ)/h.scale;
    const float a=x/h.scale,b=(z-h.mouthZ)/h.scale;
    auto bell=PortraitProfile::bell;
    auto spot=PortraitProfile::bump;
    auto lid=h.aperture(x);
    if(optical){
        const float d=h.irisDistance(x,z)/h.iris;
        const float t=std::atan2(z-h.eyeZ,x-h.eyeX);
        const float twist=t+.024f*std::sin(t*9+4*d)+.013f*std::sin(t*15-7*d);
        float ray=std::sin(39*twist+1.49f*d)+std::sin(23*twist-4*d)+.49f*std::sin(61*twist);
        V3 iris=lerp({57,37,31},{114,78,48},sat(.49f-.81f*e+.125f*ray));
        iris=lerp(iris,{39,25,20},smooth((d-.716f)/.25f));
        iris=lerp({28,18,17},iris,smooth((d-.395f)/.088f));
        V3 white=lerp({227,206,186},{174,104,92},smooth((std::abs(u)-.64f)*2.08f));
        float rim=bell((lid.upper-z)/(.288f*h.scale));
        V3 eye=lerp(white,iris,smooth((1.047f-d)*9.f))*(1-.49f*rim);
        return Finish::pack(eye,.126f+.093f*smooth((d-.931f)/.164f));
    }
    V3 pigment={240,174,142};
    float moisture=0.f;
    const float facing=smooth((-p.y-3.68f*h.scale)/(2.83f*h.scale));
    if(facing<=0)return Finish::pack(pigment,.485f);
    auto layer=[&](float f,V3 c){pigment=lerp(pigment,c,sat(f*facing));};
    if(std::abs(e)<4.72f){
        layer(.191f*spot(u,e-.23f*u,.742f,-2.31f,1.21f,1.22f)+.146f*spot(a,e,0,-2.98f,1.2f,.67f),{218,99,84});
        float wrap=smooth((1.238f-std::abs(u))/.587f);
        float crease=(z-lid.upper)/h.scale;
        float rim=(lid.lower-z)/h.scale;
        layer(wrap*(.321f*bell((crease-.218f)/.539f)+.192f*bell((rim-.088f)/.404f)),{126,59,42});
        layer(wrap*(.29f*bell((crease-.31f)/.081f)+.38f*bell(crease/.098f)+.29f*bell(rim/.073f)),{69,29,23});
        float lake=spot(u,e,-.853f,-.338f,.144f,.133f);
        layer(.465f*lake+.134f*spot(u,e,-.918f,-.356f,.253f,.172f),{170,70,58});
        moisture+=lake+wrap*.33f*bell(rim/.124f);
        layer(wrap*.101f*bell((rim-.26f)/.106f),{253,217,187});
        float t=h.browFraction(x);
        float width=(.411f-.119f*t-.067f*bell(t/.18f))*(1-.72f*smooth((t-.63f)/.36f));
        float fade=smooth(t/.191f)*smooth((1.f-t)*5.7f);
        layer(.59f*fade*bell((z-h.browHeight(x))/(h.scale*width)),{61,37,29});
        layer(.174f*spot(u,e,.32f,1.16f,1.25f,.67f),{119,83,69});
    }
    // Sparse, deterministic dermal variation on the cheek. Model-space
    // positions are identical across lighting, camera and wardrobe changes.
    if(a>1.13f&&a<5.84f&&e<-.573f&&e>-3.26f){
        float dx=p.x*2.92f,dz=z*4.16f;
        int ix=int(std::floor(dx)),iz=int(std::floor(dz));
        auto r=hash64(uint32_t(ix)*61719u+uint32_t(iz));
        float cx=ix+.14f+.72f*float((r>>8)&255)/255;
        float cz=iz+.14f+.72f*float((r>>16)&255)/255;
        if((r&255)<59)layer(.213f*spot(u,e,.35f,-1.68f,1.26f,.79f)*
            spot(dx,dz,cx,cz,.269f,.353f),{129,62,39});
    }
    if(a<2.6f && b>.9f && b<4.8f){
        layer(.164f*spot(a,b,1.37f,2.35f,.207f,.52f),{146,69,58});
        layer(.79f*spot(a,b,.78f,h.naris(a),.315f,.114f),{56,25,21});
        moisture+=.84f*spot(a,b,0,2.84f,1.22f,.91f);
    }
    if(std::abs(b)<2.6f&&x<h.mouthX*1.59f){
        auto lip=h.vermilion(x);
        float dist=(z-lip.contact)/h.scale;
        float width=(dist>0?lip.upper:lip.lower)/h.scale;
        float wet=lip.fall*smooth((width-std::abs(dist)+.132f)/.26f);
        float hy=smooth((dist+.134f)/.266f);
        layer(.942f*wet,lerp({213,113,101},{181,86,71},hy));
        layer(lip.fall*.954f*bell(dist/.063f),{75,29,24});
        layer(.512f*spot(x/h.mouthX,b,.986f,h.lift/h.scale,.108f,.175f),{101,38,31});
        moisture+=wet*(.98f-.59f*hy);
    }
    return Finish::pack(pigment,.465f-.143f*sat(moisture*facing));
}
}
