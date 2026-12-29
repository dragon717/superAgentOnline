#pragma once
#include "af/GeoSynth.h"
namespace af::example {
// Gathered hair starts on the scalp. The part sweeps round the temples into
// the tie. Beyond the tie, bundle radius, sag, twist and release vary per lock.
inline void courierHair(GeoRecipe& g,float lengthScale){
    auto noise=[&](int id){return float(hash64(g.seed+id)>>40)/16777216.f;};
    const V3 pole{0,-.95f,32.19f},shell{7.81f,10.14f,9.03f},tie{-1.69f,3.69f,40.61f};
    g.cap(16,pole,{7.48f,9.95f,8.96f},1.077f,2.612f,112,42);
    for(float s:{-1.f,1.f}){
        const int offset=s<0?0:501;
        for(int j=0;j<16;++j){
            float a=j/15.f,k=noise(offset+j),u=std::sin(a*pi);
            g.sweep(j%5==1?2:1,{.61f+s*(.45f+7.5f*u),-10.31f+16.6f*a,36.85f-13.21f*a+u*2.74f},
                {s*(5.85f+10*u),-10.41f+19*a,44.2f-18*a},{s*(6.5f+4*u),4.8f+8*a,43.25f-8*a},tie,
                1.21f+.51f*k,.56f,.42f,12,34,s*.24f).comb(pole,shell+V3{.44f,.16f,.41f}*k).wisps(4,.38f);
        }
        for(int i=0;i<8;++i){
            float a=i/7.f,b=noise(50+offset+i),k=noise(70+offset+i);
            float q=.72f+.41f*b,part=.91f-.71f*a,lean=s>0?.37f:-.68f,drop=(1-a)*(1-a);
            float z=36.22f+3.22f*a+.28f*k;
            g.spline(i%4==1?2:1,{
                {{part+s*.065f,-8.96f+4.07f*a,z-.31f},.235f,.106f},
                {{part+s*(.85f+.57f*a),-9.88f+3.89f*a,z+.53f+.52f*b},.642f*q,.344f*q},
                {{s*(3.34f+1.05f*a+.45f*k)+.52f,-9.15f+3.96f*a,36.64f+2.88f*a+.34f*lean+.33f*k},.889f*q,.417f*q},
                {{s*(5.32f+.83f*a+.44f*b),-7.59f+3.12f*a,33.93f+4.28f*a+lean+.71f*k-.67f*drop},1.118f*q,.469f*q},
                {{s*(7.11f-.05f*a+.37f*k),-3.95f+2.87f*a,31.87f+5.63f*a+lean+.52f*b-.65f*drop},.891f*q,.461f*q},
                {{s*(7.44f-1.34f*a+.22f*b),.72f+1.8f*a,31.34f+5.84f*a+lean*.4f},.713f*q,.378f*q},
                {{s*(6.35f-1.31f*a),5.09f,34.61f+3.56f*a},.539f*q,.254f*q},
                {tie+V3{s*.21f,.4f,-1.12f},.087f,.049f}}, {0,-.43f,1},13,54,s*(.24f+.52f*b)).wisps(7,.59f);
        }
        for(int j=0;j<6;++j){
            float k=noise(offset+100+j),t=j/5.f;
            g.sweep(j%3?1:2,{.81f+s*.21f,-8.81f+.61f*t,36.08f+1.24f*t},
                {1.1f+s*(2.65f+1.84f*t),-11.51f+.72f*t,38.16f+.84f*t+.96f*k},
                {s*(6.57f+2.04f*t),-8.69f+1.97f*t,33.21f+2.87f*t+1.13f*noise(j+180)},
                {s*(6.46f+.89f*k),-4.88f+2.8f*t,26.4f+4.3f*t-3.43f*k},
                .27f+.43f*k,.007f,.381f,11,43,s*(.47f+.57f*k)).wisps(6,.55f);
        }
        for(int i=0;i<7;++i){
            float a=i/6.f,k=noise(offset+i+114),f=noise(offset+i+134),w=.154f-.11f*a;
            g.spline(i%3?1:2,{
                {{s*(5.38f+a),-6.73f,34.4f},w*.31f,w*.2f},
                {{s*(6.97f+.94f*a),-6.08f+1.98f*a,31.6f+f},w,w*.52f},
                {{s*(6.21f+1.14f*a+.64f*f),-3.61f-2.84f*k,28.4f-3.06f*f*lengthScale},w*.73f,w*.48f},
                {{s*(6.18f+1.98f*a),-4.01f-2.75f*k,28.4f-(2.71f+3.94f*f)*lengthScale},w*.34f,w*.25f},
                {{s*(4.59f+2.83f*k+1.33f*a),-5.41f-2.7f*k,28.4f-(3.12f+6.24f*f)*lengthScale},.005f,.004f}},
                {1,0,0},8,35,s*.3f).wisps(3,.36f);
        }
        // Two unequal tendrils share a part but leave a wedge of negative
        // space over the glabella. Keep the ends on their own side.
        for(int i=0;i<3;++i){
            float a=noise(303+i+offset);
            float tip=s>0?-.22f+.38f*i:.096f-.43f*i;
            float z=s>0?30.97f+.63f*i+.31f*a:31.46f+.74f*i+.32f*a;
            g.sweep(2,{.8f+s*(.49f+.134f*i),-9.01f,36.61f},
                {.81f+s*(1.33f+.32f*i),-10.98f,34.52f+.3f*a},
                {.71f+s*(1.67f+.49f*i),-10.92f,z+.87f},
                {tip,-10.02f,z},.035f-.006f*i,.0016f,.52f,7,33);
        }
    }
    g.oval(18,tie,{2.73f,2.04f,1.29f},52,26);
    for(int i=0;i<8;++i){
        float d=2*noise(247+i)-1;
        g.sweep(1,{d*2,6.56f,24.42f},{d*5,10.4f,24.82f},{d*4.7f,11.41f,34.76f},tie,1.05f,.59f,.62f,11,32).wisps(3,.27f);
        g.sweep(2,tie,{-3.63f+2*d,5.82f,47.79f+2.41f*d},{-11.43f+3.01f*d,11.61f,43.56f},{-10.11f+2*d,11.71f+1.31f*d,32.8f+5*d},.036f,.006f,.73f,7,43);
    }
    for(int i=0;i<33;++i){
        float angle=2.39996323f*i,dist=std::sqrt((i+.33f)/33.f);
        float x=std::cos(angle)*dist,y=std::sin(angle)*dist;
        float k=noise(146+i),f=i>=27?.096f:.7f+.58f*k,j=noise(222+i)-.5f,l=noise(341+i)-.5f;
        // The lower ponytail divides into six clumps. Nearby strands inherit
        // a common turn, with a smaller independent spread at their free tips.
        float family=std::floor((x+.99f)*3.f);
        float bend=std::sin(2.28f*family+.54f);
        float twist=std::cos(2.28f*family+.54f);
        float sway=1.29f*j+1.06f*x+1.11f*bend;
        auto fall=[&](float drop){return 41.51f-drop*lengthScale;};
        g.spline(i%6==0?2:i%4==1?16:1,{
            {tie+V3{1.51f*x,1.08f*y,.53f*y},f*.73f,f*.61f},
            {{-4.23f+2.43f*x,6.66f+1.98f*y,43.16f+1.46f*y+.62f*k},f,f*.683f},
            {{-7.34f+2.64f*x,9.54f+2.78f*y,fall(2.74f-1.21f*x)},f*1.12f,f*.82f},
            {{-8.54f+3.11f*x+1.65f*j,10.91f+3.02f*y,fall(8.74f+1.09f*l)},f*1.02f,f*.75f},
            {{-9.18f+3.45f*x-.64f*j+.42f*bend,10.98f+3.05f*y+1.42f*l,fall(14.38f+2.93f*l)},f*.85f,f*.58f},
            {{-10.57f+3.46f*x+sway,12.43f+3.26f*y+.71f*j+1.13f*twist,fall(19.3f+4.66f*l)},.56f*f,.37f*f},
            {{-10.98f+4.05f*x+.83f*j+1.52f*bend,12.91f+3.62f*y+1.47f*twist,fall(22.52f+4.24f*l+1.26f*twist)},.261f*f,.171f*f},
            {{-9.49f+4.75f*x+1.74f*j+1.63f*bend,11.37f+4.11f*y+1.9f*twist,fall(24.98f+4.92f*l+1.9f*twist)},.008f,.007f}},
            {1,0,0},13,64,x*1.42f+2.15f*j).wisps(7,.86f);
    }
}
}
