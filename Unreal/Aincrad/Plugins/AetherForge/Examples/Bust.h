#pragma once
#include "af/PortraitProfile.h"
#include "CourierHair.h"
#include "af/Figure.h"
namespace af::example {
inline constexpr float gameDetail=.475f;
// A02. Measured in Bare/A02.png, 2172 x 724. World unit is a centimeter.
inline GeoRecipe bust(uint64_t seed,float hair=1,bool dressed=true,float density=1,const Figure* body=nullptr) {
    GeoRecipe g(AssetKind::Character,seed);
    constexpr float px=19.71045f/435;
    auto z=[](float row){return 20+(548-row)*px;};
    auto row=[&](float y,float half,float front,float back){
        return Section{z(y),half*px,(front-back)*px*.5f,(1802-(front+back)*.5f)*px};
    };
    g.loft(0,{
        row(694,124,1864,1674),row(653,117,1866,1690),row(618,111,1867,1691),
        row(595,106,1871,1699),row(576,97,1878,1708),row(567,94,1885,1711),
        row(562,94,1892,1712),row(558,94,1908,1712.55f),row(553,94,1930,1713.1f),
        row(550,94,1958,1713.46f),row(548,94,1972,1713.7f),row(546,94,1981,1714),
        row(541,94,1991,1714.6f),row(530,94,1999,1716),row(512,95,2001,1719),
        row(490,103,2003,1716),row(481,108,2007,1712),row(474,112,2008,1708),row(470,114,2008,1707),
        row(466,116,2009,1705),row(458,119,2011,1703),row(450,122,2010,1700),
        row(431,128,2005,1697),row(423,130,2005,1689),row(416,132,2002,1681),row(409,133,1999,1675),row(382,139,1998,1658),row(362,144,2001,1649),row(352,145,1998,1645),
        row(342,146,1997,1642),row(331,148,1998,1640),row(322,150,2002,1639),row(302,153,2012,1637),row(281,154,2017,1638),
        row(255,153,2014,1643),row(225,148,2004,1653),row(200,139,1991,1666),row(175,124,1972,1682),
        row(152,102,1945,1705),row(137,81,1920,1726),row(125,58,1890,1751),row(118,38,1864,1772),
        row(114,18,1841,1795),row(113,1,1819,1817)},392,7);
    g.parts.back().profile={{53*px,z(471)},{5.7f*px,1},{64*px,z(342)},{32.65f*px,12.96f*px},
        {2.49f,z(383.6f)},{1.52f,.29f},{94*px,20.f},{1.575f,-6.893f}};
    g.sculpt({{0,z(374),.655f,1.49f,.777f},{0,z(409),.716f,.704f,1.46f},{1.047f,z(417),.433f,.405f,.452f},
        {0,z(425),.29f,.303f,.18f},{2.92f,z(341),1.575f,.965f,-.34f},{3.61f,z(378),2.09f,1.57f,.562f},
        {2.87f,z(300),1.72f,.96f,.36f},{1.32f,z(461),1.56f,1.104f,.13f},{2.62f,z(462),.25f,.29f,-.126f},
        {0,z(504),1.39f,.83f,.166f},{0,z(487),1.27f,.38f,-.118f},{.331f,z(443),.202f,.452f,.031f}});
    // Alter the mandible above the throat, without scaling the ears,
    // neck socket or cranium. Rebuild orbital rims, globes and hair roots
    // from the same interpupillary spacing.
    const float eyeShift=body?(body->pupilMm-58.f)*.05f:0.f;
    if(body){
        auto& skull=g.parts.front();
        for(auto& ring:skull.sections){
            float k=smooth((ring.z-19.47f)/2.14f)*(1-smooth((ring.z-23.24f)/3.61f));
            ring.rx*=1+(body->jaw-1)*k;
        }
        skull.profile[2].radius+=eyeShift;
        skull.profile[4].radius*=body->earScale;
        skull.profile[5].radius*=body->earProjection;
        skull.d.x=body->browPeakMm;
        skull.details[4].cx+=eyeShift;skull.details[6].cx+=eyeShift;
    }
    auto skin=[&](float x,float y,float amount){return V3{x*px,-amount,z(y)};};
    if(!dressed&&!body)g.loft(19,{{13.15f,11.83f,7.5f},{14.44f,10.3f,6.55f},{16.41f,5.74f,5.11f,.36f},{17.04f,5.34f,4.88f,.52f}},112,9).parts.back().tip=1.81f;
    for(float s:{-1.f,1.f}){
        PortraitProfile profile(g.parts.front());
        V3 center{s*profile.eyeX,profile.centreY,profile.eyeZ+.012f*profile.scale};
        g.oval(4,center,{profile.globe,profile.globe,profile.globe},132,81).adhere(0);
        auto line=[&](int id,V3 a,V3 b,V3 c,V3 d,float r,float t,float ratio=1){
            g.sweep(uint8_t(id),a,b,c,d,r,t,ratio,8,17).adhere(0);
        };
        // Anchor the waterline, lash roots and optical opening to the same rim.
        auto lid=[&](float u,bool upper,float h,float lift=0.f){
            float x=(profile.eyeX+profile.eyeHalf*u)*s;
            auto q=profile.aperture(x);
            return V3{x,-h,(upper?q.upper:q.lower)+lift};
        };
        for(int side=0;side<2;++side){
            bool upper=side==0;
            std::initializer_list<Knot> knots={
                {lid(-.792f,upper,-.097f),.006f,.004f},{lid(-.631f,upper,.015f),.025f,.019f},
                {lid(-.39f,upper,.053f),.043f,.034f},{lid(.05f,upper,.061f),.054f,.045f},
                {lid(.51f,upper,.052f),.063f,.057f},{lid(.84f,upper,.042f),.069f,.059f},
                {lid(1.f,upper,.023f),.029f,.026f},{lid(1.17f,upper,.005f,.062f),.004f,.003f}};
            g.spline(upper?3:15,knots,{0,-1,0},8,41).adhere(0);
            for(auto& k:g.parts.back().sections){
                k.rx*=upper?1.34f:.51f;k.ry*=upper?1.34f:.51f;k.cy*=upper?1.52f:.47f;
            }
        }
        auto strandNoise=[&](int j){return float(hash64(seed+1407+(s<0?327:127)+j)>>40)/16777216.f-.5f;};
        // Hair at the head stands up. Upper and lower follicle rows then
        // converge at the lateral arch and follow the orbital rim to one tip.
        for(int j=0;j<26;++j){
            float q=(j+.48f+.62f*strandNoise(j))/26;
            float inner=1-smooth(q/.213f),tail=smooth((q-.64f)/.34f);
            float follicleRow=(j%2?1.f:-1.f)*(1-inner)+.52f*strandNoise(31+j);
            float x=profile.eyeX+profile.eyeHalf*(-1.335f+q*2.72f);
            float run=(.196f+.512f*(1-inner)+.153f*strandNoise(61+j))*(1-.24f*tail);
            float height=(.295f+.099f*strandNoise(91+j))*(1-.69f*tail);
            float z0=-height*(inner+.58f*follicleRow)+.087f*strandNoise(121+j);
            float z1=height*(inner*.82f-.22f*follicleRow+.35f*strandNoise(150+j));
            auto at=[&](float t,float depth){
                float u=x+run*(t-.115f*inner*std::sin(t*pi));
                float h=profile.browHeight(u)+lerp(z0,z1,t)+(.063f+.096f*inner)*std::sin(t*pi);
                return V3{s*u,-depth,h};
            };
            line(21,at(0,-.014f),at(.26f,.024f),at(.68f,.031f),at(1,.008f),
                 .00706f-.0019f*inner-.0028f*tail,.00125f,.71f);
        }
        for(int j=0;j<17;++j){
            float a=(j+.42f)/17.f,t=-.562f+1.544f*a+.027f*std::sin(j*9.36f+s);
            float sy=std::sin(j*35.661f+s*7.23f);
            auto root=lid(t,true,.075f,.019f);
            float len=.234f+.194f*a+.052f*sy,lean=s*(.031f+.321f*a*a+.038f*sy);
            line(3,root,root+V3{lean*.43f,-.45f*len,.013f},root+V3{lean*.68f,-.965f*len,.04f},
                 root+V3{lean,-len,.14f+.146f*a+.065f*sy},.027f,.0019f,.81f);
        }
        for(int j=0;j<9;++j){
            float t=-.32f+.139f*j+.047f*strandNoise(88+j);
            V3 a=lid(t,false,.008f,-.034f);
            float reach=.104f+.086f*strandNoise(104+j);
            line(21,a,a+V3{.038f*s,-.045f,-.062f},a+V3{.076f*s,-.107f,-reach},
                a+V3{.116f*s,-.166f,-reach*.76f},.0089f,.0017f,.72f);
        }
        // The nostril follows the rising sill rather than a floating dark ellipse.
        line(14,skin(10*s,427,.032f),skin(13*s,424,.044f),skin(19*s,423.5f,.055f),
             skin(24*s,427,.028f),.039f,.011f,.88f);
    }
    if(!dressed&&!body){g.tessellate(density);return g;}
    if(dressed){
    courierHair(g,hair);
    V3 wing{-6.42f,1.37f,41.49f},fwd{.76f,-.65f,0};
    g.spline(8,{{wing,.52f,.15f},{{-9.24f,5.73f,37.48f},.73f,.104f},{{-13.38f,8.71f,35.71f},.96f,.11f},{{-17.64f,12.48f,34.1f},.62f,.08f},{{-18.93f,15.f,30.34f},.027f,.021f}},{0,0,1},16,48,.46f);
    g.spline(8,{{wing,.48f,.14f},{{-10.76f,6.39f,34.27f},.92f,.12f},{{-16.61f,10.46f,28.21f},1.24f,.122f},{{-17.66f,12.25f,23.79f},.835f,.071f},{{-16.21f,11.87f,20.03f},.023f,.013f}},{0,0,1},16,51,-.34f);
    g.oval(9,wing,{1.41f,.37f,.46f},44,20,.17f).parts.back().extra=-.707f;
    g.oval(9,wing+fwd*.98f+V3{0,0,.22f},{.37f,.36f,.34f});
    g.oval(8,wing+V3{.58f,-.93f,.29f},{.137f,.12f,.135f});
    for(float s:{-1.f,1.f})for(int j=0;j<3;++j)g.sweep(9,wing,wing+V3{-.41f,-.54f,s*1.03f},wing+V3{-1.17f,.12f,s*.94f},wing+V3{-2.33f+.36f*j,1.33f,s*(.26f+j*.843f)},.263f,.017f,.6f);
    for(int i=0;i<6;++i)g.ring(9,wing+V3{-.65f-i*.231f,-.68f-i*.153f,-.44f-i*.657f},{-.44f,-1,0},.244f,.059f,22,8);
    g.sweep(9,wing,wing+V3{-.76f,-.82f,0},wing+V3{-1.61f,-.99f,-1.86f},wing+V3{-2.08f,-1.61f,-4.84f},.056f,.042f);
    g.oval(18,wing+V3{-2.08f,-1.61f,-4.84f},{.366f,.366f,.695f});
    }
    if(body){
        if(body->dressed){
            auto& mantle=g.capelet(.86495330447f,.053f).parts.back();
            mantle.a={body->frame,body->chest,body->subcutis};
            mantle.b.x=(body->heightMm-388.f-body->hip())/(1235.f-858.49f);
        }
        body->append(g);
        if(!body->dressed)g.parts.back().d.x=1;
        g.tessellate(density);return g;
    }
    g.loft(11,{{-10,11.25f,8.31f,-.68f},{-5.f,12.4f,8.9f,-.74f},{1.75f,14.2f,8.46f,-1.43f},{6.4f,13.16f,7.82f,-1.02f},{9.25f,8.73f,5.63f,-.34f},{11.72f,5.58f,4.74f}},96,7);
    g.sweep(28,{9.3f,-4.47f,8.7f},{7.32f,-10.93f,2.5f},{-1.82f,-11.93f,-1.68f},{-10.53f,-6.71f,-9.58f},1.12f,1.07f,.193f,14,29);
    SDFExpr inset;inset.box({0,-9.565f,14.063f},{.838f,.118f,.82f},.081f);
    g.solid(24,inset,{0,-9.565f,14.063f},1.102f,32,.051f);
    g.capelet(.86495330447f,.053f);
    g.tessellate(density);return g;
}
}
