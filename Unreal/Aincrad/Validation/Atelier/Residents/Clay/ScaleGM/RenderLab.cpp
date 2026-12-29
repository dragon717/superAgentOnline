// Freestanding bridge. The same session transitions run behind the native
// GM controls. No generated registry, browser evaluator or GPU readback.
#include "Play/RenderLab/Canvas.h"
using namespace ain::lesson;
namespace {
Session session;
Canvas renderer;
const char* label(Words text,int language){
    return language==1?text.tw:language==2?text.en:text.cn;
}
}
extern "C" {
#ifdef __wasm__
void* memset(void* p,int value,unsigned long n){
    auto* d=static_cast<volatile unsigned char*>(p);
    for(unsigned long i=0;i<n;++i)d[i]=static_cast<unsigned char>(value);
    return p;
}
void* memcpy(void* p,const void* src,unsigned long n){
    auto* d=static_cast<volatile unsigned char*>(p);
    auto* s=static_cast<const unsigned char*>(src);
    for(unsigned long i=0;i<n;++i)d[i]=s[i];
    return p;
}
#endif
int labSize(){return count;}
const char* labText(int id,int key,int language){
    if(!valid(id))return "";
    auto& spec=topics[id-1];
    if(key==0)return label(spec.title,language);
    if(key==1)return label(spec.dial,language);
    if(key==2)return label(spec.hint,language);
    if(key==3)return spec.unit;
    if(key==4)return label(sections[(id-1)/20],language);
    return "";
}
int labSpec(int id,int key){
    if(!valid(id))return 0;
    auto& spec=topics[id-1];
    switch(key){
        case 0:return spec.lo;
        case 1:return spec.hi;
        case 2:return spec.initial;
        case 3:return spec.reference;
        case 4:return spec.divisor;
        case 5:return spec.method;
        case 6:return animated(id);
        default:return 0;
    }
}
void labSelect(int id){session.choose(id);}
void labSet(int v){session.set(v);}
int labPress(int id){return session.press(id);}
int labValue(){return session.level;}
int labTopic(){return session.topic;}
int labPaused(){return session.paused;}
void labAdvance(double seconds){session.advance(seconds);}
int labTime(){return session.frame;}
void labSeek(int frame){
    if(frame>=0&&frame<360){session.frame=frame;session.remainder=0;session.paused=true;}
}
int labWork(int slot){return slot?renderer.secondary:renderer.work;}
const unsigned* labRender(int id,int v,int tick,int width){
    return renderer.render(id,v,tick,width)?renderer.rgba:nullptr;
}
}
