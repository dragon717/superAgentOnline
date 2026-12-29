#pragma once
#include <algorithm>
#include <cmath>

// Editable seam-line measurements in metres and radians. They drive the
// fitted cloth mesh, the simulation pins and trim on both detail levels.
namespace af::garment {
struct Coat {
    double halfWidth,halfDepth,waistHeight;
    double front,back,flare,opening,fold;
    double sideSeam,backSeam,sleeveEase;
    double rearSlit,wrap,strap;
    constexpr bool valid()const {
        return halfWidth>.090 && halfWidth<.28 && halfDepth>.06 && halfDepth<.19 &&
               waistHeight>.04 && waistHeight<.19 && front>.17 && front<.74 && back>.18 && back<.83 &&
               sideSeam>=0. && sideSeam<front && backSeam>=0. && backSeam<back &&
               opening>=0. && opening<.86 && rearSlit>=0. && rearSlit<.47 &&
               flare>.01 && flare<.236 && fold>=0. && fold<.04 && sleeveEase>=.001 && sleeveEase<.02 &&
               wrap>=0. && wrap<=1. && strap>=0. && strap<.09;
    }
    // The longer rear quarter and the front have exactly one shared
    // side station. Do not fasten two different rest lengths to one stitch.
    static double sideDrop(double frontLength,double backLength) {
        return std::min(frontLength,backLength)*.748;
    }
    static double sweep(double u,double start,double end) {
        u=std::clamp((u-start)/std::max(.00001,end-start),0.,1.);
        return u*u*(3.-2.*u);
    }
    static double openingAt(double depth,double seam,double end,double spread) {
        return spread*sweep(depth,seam,std::max(seam+.013,end));
    }
};
// Soft outer sleeves, breeches and boots are evaluated in the articulated
// limb frames. Dimensions are in metres before applying actor scale.
struct LimbFit {
    double upper,elbow,wrist,thigh,knee,ankle,bootHeight;
    constexpr bool valid() const {
        return upper>elbow && elbow>wrist && wrist>.014 && upper<.14 &&
               thigh>knee && knee>ankle && ankle>.017 && thigh<.19 &&
               bootHeight>.55 && bootHeight<.995;
    }
    double sleeve(bool lower,double u) const {
        const double from=lower?elbow:upper,to=lower?wrist:elbow;
        const double ease=std::sin(u*3.141592653589793);
        return from+(to-from)*u+ease*(lower?.0038:.0031);
    }
    double trouser(double t,double phase) const {
        const double u=Coat::sweep(t,.0,.89);
        // Gather only at the front and back of the knee. A continuous
        // profile through the joint avoids a gap above the boot.
        const double gather=std::exp(-std::pow((t-.052)*8.,2));
        return knee+(thigh-knee)*u+gather*(.0025*std::sin(51.*t+phase)+.0016*std::sin(23.*t+phase*3.));
    }
};
} // namespace af::garment
