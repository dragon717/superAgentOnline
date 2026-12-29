#pragma once
#include "af/FeatherWing.h"

// The wayfinder is a character sculpt. Geometry is expressed in the shared
// AetherForge loft/sweep vocabulary; template coordinates run from 0 to 970.
namespace af::wayfinder {
enum Material : uint8_t { Ivory=0, Robe=1, Mantle=2, Gold=3, Glint=4, Azure=5, Enamel=6, Detail=7, Hair=8, Feather=9 };
struct Card {
    float height=5.4f,shoulders=1.f,breadth=1.f,wings=1.f,folds=1.f,halo=1.f;
    int vanes=5,pleats=22;
    FeatherWing attachment()const{
        return {{90*shoulders,36,768},555,wings,1,vanes};
    }
    bool valid()const{
        return height>=2.f && height<=30.f && shoulders>=.84f && shoulders<=1.18f &&
            breadth>=.82f && breadth<=1.23f && wings>=.7f && wings<=1.5f && folds>=.55f && folds<=1.35f &&
            halo>.74f && halo<=1.13f && vanes>=3 && vanes<=8 && pleats>=12 && pleats<=36;
    }
};
inline GeoRecipe sculpture(const Card& card){
    GeoRecipe g(AssetKind::Character,10291);
    if(!card.valid())return g;
    const V3 up{0,0,1},across{1,0,0},out{0,-1,0};
    const float b=card.breadth,a=card.shoulders,arc=card.halo;
    // Circular steps, a recessed enamel belt, and sixteen cabochons.
    g.lathe(Ivory,{},up,{{228*b,0},{232*b,4},{232*b,30},{228*b,34},{214*b,34},{214*b,54},
            {210*b,60},{196*b,61},{196*b,98},{202*b,102},{202*b,114},{198*b,117},
            {187*b,117},{187*b,137},{182*b,142}},88);
    g.lathe(Enamel,{},up,{{197*b,61},{198*b,65},{198*b,95},{197*b,99}},88);
    for(float z:{64.f,96.f})g.ring(Gold,{0,0,z},up,198*b,2.6f,96,8);
    for(int i=0;i<16;i++){
        float t=i*pi/8;
        V3 p{198*b*std::sin(t),-198*b*std::cos(t),80};
        g.lathe(Gold,p,up,{{.1f,-12},{11,0},{.1f,12}},4);
        g.lathe(Glint,p+unit(V3{p.x,p.y,0})*6,up,{{.1f,-7},{7,0},{.1f,7}},4);
    }
    // Underskirt and the fluting. Channels follow one taper from the waist to
    // the floor, so neither the number of folds nor girth is tied to one body.
    g.loft(Robe,{{135,157*b,112*b,9},{154,156*b,112*b,10},{183,129*b,96*b,12},
        {268,104*b,80*b,16},{410,84*b,69*b,13},{542,72*b,60*b,9},{638,53*a,44*a,3},
        {689,57*a,49*a,-3},{725,66*a,54*a,-4},{765,66*a,45*a},{787,40*a,34*a},{802,27,24}},64,4);
    for(int i=0;i<card.pleats;i++){
        const float t=(i+.5f)*2*pi/card.pleats;
        float x=std::sin(t),y=-std::cos(t),wave=std::sin(7*t+1.7f);
        const float k=card.folds*std::clamp(22.f/card.pleats,.70f,1.26f);
        auto knot=[&](float z,float w,float depth,float offset,float width,float height,float turn){
            return Knot{{w*b*(x+turn*y),offset+depth*b*(y-turn*x),z},width*k,height*card.folds};
        };
        g.spline(Robe,{
            knot(137,159,110,9,15,11,.016f*wave),knot(151,160,111,8,20,17,.02f*wave),
            knot(191,129,96,12,19,14,.039f*wave),knot(300,100,76,16,15,10,-.042f*wave),
            knot(442,80,63,12,12,9,.043f*wave),knot(563,68,56,8,10,8,.041f*wave),
            knot(638,51,41,3,6,4,0)}, {-y,x,0},10,19);
    }
    // Central embroidered stole, edged in gold, with blind Romanesque arches.
    auto front=[&](float z){return -b*(53.f+77.f*std::pow(sat((645.f-z)/510.f),2.8f));};
    g.loft(Ivory,{{137,34,4,front(137)},{177,32,6,front(177)},{299,26,6,front(299)},
        {450,19,7,front(450)},{609,15,7,front(609)},{652,14,7,front(652)}},22,6);
    for(float z:{202.f,300.f,390.f,470.f,548.f,608.f}){
        const float half=9.f+(650.f-z)*.022f;
        g.spline(Gold,{{{-half,front(z-43)-6,z-43},1.4f,1.3f},{{-half,front(z)-6,z},1.5f,1.4f},
            {{0,front(z+half)-6,z+half},1.6f,1.4f},{{half,front(z)-6,z},1.5f,1.4f},
            {{half,front(z-43)-6,z-43},1.4f,1.3f}},out,6,16);
    }
    g.loft(Ivory,{{767,30,27,0},{802,20,19,-6},{842,20,19,-13}},28,5);
    g.lathe(Gold,{0,-4,791},up,{{26,0},{26,4},{23,5},{23,16},{25,19},{24,21}},32);
    // Jaw, cheek planes, brows and a slender nose. Sculpt is evaluated
    // on the negative Y half of the face. Both lids are closed.
    g.loft(Ivory,{{802,3,5,-33},{806,10,13,-29},{814,18,20,-22},{825,23,25,-18},
        {840,27,29,-16},{856,29,31,-13},{873,30,32,-9},{891,25,28,-6},
        {900,15,21,-3},{905,3,6,-3}},68,5)
      .sculpt({{0,833,3.1f,10,6},{0,825,4,3.5f,6},{4,824,2.1f,2.2f,1.8f},
               {11,842,6,5,-2.5f},{13,832,6,6,2.8f},{10,850,6.4f,2.5f,2.1f},
               {0,817,6.3f,3,2.1f},{0,810,7,3,1.2f}});
    g.sweep(Detail,{-7,-43.5f,816},{-3,-45,816.5f},{3,-45,816.5f},{7,-43.5f,816},.62f,.28f,.8f,7,12);
    g.oval(Ivory,{0,-43.2f,814.6f},{5.6f,1.5f,1.1f},18,7);
    // Hood volume and the draped rear cowl. Hair emerges below the brow of
    // the veil, leaving the front of the face unobstructed.
    g.loft(Mantle,{{669,12,12,43},{701,53,26,40},{749,79,38,35},{798,61,35,35},
        {842,49,35,26},{880,40,43,13},{902,29,35,10},{911,13,21,8},{913,2,7,7}},46,5);
    for(float s:{-1.f,1.f}){
        auto point=[&](float x,float y,float z){return V3{x*s,y,z};};
        g.sweep(Detail,point(5,-43.3f,839),point(9,-44,836),point(15,-41.4f,837),point(19,-38,841),.8f,.3f,.8f,7,14);
        g.sweep(Hair,point(4,-44,847),point(11,-43,851),point(16,-40,851),point(21,-36,847),1.15f,.32f,.55f,7,14);
        g.spline(Mantle,{{point(0,-41,888),4,7},{point(21,-36,871),8,17},{point(38,-21,838),10,24},
            {point(51,-4,798),12,28},{point(73*a,4,770),18,31},{point(74*a,25,733),15,18}},
            across,14,24);
        g.spline(Gold,{{point(.2f,-48,888),1.6f,1.6f},{point(22,-50,870),1.7f,1.6f},
            {point(41,-44,838),1.6f,1.6f},{point(52,-31,800),1.3f,1.3f},{point(72*a,-22,772),1,1}},across,7,24);
        for(int j=0;j<4;j++){
            float shift=j*4.5f;
            g.spline(Hair,{{point(5+shift,-34,876),3,5},{point(24+shift,-31,847),5.4f,7},
                {point(32+shift,-22,813),5,8},{point(39+shift,-37,787),6,7},
                {point(52*a+shift,-44,752),5,6},{point(45*a+shift,-50,710-j*8.f),.55f,1}},
                across,9,25,.33f*s);
        }
        // Upper arm, bent elbow and the underside of the hanging bell sleeve.
        g.spline(Mantle,{{point(44*a,1,760),18,25},{point(65*a,-2,741),25,30},
            {point(74*a,-5,693),22,29},{point(73*a,-28,658),26,27},
            {point(55*a,-61,649),22,25},{point(38,-74,647),14,18}},across,18,26);
        g.spline(Mantle,{{point(69*a,-33,665),27,28},{point(72*a,-43,610),32,35},
            {point(77*b,-48,523),30,35},{point(90*b,-51,444),24,23},{point(81*b,-52,392),16,16},
            {point(99*b,-48,321),11,14},{point(110*b,-48,224),2,4}},across,18,36);
        for(int j=0;j<3;j++){
            const float off=j*11.f;
            g.spline(j==0?Gold:Mantle,{{point(39+off,-81,659),1.8f,2},
                {point(45*a+off,-82,611),j?6.f:2.f,j?7.f:2.f},{point(51*b+off,-86,520),j?7.f:2.f,j?9.f:2.f},
                {point(81*b+off,-76,443),j?6.f:2.f,j?6.f:2.f},{point(73*b+off,-67,390),j?5.f:2.f,j?6.f:2.f},
                {point(93*b+off,-62,320),j?4.f:1.8f,j?5.f:1.8f},{point(107*b,-54,228),.7f,.7f}},across,8,32);
        }
        g.spline(Ivory,{{point(43,-70,649),10,11},{point(26,-74,643),10.5f,9},
            {point(15,-83,641),10,7},{point(8,-88,644),6,4}},out,12,12);
        for(int i=0;i<4;i++){
            float depth=-91.f+i*4.8f;
            g.sweep(Ivory,point(21,depth,642),point(13,depth-1,640),point(8,depth,645),point(1.4f+i*.9f,depth,647+i*.9f),
                    2.8f,1.7f,1,8,9);
        }
        g.sweep(Ivory,point(26,-82,647),point(23,-88,655),point(15,-89,655),point(10,-91,653),3,1.8f,1,8,12);
        g.spline(Gold,{{point(15,front(640)-5,640),1.4f,1.4f},{point(19,front(450)-5,450),1.6f,1.5f},
                 {point(26,front(299)-5,299),1.6f,1.6f},{point(32,front(177)-5,177),1.6f,1.6f},
                 {point(33,front(138)-3,138),1.5f,1.6f}},across,7,30);
    }
    if(!card.attachment().attach(g,Feather,16))return {};
    g.ring(Gold,{0,51,825},out,129*arc,2.9f,100,9);
    for(float sign:{-1.f,1.f}){
        g.lathe(Gold,{sign*129*arc,51,825},up,{{.2f,-14},{13,0},{.2f,14}},4);
        g.lathe(Glint,{sign*129*arc,45,825},up,{{.2f,-9},{9,0},{.2f,9}},4);
        g.sweep(Gold,{0,51,955+14*sign+(arc-1)*129},{0,51,954+(arc-1)*129},{0,51,954+(arc-1)*129},
                {sign*18,51,954+(arc-1)*129},1.4f,1.2f,1,7,9);
    }
    g.lathe(Gold,{0,51,954+(arc-1)*129},up,{{.1f,-24},{6,-6},{21,0},{6,6},{.1f,22}},4);
    g.lathe(Glint,{0,46,954+(arc-1)*129},up,{{.1f,-15},{3,-3},{15,0},{3,3},{.1f,14}},4);
    // A hard faceted crystal, deliberately separate from the fingers.
    g.lathe(Azure,{0,-82,696},up,{{.3f,-41},{19,-1},{18,1},{.3f,41}},8);
    for(int i=0;i<8;i++){
        const float t=i*pi/4;
        V3 mid={19*std::cos(t),-82+19*std::sin(t),696};
        for(float side:{-1.f,1.f}){
            V3 tip={0,-82,696+41*side};
            g.sweep(Glint,mid,lerp(mid,tip,.32f),lerp(mid,tip,.68f),tip,.69f,.42f,1,5,3);
        }
    }
    return g;
}
}
