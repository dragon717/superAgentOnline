#pragma once
#include "GeoSynth.h"

namespace af {
// Millimetres, measured without footwear. Hip ratio means the height of the
// hip-joint centre above the floor / stature. It is not an inseam measurement.
struct Figure {
    float heightMm=1623,spanMm=1622,hipRatio=.529f,frame=1;
    bool dressed=true;
    // Artistic, independently variable envelopes. Neither value determines
    // identity, sex, a pain threshold or a combat multiplier.
    float chest=1,subcutis=1;
    // Facial identity and body proportions are independent of styling.
    float jaw=1,pupilMm=58;
    float earScale=1,earProjection=1,browPeakMm=0;
    struct AreolarLandmark {V3 centre;float radius,projection;};
    AreolarLandmark anteriorReference(float sign)const{
        // A hidden local skin landmark for fitting a fully opaque garment.
        // The reference volume comprises glandular and adipose tissue.
        return {{sign*53.5f*frame,(106.5f+24.8f*chest+5.f*(subcutis-1))*frame,
                 z(1196.f-2.4f*(chest-1))},14.f*frame,2.3f};
    }
    float softAllowance(float mm)const{
        float d=subcutis-1;
        auto band=[&](float centre,float sd){float q=(mm-centre)/sd;return std::exp(-q*q);};
        return d*(8.1f*band(857,151)+4.6f*band(1024,120)+5.4f*band(657,135)+2.6f*band(319,104));
    }

    // Draft all overlying panels against the same front rib and bust profile.
    float ribEase(float x,float h,float anterior)const{
        auto gauss=[](float t){return std::exp(-t*t);};
        float ribs=gauss((h-1204)/44),across=std::abs(x)-53.5f;
        float tissue=26.f*chest+5.f*(subcutis-1);
        return smooth(anterior*2)*(tissue*ribs*gauss(across/44)-5.f*ribs*gauss(x/23)+
                                  5.4f*gauss((h-1228)/57)*gauss(across/54));
    }
    float strapDepth(float t,float x,float h)const{
        float gain=(t-.302f)/.148f;
        return 57+73*smooth(t/.3f)+14*smooth((t-.30f)/.35f)+16*smooth((t-.75f)/.23f)
             +ribEase(x,h,1)+7.4f*std::exp(-gain*gain);
    }
    static constexpr float hand=164.75f, headDatum=397.1045f;
    float hip()const{return heightMm*hipRatio;}
    float shoulder()const{return heightMm-317.32f;}
    float wrist()const{return spanMm*.5f-hand;}
    float origin()const{return heightMm-headDatum;}
    bool valid()const{
        return heightMm>=1490&&heightMm<=1850&&spanMm>=1420&&spanMm<=1970&&
            spanMm>=heightMm*.86f&&spanMm<=heightMm*1.15f&&
            hipRatio>=.48f&&hipRatio<=.565f&&frame>=.87f&&frame<=1.16f&&
            chest>=.55f&&chest<=1.35f&&subcutis>=.6f&&subcutis<=1.45f&&
            jaw>=.86f&&jaw<=1.14f&&pupilMm>=53&&pupilMm<=65&&
            earScale>=.89f&&earScale<=1.12f&&earProjection>=.76f&&earProjection<=1.17f&&
            browPeakMm>=-2.2f&&browPeakMm<=2.8f;
    }
    float z(float mm)const{
        // Foot and fingers retain their length; knee and elbow are derived.
        if(mm<74.07f)return mm;
        if(mm<858.49f)return lerp(74.07f,hip(),(mm-74.07f)/(858.49f-74.07f));
        if(mm<1235.f)return lerp(hip(),heightMm-388.f,(mm-858.49f)/(1235.f-858.49f));
        return heightMm+(mm-1623.f);
    }
    float reach(float mm)const{
        if(mm<117.57f)return mm*frame;
        if(mm>646.25f)return wrist()+(mm-646.25f);
        return lerp(117.57f*frame,wrist(),(mm-117.57f)/(646.25f-117.57f));
    }
    float elbow()const{return reach(392.70f);}
    float knee()const{return z(449.96f);}
    // Core mesh is in the same head-local, centimetre frame as the bust.
    V3 worldCm(V3 local)const{return {local.x,local.y-.29f,local.z+.1f*origin()};}
    V3 localCm(V3 mm)const{return {mm.x*.1f,.29f-mm.y*.1f,.1f*(mm.z-origin())};}
    void append(GeoRecipe& recipe)const{
        Part p;p.shape=Shape::Figure;p.sides=48;p.steps=48;
        p.a={heightMm,spanMm,hipRatio};p.b={frame,float(dressed),chest};p.c={subcutis,jaw,pupilMm};
        p.d.y=earScale;p.d.z=earProjection;p.extra=browPeakMm;
        recipe.parts.push_back(p);
    }
    static Figure from(const Part& p){return {p.a.x,p.a.y,p.a.z,p.b.x,p.b.y==1.f,p.b.z,p.c.x,p.c.y?p.c.y:1.f,p.c.z?p.c.z:58.f,
        p.d.y?p.d.y:1.f,p.d.z?p.d.z:1.f,p.extra};}
};
}
