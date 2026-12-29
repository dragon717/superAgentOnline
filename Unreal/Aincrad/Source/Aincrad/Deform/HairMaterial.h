#pragma once

// Shared material response for the fitted and in-game guide solvers. Hold
// binds neighbouring fibres. It is independent of the stiffness of a fibre.
namespace ain::nedo {
struct HairMaterial {
    double hold,grain;
    HairMaterial(double fixation,double seed):hold(fixation),grain(2.*seed-1.){}
    double mobility()const{return (1.-.69*hold)*(1.+.14*grain*(1.-hold));}
    double variation()const{return .105*grain*(1.-hold);}
    double frequency()const{return (1.+.91*hold)*(1.+variation());}
    double friction()const{return 1.+.36*hold;}
    // Smooth periodic field sampled at spatial coordinates, never per-frame
    // noise. The wind multiplier outside this function goes to zero in calm.
    static double wave(double t){
        t-=__builtin_floor(t);
        double x=2.*t;if(x>1.)x=2.-x;
        return x*x*(6.-4.*x)-1.;
    }
    double exposure(double sec,double x,double y,double z)const{
        const double layer=wave(.93*sec+.0031*x-.0023*y+.0014*z);
        const double eddy=wave(2.17*sec-.0052*x+.0038*y+.0066*z);
        return 1.+(1.-.72*hold)*(.17*layer+.10*eddy);
    }
};
} // namespace ain::nedo
