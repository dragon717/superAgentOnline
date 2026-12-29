#pragma once
#include <algorithm>
#include <cmath>
namespace ain::play {
// Wall-clock cadence, independent of game time, pause, and the simulation's
// substeps. Thread and GPU timings can overlap, so never add them together.
struct FrameStats {
    struct Reading {
        int fps=0,interval=0,cpu=0,gpu=0; // fps, whole ms, tenths of ms, tenths of ms
    } shown;
    double start=-1,last=-1,cpuSum=0,gpuSum=0;
    int frames=0,cpuSamples=0,gpuSamples=0;
    void sample(double now,double gameMs,double renderMs,double rhiMs,double gpuMs){
        if(!std::isfinite(now))return;
        if(start<0 || now<=last || now-last>2.){
            *this={};start=last=now;
            return;
        }
        last=now;++frames;
        auto valid=[](double v){return std::isfinite(v) && v>0 && v<10000.;};
        const double cpuMs=std::max({gameMs,renderMs,rhiMs});
        if(valid(cpuMs)){cpuSum+=cpuMs;++cpuSamples;}
        if(valid(gpuMs)){gpuSum+=gpuMs;++gpuSamples;}
        const double delta=now-start;
        if(delta<.65)return;
        shown={int(std::lround(frames/delta)),int(std::lround(1000.*delta/frames)),
               cpuSamples?std::max(1,int(std::lround(10.*cpuSum/cpuSamples))):0,
               gpuSamples?std::max(1,int(std::lround(10.*gpuSum/gpuSamples))):0};
        start=now;cpuSum=gpuSum=0.;frames=cpuSamples=gpuSamples=0;
    }
};
}
