// The shared native control model and muscle field, compiled freestanding.
// Front-end code only owns the camera and GPU buffers.
#include "Play/ResidentControls.h"
using namespace ain::portrait;
namespace {
Controls desk;
struct Input {float x,y,z,shutY,shutZ;};
struct Output {float x,y,z;};
constexpr int capacity=40000;
Input inputs[capacity];
Output results[capacity];
double coeff[9];
namespace af=ain::afedit;
af::Proportions proportions{};
af::BoundPoint charts[capacity]{};
af::BrowSurface browSurface{};
float coverage[capacity*2];
bool valid(int k){return k>=0&&k<af::count;}
}
extern "C" {
#ifdef __wasm__
void* memset(void* p,int c, unsigned long n){auto* q=(volatile unsigned char*)p;for(unsigned long k=0;k<n;k++)q[k]=static_cast<unsigned char>(c);return p;}
void* memcpy(void* p,const void* from,unsigned long n){auto* q=(volatile char*)p;auto* a=(const char*)from;for(unsigned long k=0;k<n;k++)q[k]=a[k];return p;}
#endif
int pick(int id){return desk.choose(id);}
int activeRole(){return desk.target;}
int channelCount(){return ChannelCount;}
int groupCount(){return groups;}
int moodCount(){return Presets;}
int poseName(){return desk.current().mood;}
int controlled(){return int(desk.current().manual);}
const char* groupName(int n){return groupNames[n].cn;}
const char* nameOf(int n){return names[n].cn;}
const char* moodName(int n){return moods[n].cn;}
const char* channelName(int i){return channels[i].label.cn;}
int spec(int k,int part){
    if(k<0||k>=ChannelCount)return 0;
    const auto& c=channels[k];
    return part==0?c.minimum:part==1?c.maximum:part==2?c.initial:part==3?int(c.toggle):c.au;
}
int setValue(int n,int value){return desk.current().set(n,value);}
int valueOf(int n){return n<0||n>=ChannelCount?0:desk.current().value[n];}
void changeMood(int n){desk.current().pose(n);}
void changeFinish(int n){desk.current().finish(n);}
void restore(){desk.current().restore();}
void releaseAll(){desk.release();}
unsigned serial(){return desk.current().revision;}
double* lamps(){
    const auto a=rig(desk.current());
    coeff[0]=a.keyX;coeff[1]=a.keyY;coeff[2]=a.keyZ;coeff[3]=a.key;coeff[4]=a.fill;
    coeff[5]=a.rim;coeff[6]=a.warm;coeff[7]=a.sheen;coeff[8]=a.wrap;
    return coeff;
}
af::Proportions* afFrame(){return &proportions;}
float* afDye(){return browSurface.ink;}
unsigned short* afSurface(){return browSurface.depth;}
float* afCoverage(){return coverage;}
af::BoundPoint* afChart(){return charts;}
int afCount(){return af::count;}
int afStart(int n){return n>=0&&n<=5?af::starts[n]:-1;}
const char* afName(int k){return valid(k)?af::rows[k].cn:"";}
const char* afKey(int k){return valid(k)?af::rows[k].id:"";}
const char* afUnit(int k){return valid(k)?af::rows[k].unit:"";}
int afSpec(int k,int field){
    if(!valid(k))return 0;
    const auto& r=af::rows[k];
    return field==0?r.lo:field==1?r.hi:field==2?r.step:r.seed[desk.target];
}
int afValue(int k){return valid(k)?desk.current().form.value(desk.target,k):0;}
int afSet(int k,int scaled){
    auto& current=desk.current();
    if(!current.form.set(desk.target,k,scaled))return 0;
    ++current.revision;return 1;
}
int afActive(){return desk.current().form.active();}
void afReset(int region){if(region>=-1&&region<5)desk.current().resetForm(region);}
Input* bufferIn(){return inputs;}
Output* bufferOut(){return results;}
// Per-topology seam data comes from the actual eyelid/globe intersection.
// Deformation is written as a delta from the unmodified GLB in metres.
int deform(int total,int part,double eye,double lip,double width,double cx,double cy,double cz){
    if(total<0||total>capacity)return 0;
    const auto& state=desk.current();
    af::Field field(proportions,&state.form,desk.target,&browSurface);
    for(int i=0;i<total;i++){
        const auto& a=inputs[i];
        auto d=deformPoint(state,part,a.x,a.y,a.z,a.shutY,a.shutZ,eye,lip,width,cx,cy,cz);
        af::vec3 local(a.x,a.y,a.z);
        auto v=field.evaluate(charts[i],local);
        d.x+=v.x;d.y+=v.y;d.z+=v.z;
        if(part==0){
            const auto coat=field.rootLayer(charts[i],local,v);
            coverage[2*i]=coat.x;coverage[2*i+1]=coat.y;
        }
        results[i]={float(d.x*.001),float(d.z*.001),float(-d.y*.001)};
    }
    return total;
}
}

#include "Play/ResidentStrands.h"
namespace {
constexpr int guideLimit=1360;
Guide guides[guideLimit],trial[guideLimit];
// Each side has its own velocities, but uses the same imported curves and
// the exact game solver. The display palette is consumed after each pass.
struct Measurement {
    Point calm[guideLimit]{};
    double arc=0,tip=0;
    int measured=0;
};
Measurement metrics[2];
bool hasLongLocks=false;
float centres[knots*3],transforms[guideLimit*knots*12];
int guideCount=0;
// Encode one rigid rotation about the local centre of each guide section.
// The skin follows the displaced tangent while retaining its own cross-section.
void packGuide(const Guide& g,float* dst){
    for(int k=0;k<knots;k++,dst+=12){
        auto r=rotation(g,k);const double i=r.x,j=r.y,h=r.z,w=r.w;
        const Point ref=g.rest[k],delta=g.q[k]-ref;
        dst[0]=float(ref.x*.001);dst[1]=float(ref.z*.001);dst[2]=float(-ref.y*.001);dst[3]=0;
        dst[4]=float(delta.x*.001);dst[5]=float(delta.z*.001);dst[6]=float(-delta.y*.001);dst[7]=0;
        dst[8]=float(i);dst[9]=float(h);dst[10]=float(-j);dst[11]=float(w);
    }
}
}
extern "C" {
int guideKnots(){return knots;}
int guideCapacity(){return guideLimit;}
float* guideInput(){return centres;}
float* guideTexture(){return transforms;}
void clearGuides(){guideCount=0;hasLongLocks=false;}
int addGuide(int zone,double mobile,double seed){
    if(guideCount>=guideLimit || zone<Short || zone>Ribbon)return -1;
    Guide& g=guides[guideCount];g.zone=zone;g.mobile=mobile;g.seed=seed;
    g.parent=-1;g.attach=0.;
    for(int k=0;k<knots;k++)g.rest[k]={centres[3*k],centres[3*k+1],centres[3*k+2]};
    g.place();if(zone==Loose)hasLongLocks=true;
    return guideCount++;
}
int parentGuide(int child,int parent,double attach){
    if(child<0||child>=guideCount||parent< -1||parent>=child||!(attach>=0.&&attach<=1.))return 0;
    guides[child].parent=parent;guides[child].attach=attach;
    return 1;
}
static int integrate(double time,int steps,int restart,double windGain,int bank,int field,int value){
    if(steps<0 || steps>12 || !(time>=0. && time<1.e8) || !(windGain>=0. && windGain<=1.))return -1;
    if(bank<0||bank>1||field<-1||field>=Dynamics||(field!=-1 && field<Length))return -1;
    State s=desk.current();
    if(field>=0){
        if(value<channels[field].minimum||value>channels[field].maximum)return -1;
        // A trial changes one number, including when the original is static.
        // It must not trigger UI side effects or commit a style to the NPC.
        s.value[field]=value;
    }
    auto& m=metrics[bank];
    m.arc=m.tip=0.;m.measured=0;
    const int wind=s.value[Wind];
    s.value[Wind]=int(wind*windGain+.5);
    Guide* set=bank?trial:guides;
    if(restart){
        for(int i=0;i<guideCount;i++){
            if(bank)set[i]=guides[i];
            set[i].place();
        }
        if(field>=0){
            State rest=s;rest.value[Wind]=0;
            ain::portrait::solveGuides(set,guideCount,rest,0.,1./60.,true);
            for(int i=0;i<guideCount;i++){
                m.calm[i]=set[i].q[knots-1];set[i].place();
            }
        }
    }
    if(!steps||!s.value[Dynamics]||!s.solveHair())
        ain::portrait::solveGuides(set,guideCount,s,time,1./60.,true);
    else for(int j=0;j<steps;j++)
        ain::portrait::solveGuides(set,guideCount,s,time-double(steps-1-j)/60.,1./60.);
    for(int i=0;i<guideCount;i++){
        Guide& g=set[i];
        const bool measure=field>=0 && g.zone==(hasLongLocks?Loose:Short);
        if(measure){
            ++m.measured;
            for(int j=1;j<knots;j++)m.arc+=mag(g.q[j]-g.q[j-1]);
            m.tip+=mag(g.q[knots-1]-m.calm[i]);
        }
        packGuide(g,transforms+i*12*knots);
    }
    if(m.measured){m.arc/=m.measured;m.tip/=m.measured;}
    return guideCount;
}
int solveGuides(double time,int steps,int restart,double windGain){
    return integrate(time,steps,restart,windGain,0,-1,0);
}
int solveTrial(double time,int steps,int restart,double windGain,int bank,int field,int value){
    if(field<Length)return -1;
    return integrate(time,steps,restart,windGain,bank,field,value);
}
double trialMetric(int which,int key){
    if(which<0||which>1)return -1.;
    const auto& m=metrics[which];
    return key==0?m.arc:key==1?m.tip:key==2?m.measured:-1.;
}
void hairStyle(int n){desk.current().hairstyle(n);}
int styleName(){return desk.current().style;}
const char* hairName(int k){return hairNames[k].cn;}
int activeHair(){return desk.current().solveHair()?1:0;}
}
