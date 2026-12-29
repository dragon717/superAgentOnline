#pragma once
// This file is used by the game and by the measurement room. A session is
// local to its viewer. No lab control writes a graphics setting or a save.
namespace ain::lesson {
struct Words {const char *cn,*tw,*en;};
struct Topic {
    int id;
    Words title,dial,hint;
    const char* unit;
    int lo,hi,initial,reference,divisor,method;
};
inline constexpr Topic topics[]={
#include "Course.inl"
};
inline constexpr int count=sizeof(topics)/sizeof(topics[0]);
inline constexpr Words sections[]={
    {"几何","幾何","Pipeline"},{"光照","光照","Lighting"},{"镜头","鏡頭","Camera"},
    {"特效","特效","Effects"},{"动作","動作","Motion"}
};
constexpr bool valid(int id){return id>0&&id<=count;}
constexpr bool ordered(){
    for(int i=0;i<count;i++){
        const auto& t=topics[i];
        if(t.id!=i+1||t.lo>t.initial||t.initial>t.hi||t.lo>t.reference||t.reference>t.hi||
           t.reference==t.initial||!t.divisor||!t.hint.cn[0])return false;
    }
    return true;
}
static_assert(count==100&&ordered());
inline constexpr bool animated(int id){
    switch(id){
    case 1:case 5:case 6:case 9:case 10:case 15:case 18:case 27:case 28:
    case 47:case 53:case 54:case 55:case 56:case 57:case 60:case 61:case 62:
    case 63:case 65:case 66:case 67:case 68:case 69:case 70:case 71:case 72:
    case 74:case 75:case 76:case 77:case 78:case 79:case 80:case 81:case 82:
    case 83:case 84:case 85:case 86:case 88:case 89:case 90:case 93:case 95:
    case 98:case 99:case 100:return true;
    default:return false;
    }
}
inline constexpr int startFrame(int id){return id==99?71:id==66?28:id>=81&&id<=84?43:id==90?45:72;}
struct Session {
    int topic=1,level=topics[0].initial,directory=-1,frame=startFrame(1);
    bool paused=false,reference=false;
    double remainder=0;
    const Topic& item()const{return topics[topic-1];}
    int selected()const{return reference?item().reference:level;}
    double fraction()const{return double(level-item().lo)/(item().hi-item().lo);}
    bool moving()const{return directory<0&&animated(topic)&&!paused;}
    void set(int v){reference=false;level=v<item().lo?item().lo:v>item().hi?item().hi:v;}
    void rail(double t){
        if(!__builtin_isfinite(t))return;
        t=t<0.?0.:t>1.?1.:t;set(item().lo+int(t*(item().hi-item().lo)+.5));
    }
    void reset(){
        set(item().initial);frame=startFrame(topic);paused=false;remainder=0;
    }
    void choose(int id){
        if(!valid(id))return;
        if(id!=topic){topic=id;reset();}
        directory=-1;
    }
    void advance(double seconds){
        if(!moving()||!(seconds>0.&&seconds<.8))return;
        remainder+=seconds*60.;
        // Rendering is throttled. The timeline and step button keep 60 Hz units.
        if(remainder>=3.){int n=int(remainder);frame=(frame+n)%360;remainder-=n;}
    }
    bool press(int id){
        if(id==182){directory=directory<0?(topic-1)/10:-1;return true;}
        if(directory>=0){
            if(id>=187&&id<=191)directory=2*(id-187);
            else if(id>=192&&id<=201)choose(10*directory+id-191);
            else if(id==202||id==203)directory=directory/2*2+id-202;
            else return false;
            return true;
        }
        if(id==180||id==181)choose((topic-1+count+(id==180?-1:1))%count+1);
        else if(id==183&&animated(topic))paused=!paused;
        else if(id==184)reset();
        else if(id==185)reference=!reference;
        else if(id==186&&animated(topic)){paused=true;frame=(frame+1)%360;remainder=0;}
        else if(id==106||id==107)set(level+(id==106?-1:1));
        else return false;
        return true;
    }
};
} // namespace ain::lesson
