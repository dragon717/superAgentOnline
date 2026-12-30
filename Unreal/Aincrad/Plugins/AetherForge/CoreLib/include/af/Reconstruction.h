#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace af::reconstruction {
// Per-instantiation settings. Seconds are supplied by the caller. No
// state or render clock is advanced here, including when seeking backwards.
enum class Layer : uint8_t { Form, Feature, Garment, Equipment };
enum class Stage : uint8_t { Waiting, Code, Form, Feature, Garment, Dye, Light, Enter, Live };
inline double unit(double x){return std::clamp(x,0.,1.);}
inline double ramp(double t,double start,double end){
    const double x=unit((t-start)/(end-start));
    return x*x*(3.-2.*x);
}
struct Timeline {
    double duration=4.16;
    // Normalised start times in story order. A short overlap at each
    // stitch line prevents a disappearing silhouette between cuts.
    double form=.112, feature=.302, garment=.461, dye=.612, light=.702, enter=.751;
    bool valid()const{
        return std::isfinite(duration)&&duration>0.&&form>0.&&form<feature&&feature<garment&&
               garment<dye&&dye<light&&light<enter&&enter<1.;
    }
};
struct Frame {
    Stage stage=Stage::Waiting;
    double t=0.,code=0.,form=0.,feature=0.,garment=0.,dye=0.,light=0.,enter=0.;
    bool building()const{return stage!=Stage::Waiting&&stage!=Stage::Live;}
    double front(Layer layer)const{
        switch(layer){
        case Layer::Form:return form;
        case Layer::Feature:return feature;
        case Layer::Garment:return garment;
        case Layer::Equipment:return ramp(garment,.37,1.);
        }
        return 0.;
    }
    static Frame sample(double seconds,const Timeline& cut={}){
        if(!cut.valid()||!std::isfinite(seconds)||seconds<0.)return {};
        Frame f;const double t=unit(seconds/cut.duration);f.t=t;
        f.stage=t>=1.?Stage::Live:t>=cut.enter?Stage::Enter:t>=cut.light?Stage::Light:
            t>=cut.dye?Stage::Dye:t>=cut.garment?Stage::Garment:t>=cut.feature?Stage::Feature:
            t>=cut.form?Stage::Form:Stage::Code;
        f.code=ramp(t,0.,cut.form*.55)*(1.-ramp(t,cut.garment,cut.dye));
        f.form=ramp(t,cut.form,cut.feature);
        f.feature=ramp(t,cut.feature,cut.garment);
        f.garment=ramp(t,cut.garment,cut.dye);
        f.dye=ramp(t,cut.dye,cut.light);
        f.light=ramp(t,cut.light,cut.enter);
        f.enter=ramp(t,cut.enter,1.);
        return f;
    }
};
// Seven stroke glyphs live on geometry. No font texture, HUD, camera
// transform, animation cache or RNG is required in the runtime package.
inline unsigned glyph(char c){
    constexpr uint8_t digits[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    if(c>='0'&&c<='9')return digits[c-'0'];
    switch(c){
    case 'A':return 0x77;case 'F':return 0x71;case 'C':return 0x39;
    case 'E':return 0x79;case 'b':return 0x7c;case 'd':return 0x5e;
    case '-':return 0x40;case '[':return 0x39;case ']':return 0x0f;
    case '.':return 0x80;default:return 0;
    }
}
inline uint32_t hash(uint32_t k){
    k+=0x9e3779b9u;k=(k^(k>>16))*0x7feb352du;
    k=(k^(k>>15))*0x846ca68bu;
    return k^(k>>16);
}
inline double scatter(uint32_t k){return (hash(k)>>8)*(1./16777216.);}
} // namespace af::reconstruction
