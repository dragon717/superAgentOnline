#pragma once
#include "AF/Form.h"
// Freestanding by design. The game includes this file directly and the
// inspection room compiles the exact same code to a local WebAssembly module.
namespace ain::portrait {
constexpr int count=8, pageRows=5, groups=8;
inline constexpr int roster[count]={3,0,2,5,6,4,7,1};
enum Channel : int {
    InnerUp,OuterUp,LowerBrow,OpenLid,Squint,
    CloseLeft,CloseRight,LookAcross,LookUp,Cheek,
    PullLeft,PullRight,Depress,Stretch,Dimple,
    Pucker,Funnel,Press,RaiseChin,Jaw,
    Pigment,StudioLight,Groom,HairShine,SoftSkin,
    Key,Fill,Rim,Azimuth,Warmth,
    Length,RootLift,Volume,TipFan,Hold,Stiffness,Damping,Gravity,Wind,Dynamics,ChannelCount
};
static_assert(groups*pageRows==ChannelCount);
struct Name {const char *cn,*tw,*en;};
struct Item {Name label;int au;int minimum=0,maximum=100,initial=0;bool toggle=false;};
inline constexpr Name groupNames[groups]={
 {"眉额","眉額","Brow"},{"眼颊","眼頰","Eyes"},{"口角","口角","Smile"},
 {"口唇","口唇","Lips"},{"显隐","顯隱","Look"},{"布光","布光","Light"},
 {"发型","髮型","Hair"},{"发效","髮效","Flow"}};
inline constexpr Name names[count]={
 {"陶艺师","陶藝師","Potter"},{"信使","信使","Courier"},{"药师","藥師","Herbalist"},{"侦察员","偵察員","Scout"},
 {"铁匠","鐵匠","Smith"},{"果商","果商","Orchard"},{"卫队长","衛隊長","Warden"},{"乐师","樂師","Bard"}};
inline constexpr Item channels[ChannelCount]={
 {{"内眉上提","內眉上提","Inner brow up"},1},{{"外眉上提","外眉上提","Outer brow up"},2},
 {{"皱眉","皺眉","Brow lower"},4},{{"上睑抬起","上瞼抬起","Upper lid up"},5},{{"眼睑收紧","眼瞼收緊","Lid tighten"},7},
 {{"左眼闭合","左眼閉合","Left blink"},45},{{"右眼闭合","右眼閉合","Right blink"},45},
 {{"视线左右","視線左右","Gaze sideways"},0,-100,100},{{"视线上下","視線上下","Gaze height"},0,-100,100},
 {{"提颊","提頰","Cheek raise"},6},
 {{"左嘴角上提","左嘴角上提","Left smile"},12},{{"右嘴角上提","右嘴角上提","Right smile"},12},
 {{"嘴角下压","嘴角下壓","Corners down"},15},{{"口角横拉","口角橫拉","Lip stretch"},20},
 {{"酒窝收紧","酒窩收緊","Dimpler"},14},
 {{"噘嘴","噘嘴","Pucker"},18},{{"圆唇","圓唇","Funnel"},22},{{"抿唇","抿唇","Lip press"},24},
 {{"下巴上提","下巴上提","Chin raise"},17},{{"下颌下移","下頜下移","Jaw drop"},26},
 {{"上色","上色","Color"},0,0,100,100,true},{{"肖像灯","肖像燈","Studio lights"},0,0,100,0,true},
 {{"头发","頭髮","Hair"},0,0,100,100,true},{{"发丝高光","髮絲高光","Hair sheen"},0,0,200,100},
 {{"皮肤柔光","皮膚柔光","Skin wrap"},0,0,200,100},
 {{"主光","主光","Key"},0,0,200,100},{{"补光","補光","Fill"},0,0,200,68},{{"轮廓光","輪廓光","Rim"},0,0,200,94},
 {{"光源偏转","光源偏轉","Light angle"},0,-100,100,0},{{"冷暖偏移","冷暖偏移","Warmth"},0,-100,100,12},
 {{"发束长度","髮束長度","Length"},0,70,135,100},{{"发根支撑","髮根支撐","Root lift"},0,0,100,50},
 {{"蓬松度","蓬鬆度","Volume"},0,0,100,50},{{"发梢外展","髮梢外展","Tip flare"},0,0,100,50},
 {{"造型保持","造型保持","Hold"},0,0,100,0},{{"弯曲硬度","彎曲硬度","Stiffness"},0,0,100,62},
 {{"阻尼","阻尼","Damping"},0,0,100,55},{{"重力","重力","Gravity"},0,0,150,85},
 {{"风力","風力","Wind"},0,0,100,48},{{"毛发解算","毛髮解算","Simulate"},0,0,100,0,true}
};
enum Preset : int {Neutral,Smile,Wink,Frown,Wonder,Pout,Quiet,Presets};
inline constexpr Name moods[Presets]={
 {"中性","中性","Neutral"},{"微笑","微笑","Smile"},{"眨眼","眨眼","Wink"},{"皱眉","皺眉","Frown"},
 {"惊讶","驚訝","Surprise"},{"噘嘴","噘嘴","Pucker"},{"沉思","沉思","Reflect"}};
enum Finish : int {Clay,Color,Portrait};
enum HairStyle : int {Original,Firm,Airy,Soft,Styles};
inline constexpr Name hairNames[Styles]={{"原样","原樣","Rest"},{"硬挺","硬挺","Firm"},{"蓬松","蓬鬆","Airy"},{"柔顺","柔順","Soft"}};
struct State {
    afedit::Form form{};
    void sculpt(int actor,int field,double t){if(form.rail(actor,field,t))++revision;}
    void adjustForm(int actor,int field,int sign){
        if(field<0||field>=afedit::count)return;
        const int n=form.value(actor,field)+sign*afedit::rows[field].step;
        if(form.set(actor,field,n))++revision;
    }
    void resetForm(int section=-1){form.clear(section);++revision;}
    int value[ChannelCount]{};
    bool manual=false;
    int mood=-1,style=0;
    unsigned revision=0;
    constexpr State(){for(int i=0;i<ChannelCount;i++)value[i]=channels[i].initial;}
    double get(int i)const{return i>=0&&i<ChannelCount?.01*value[i]:0.;}
    double fraction(int i)const{
        if(i<0||i>=ChannelCount)return 0;
        auto& c=channels[i];return double(value[i]-c.minimum)/(c.maximum-c.minimum);
    }
    bool set(int i,int raw){
        if(i<0||i>=ChannelCount)return false;
        auto& c=channels[i];
        const int next=c.toggle?(raw>=50?100:0):(raw<c.minimum?c.minimum:raw>c.maximum?c.maximum:raw);
        if(value[i]==next && (i>=Pigment||manual))return false;
        if(i>Length && i!=Wind && i!=Dynamics)style=-1;
        if(i>=Length && (i!=Dynamics || next))value[Groom]=100;
        if(i>=Hold && i<Dynamics)value[Dynamics]=100;
        value[i]=next;if(i<Pigment){manual=true;mood=-1;}
        ++revision;return true;
    }
    void rail(int i,double t){
        if(i<0 || i>=ChannelCount || t!=t)return;
        const auto& c=channels[i];
        double f=t<0?0:t>1?1:t;
        set(i,c.minimum+int(f*(c.maximum-c.minimum)+.5));
    }
    void step(int i,int direction){
        if(i>=0&&i<ChannelCount)set(i,value[i]+(channels[i].toggle?100:5)*direction);
    }
    void pose(int id){
        if(id<-1 || id>=Presets)return;
        for(int i=0;i<Pigment;i++)value[i]=0;
        manual=id>=0;mood=id;++revision;
        switch(id){
        case Smile:value[PullLeft]=63;value[PullRight]=56;value[Cheek]=44;value[Dimple]=26;break;
        case Wink:value[CloseRight]=100;value[OuterUp]=35;value[PullRight]=66;value[PullLeft]=33;value[Cheek]=29;break;
        case Frown:value[LowerBrow]=77;value[Squint]=39;value[Depress]=42;value[Press]=43;break;
        case Wonder:value[InnerUp]=75;value[OuterUp]=65;value[OpenLid]=68;value[Jaw]=56;value[Funnel]=23;break;
        case Pout:value[Pucker]=78;value[Funnel]=18;value[RaiseChin]=24;break;
        case Quiet:value[InnerUp]=20;value[Squint]=15;value[LookAcross]=-36;value[LookUp]=-46;value[Press]=26;break;
        default:break;
        }
    }
    void finish(int id){
        if(id<Clay||id>Portrait)return;
        set(Pigment,id==Clay?0:100);set(StudioLight,id==Portrait?100:0);
    }
    void hairstyle(int choice){
        if(choice<0||choice>=Styles)return;
        // Styles preserve the length chosen by the artist. A full reset
        // returns the unmodified cut, including its original length.
        if(choice==Original){
            for(int k=Length;k<=Dynamics;++k)value[k]=channels[k].initial;
        }else{
            constexpr int profiles[Styles-1][8]={
                {74,50,58,94,93,72,80,100},
                {90,88,69,73,57,45,86,100},{27,24,26,24,20,64,108,100}};
            for(int k=0;k<7;k++)value[RootLift+k]=profiles[choice-1][k];
            value[Dynamics]=profiles[choice-1][7];
        }
        value[Groom]=100;
        style=choice;++revision;
    }
    bool solveHair()const{
        return value[Groom] && (value[Dynamics] || value[Length]!=100 ||
               value[Volume]!=50 || value[RootLift]!=50 || value[TipFan]!=50);
    }
    void restore(){
        const unsigned n=revision+1;*this=State{};revision=n;
    }
};
struct Controls {
    State actors[count]{};
    int target=1,group=0;
    // In the field a moving head should carry its locks even before opening
    // the GM. The measurement studio still starts on the unmodified sculpt.
    static Controls field(){
        Controls c;
        for(auto& s:c.actors){
            s.value[Dynamics]=100;s.value[Wind]=0;
        }
        return c;
    }
    bool choose(int n){if(n<0||n>=count)return false;target=n;return true;}
    State& current(){return actors[target];}
    const State& current()const{return actors[target];}
    const State* at(int n)const{return n>=0&&n<count?actors+n:nullptr;}
    int index(int row)const{return pageRows*group+row;}
    void release(){for(auto& a:actors)a.restore();}
};
// Shared local displacement field (wearer's right, forward, up; millimetres).
// The eye margins and oral hinge are fitted separately for each topology.
struct Delta {double x=0,y=0,z=0;};
inline double magnitude(double v){return v<0?-v:v;}
inline double clamp01(double a){return a<=0?0:a>=1?1:a;}
inline double smooth01(double a){a=clamp01(a);return a*a*(3.-2.*a);}
inline double bump(double a,double size){double t=clamp01(1.-a*a/(size*size));return t*t;}
inline Delta warp(const State& s,double x,double y,double z,double eye,double lip,double width,bool brow=false){
    const double a=magnitude(x),side=x<0?-1.:1.,u=a-eye,l=z-lip;
    if(!s.manual || a>79 || y< -43 || z>73 || z<lip-62)return {};
    const double front=smooth01((y+43.)/44.);
    const double inner=bump(a-17.,26.),outer=bump(a-43.,26.);
    const double browMask=brow?1.:bump(z-22.,20.);
    const double frown=s.get(LowerBrow);
    Delta d{};
    d.z+=browMask*(s.get(InnerUp)*7.3*inner+s.get(OuterUp)*6.8*outer-frown*(5.8*inner+1.9*outer));
    d.x-=side*frown*3.*browMask*inner;
    d.y+=frown*2.45*browMask*inner;
    if(!brow){
        const double h=s.get(Cheek),cheek=bump(a-34.,32.)*bump(z+22.,29.);
        d.z+=h*5.1*cheek;d.y+=h*3.4*cheek;
        d.z+=s.get(Squint)*2.45*bump(u,20.)*bump(z+6.,12.);
        const double pull=s.get(x<0?PullLeft:PullRight);
        const double corner=bump(a-width,22.)*bump(l,19.);
        const double central=bump(a,width+10.)*bump(l,17.);
        const double purse=s.get(Pucker),funnel=s.get(Funnel),press=s.get(Press);
        const double dim=s.get(Dimple)*bump(a-width-6.,7.2)*bump(l-3.,7.);
        const double low=smooth01((4.-l)/9.);
        d.x+=side*(corner*(pull*4.+s.get(Stretch)*6.2+s.get(Depress)*.9)
              -(purse*5.6+funnel*3.1)*bump(l,17.)*bump(a-width,24.)*smooth01(a/14.));
        d.y+=central*(purse*6.4+funnel*4.9-press*1.4)-corner*pull*1.8-dim*2.5;
        d.z+=corner*(pull*7.1-s.get(Depress)*6.25)+dim*1.05;
        d.z+=central*((funnel*3.9)*(1.-2.*low)-press*l*.39);
        const double lower=bump(a,40.)*bump(l+15.,24.);
        d.z+=lower*s.get(RaiseChin)*4.3;
        d.y+=lower*s.get(RaiseChin)*1.9;
    }
    return {d.x*front,d.y*front,d.z*front};
}
// part 0 = skin, 1 = globe, 2 = brow, 3 = lid or lash. Distances are mm.
// Both renderers sample this field at their own mesh resolution.
inline Delta deformPoint(const State& state,int part,double x,double y,double z,double shutY,double shutZ,
                         double eye,double lip,double width,double cx,double cy,double cz){
    const double l=z-lip;
    const double shut=state.get(x<0?CloseLeft:CloseRight);
    Delta d;
    if(part==1){
        const auto H=state.get(LookAcross)*.285,V=state.get(LookUp)*.218;
        const double A=__builtin_sqrt(1.-H*H),B=__builtin_sqrt(1.-V*V);
        const double u=x-cx,v=y-cy,w=z-cz;
        const double yy=A*v-H*u;
        d.x=(A*u+H*v-u)*(1.-shut);
        d.y=(B*yy-V*w-v)*(1.-shut)-shut*2.45;
        d.z=(V*yy+B*w-w)*(1.-shut);
    }else{
        d=warp(state,x,y,z,eye,lip,width,part==2);
        if(part!=2){
            d.y+=shut*shutY;
            d.z+=shut*shutZ;
            const double open=state.get(OpenLid)*(1.-shut);
            d.z+=open*2.2*bump(magnitude(x)-eye,18.)*bump(z-5.,10.)*smooth01((y+1.)/15.);
        }
        if(part==0){
            const double jaw=state.get(Jaw)*smooth01((3.-l)/7.)*smooth01((y+56.)/52.)*
                smooth01((69.-magnitude(x))/28.)*smooth01((l+52.)/22.);
            d.z-=jaw*7.2;d.y-=jaw*(1.9-.018*l);
        }
    }
    return d;
}
struct Lamps {
    double key,fill,rim,bias,warm,sheen,wrap;
};
inline Lamps lighting(const State& state){
    return {state.get(Key),state.get(Fill),state.get(Rim),state.get(Azimuth),state.get(Warmth),
            state.get(HairShine),state.get(SoftSkin)};
}
// Same light directions and relative intensities in the two renderers.
// The engine adds the portrait bounce over its existing world lighting.
struct LightRig {double keyX,keyY,keyZ,key,fill,rim,warm,sheen,wrap;};
inline LightRig rig(const State& state){
    auto p=lighting(state);
    const double side=.57+.95*p.bias;
    const double alt=.62-.22*magnitude(p.bias);
    const double inv=1./__builtin_sqrt(side*side+.78*.78+alt*alt);
    return {side*inv,.78*inv,alt*inv,p.key,p.fill,p.rim,p.warm,p.sheen,p.wrap};
}
} // namespace ain::portrait
