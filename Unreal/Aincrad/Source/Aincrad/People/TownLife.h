#pragma once
#include "People/Resident.h"
#include "People/PropContact.h"
#include "People/TownDress.h"
#include "Play/ResidentMarks.h"
namespace ain::people::town {
constexpr std::array<Local,8> castOrder{Local::Scout,Local::Potter,Local::Herbalist,Local::Orchard,
                                      Local::Warden,Local::Smith,Local::Bard,Local::Courier};
struct Life {
    using Finish=tailoring::Finish;
    using Form=handrig::Pose;
    const Cast& cast;
    Person& actor;
    const FaceBase& face;
    Local id;
    double time;
    bool fine;
    BodyPose b;
    double s;
    V root,rightward,front,up;
    tailoring::Cutter tool;
    const Finish dark{0x372326,.56f},wood{0x88482b,.61f,0,ClothFinish::Timber},pale{0xe8cba0},gold{0xd2a05d,.32f,.73f},
                 bronze{0x885333,.41f,.61f},black{0x1e242e,.42f,.58f},silver{0xbecad5,.34f,.75f};
    double mood=.3,pulse=.0,observation=0.;
    Form forms[2]{Form::Sword,Form::Sword};
    float bend[2]{.26f,.26f};
    V eyepiece{},telescope{},stock{},headOfHammer{},strum{};
    Basis aim{},bench{};
    PropContact touch[2]{};
    double moveSkin[2]{};
    V ceramicBase{},appleCentre{},bottleBase{},bouquet{},hammerGrip{},tongsGrip{},swordGrip{},swordDir{};
    Pose paper{},lute{};
    double luteReach=0.;
    static constexpr double swordScale=.91;
    static constexpr double dieHeight=.133,tongRadius=.006,tongSpread=.009;
    bool working=false,returnStride=false;
    double soleAdjustment[2]{};
    tailoring::CutList* seams=nullptr;
    const ResidentBody* reaction=nullptr;
    const WindLoad* weather=nullptr;
    double now=0.,floorZ=0.;
    Life(const Cast& c,Person& a,const FaceBase& source,Local role,const BodyPose& pose,double stamp,bool near,
         V ground={},double shopYaw=0.):
        cast(c),actor(a),face(source),id(role),time(stamp),fine(near),b(pose),s(b.scale),
        root(b.neck),rightward(b.chest.x),front(b.chest.y),up(b.chest.z),
        tool{actor.parts[Fabric],b,0,near,s}{
        floorZ=ground.z;bench=axes(shopYaw);
        stock=ground+bench.world({.054,.432,.828});
    }
    V offset(double x,double y,double z)const{return root+(rightward*x+front*y+up*z)*s;}
    V palm(int j)const{
        const auto& h=actor.fingers[j];
        return h.joints[0]*.16+(h.joints[5]+h.joints[17])*.42;
    }
    V pinch(int j)const{
        auto& h=actor.fingers[j];
        return (h.joints[4]+h.joints[8])*.5;
    }
    void reach(int j,V goal,V fingers,V palmNormal,Form form,float curl,bool grip=false){
        // The prop can follow the solved wrist. Never extend the two bones
        // to force a wrist to a target outside the elbow's reachable annulus.
        auto a=b.shoulder[j],aa=b.elbow[j],end=b.wrist[j];
        const double upper=length(aa-a),fore=length(end-aa);
        auto dir=unit(goal-a);
        const double length0=std::clamp(length(goal-a),std::abs(upper-fore)+.025,upper+fore-.004);
        double along=(upper*upper-fore*fore+length0*length0)/(2*length0);
        V pole=rightward*(j?.6:-.6)-up-front*.35;
        if(id==Local::Bard&&j==1&&grip)
            pole=lute.r.x*.61+.94*lute.r.y-.68*lute.r.z;
        auto transverse=unit(pole-dir*dot(pole,dir));
        if(length(transverse)<.7)transverse=unit(cross(dir,front));
        const double radius=std::sqrt(std::max(0.,upper*upper-along*along));
        // The elbow may swivel around the shoulder-to-wrist chord. Use
        // that remaining degree of freedom before bending the wrist away
        // from the contact tangent.
        if(grip&&radius>.002){
            const V requested=unit(fingers);
            const V crosswise=requested-dir*dot(dir,requested);
            const double y=length(crosswise);
            if(y>1.e-5){
                const V radial=crosswise/y;
                const double accepted=std::clamp(((length0-along)*dot(dir,requested)-fore*std::cos(1.033))/(y*radius),-1.,1.);
                if(dot(transverse,radial)>accepted){
                    const V tangent=cross(dir,radial);
                    const double sign=dot(transverse,tangent)<0.?-1.:1.;
                    transverse=radial*accepted+tangent*(sign*std::sqrt(1.-accepted*accepted));
                }
            }
        }
        b.elbow[j]=a+dir*along+transverse*radius;
        b.wrist[j]=a+dir*length0;
        auto strain=unit(b.wrist[j]-b.elbow[j]);
        const V requested=unit(fingers);
        double limit=std::acos(std::clamp(dot(requested,strain),-1.,1.));
        b.fingers[j]=limit>1.09?wear::rotate(strain,cross(strain,requested),1.09):requested;
        V normal=unit(palmNormal-b.fingers[j]*dot(palmNormal,b.fingers[j]));
        if(length(normal)<.5)normal=unit(cross(rightward,b.fingers[j]));
        if(length(normal)<.5)normal=unit(cross(front,b.fingers[j]));
        b.palm[j]=normal;forms[j]=form;bend[j]=curl;
    }
    // Idle and talk share the same two supports. The action clips retain
    // their authored travel. Set the work stance from hip breadth and reach,
    // preserving both bones, the toe vector and the full upper-body pose.
    void plant(){
        const double spread[]={1.21,1.32,1.04,1.39,1.57,1.26,1.54,1.15};
        const double pelvis=length(b.thigh[1]-b.thigh[0]);
        const V lateral=unit(flat(b.thigh[1]-b.thigh[0]));
        const V around=unit(cross(Z,lateral));
        const V centre=(b.ankle[0]+b.ankle[1])*.5;
        V anchor[2];
        double lift=.048*s;
        const double lengthRate=id==Local::Smith||id==Local::Warden?.989:.997;
        for(int j:{0,1}){
            const double side=j?1.:-1.;
            const V ankle=b.ankle[j];
            anchor[j]=centre+lateral*(side*.5*pelvis*spread[int(id)])+
                       around*(dot(ankle-centre,around)*.65)+Z*(ankle.z-centre.z);
            const V span=b.thigh[j]-anchor[j];
            const double reach=lengthRate*(length(b.thigh[j]-b.knee[j])+length(b.knee[j]-ankle));
            const double height=std::sqrt(std::max(0.,reach*reach-dot(flat(span),flat(span))));
            lift=std::min(lift,std::max(0.,height-span.z));
        }
        // A narrower stance releases the knees. Give the pelvis that
        // height before solving, without moving the eyes or either target.
        b.hip.z+=lift;b.waist.z+=lift*.56;b.ribs.z+=lift*.18;
        for(int j:{0,1}){
            const V hip=b.thigh[j],knee=b.knee[j],ankle=b.ankle[j],target=anchor[j];
            const V upper=knee-hip,lower=ankle-knee;
            const V raised=hip+Z*lift;
            const V span=target-raised,dir=unit(span);
            const double d=length(span);
            if(d<=std::abs(length(upper)-length(lower))+.001||d>=length(upper)+length(lower))continue;
            const double along=(dot(upper,upper)-dot(lower,lower)+d*d)/(2.*d);
            V pole=unit(upper-dir*dot(dir,upper));
            if(length(pole)<.7)continue;
            // Preserve the forward bend, but take out the old wide stance
            // from the knee plane as well as the ankle targets.
            V ahead=unit(around-dir*dot(dir,around));
            if(dot(pole,ahead)>0.)pole=unit(pole*.18+ahead*.82);
            b.thigh[j]=raised;
            b.knee[j]=raised+dir*along+pole*std::sqrt(std::max(0.,dot(upper,upper)-along*along));
            b.toe[j]=b.toe[j]+(target-ankle);b.ankle[j]=target;
        }
    }
    void balance(){
        plant();
        double swing=0.,lean=0.,tilt=0.,sideways=0.,head=0.,lift=0.;
        switch(id){
        case Local::Potter:swing=.153;tilt=.026;lean=.037*pulse;head=-.088;break;
        case Local::Courier:swing=-.084-.324*pulse;lean=.158*pulse;tilt=-.057;sideways=.012*pulse;break;
        case Local::Herbalist:swing=.301;tilt=-.042;head=-.355;lift=.107;break;
        case Local::Scout:
            observation=smooth((pulse-.089)/.29);
            swing=.112+.229*observation;
            head=-.113+observation*(.514+.187*std::sin(time*.67));
            lift=-.06+observation*(.14+.036*std::sin(time*.95));break;
        case Local::Smith:swing=.309*pulse-.099;lean=.203-.175*pulse;tilt=.064*pulse;lift=-.48+.092*pulse;head=.166;break;
        case Local::Orchard:swing=-.18;tilt=.081;sideways=-.025;lean=.039+.061*pulse;break;
        case Local::Warden:swing=-.11;lift=.029;break;
        case Local::Bard:swing=-.201;tilt=.077;head=-.211;lift=-.354+.071*std::sin(.74*time);break;
        }
        auto adjust=[&](V v){
            return wear::rotate(wear::rotate(wear::rotate(v,up,swing),rightward,-lean),front,tilt);
        };
        const V pivot=b.waist;
        const V shift=rightward*(sideways*s);
        auto position=[&](V q){return pivot+shift+adjust(q-pivot);};
        for(V* q:{&b.head,&b.eyes,&b.crown,&b.neck,&b.ribs})*q=position(*q);
        b.waist=b.waist+shift;b.hip=b.hip+shift*.62;
        for(int j:{0,1}){
            b.shoulder[j]=position(b.shoulder[j]);b.elbow[j]=position(b.elbow[j]);b.wrist[j]=position(b.wrist[j]);
        }
        b.chest={adjust(rightward),adjust(front),adjust(up)};
        if(id==Local::Smith||id==Local::Herbalist||id==Local::Bard||id==Local::Scout){
            const auto previous=b.skull;
            auto dir=[&](V v){return wear::rotate(wear::rotate(v,up,-head),previous.x,lift);};
            b.skull={dir(previous.x),dir(previous.y),dir(previous.z)};
        }
        // Recompose after both the torso turn and the independent gaze.
        ShoulderFrame(b,id).aim(b);
        root=b.neck;rightward=b.chest.x;front=b.chest.y;up=b.chest.z;
    }
    // Position the wrist from the measured palm or pinch. IK still
    // preserves both arm lengths. The hand rig remains the original rig.
    void palmTarget(int j,V goal,V forward,V normal,Form form,float amount,bool tips=false){
        const double size=lady(id)?1.13:1.10;
        V target=goal-unit(forward)*(tips?.098:.045);
        for(int step=0;step<3;++step){
            reach(j,target,forward,normal,form,amount,true);
            const auto rig=cast.handRig(lady(id),j).script(form,Cast::source(b.wrist[j]),
                Cast::source(b.fingers[j]),Cast::source(b.palm[j]),amount);
            auto joint=[&](int i){return b.wrist[j]+(Cast::game(rig[i])-b.wrist[j])*size;};
            const V point=tips?(joint(4)+joint(8))*.5:joint(0)*.16+(joint(5)+joint(17))*.42;
            if(length(goal-point)<.0001)break;
            target=target+(goal-point);
        }
    }
    void graspBar(int j,V where,V axis,V inward,double radius,float curl=.83f,
                  double contactDepth=.0205,double pitch=0.){
        axis=unit(axis);
        inward=unit(inward-axis*dot(axis,inward));
        const V along=unit(cross(axis,inward)*(j?-1.:1.)+axis*pitch);
        palmTarget(j,where-inward*(radius*1.105+contactDepth),along,inward,Form::Staff,curl);
        touch[j]={PropContact::Bar,{where,tailoring::orient(axis,inward)},radius,s};
    }
    void prepareProp(){
        switch(id){
        case Local::Potter:{
            ceramicBase=offset(.0,.343+.073*pulse,-.247+.047*pulse);
            const V side=ceramicBase-rightward*(.087*s+.015)+up*(.065*s)-front*.018;
            palmTarget(0,side,front+up*.11,rightward,Form::Sword,.18f);
            palmTarget(1,ceramicBase+rightward*.021-up*.015-front*.014,
                       -rightward+front*.56,up,Form::Sword,.094f);
            for(auto& c:touch)c={PropContact::Jar,{ceramicBase,b.chest},0.,s};
            break;
        }
        case Local::Courier:{
            const V pinchPoint=offset(.095,.472+.047*pulse,-.133+.037*pulse);
            const V direction=unit(front-rightward*.283+up*.23);
            paper.r=tailoring::orient(up,rightward+front*.211);
            paper.p=pinchPoint+paper.r.world({.046,0.,-.049})*s;
            palmTarget(1,pinchPoint,direction,-up,Form::Pinch,.86f,true);
            touch[1]={PropContact::Card,paper,0.,s,{.095*s,.0023*s,.065*s}};
            break;
        }
        case Local::Herbalist:{
            bottleBase=offset(-.199,.276,.036+.067*pulse);
            const V cap=bottleBase+up*(.019*s);
            graspBar(0,cap,up,rightward+front*.1,.016*s,.67f);
            bouquet=offset(.117,.272,-.179);
            graspBar(1,bouquet,up,-rightward+front*.37,.0138*s,.82f);
            break;
        }
        case Local::Scout:{
            const V axis=aim.z;
            graspBar(0,telescope+axis*(.066*s),-axis,aim.x+aim.y*.62,.0393*s);
            graspBar(1,telescope-axis*(.039*s),-axis,-aim.x+aim.y*.49,.02995*s);
            break;
        }
        case Local::Smith:{
            const V axis=unit(bench.y*.724+Z*((pulse-.56)*.40)-bench.x*.658);
            hammerGrip=headOfHammer-axis*.232;
            graspBar(1,hammerGrip,axis,-bench.x+Z*.15,.015*s);
            tongsGrip=stock-bench.x*.255-bench.y*.176+Z*(.165*s);
            const auto pivot=stock-bench.x*.141-bench.y*.051+Z*(.144*s);
            // Grip the envelope of both handles, including their spread
            // beyond the heel of the palm when a gust turns the wrist.
            graspBar(0,tongsGrip,pivot-tongsGrip,bench.x-bench.y+Z*.14,tongRadius*s+tongSpread);
            break;
        }
        case Local::Orchard:{
            appleCentre=offset(.058,.418+.08*pulse,-.142+.091*pulse);
            palmTarget(1,appleCentre-up*(.043*s+.016)-front*.021,
                       front+up*.085,up,Form::Sword,.213f);
            touch[1]={PropContact::Apple,{appleCentre+up*(.002*s),b.chest},0.,s,
                      {.0544*s,.0544*s,.052*s}};
            break;
        }
        case Local::Warden:{
            swordGrip=offset(-.044,.354,-.32);
            swordDir=unit(-up+front*.169);
            using H=smith::NightHilt;
            const double wrap=swordScale*H::grip+.00185;
            graspBar(0,swordGrip,-swordDir,rightward+front*.112,wrap,.86f,.017,.112);
            touch[0].frame.r=tailoring::orient(-swordDir,rightward);
            touch[0].aspect=smith::wrapAspect;
            const double cap=swordScale*H::tip+.00068;
            palmTarget(1,swordGrip-swordDir*(cap+.0118)+rightward*.016+front*.014,-rightward+front*.11,
                       swordDir,Form::Sword,.385f);
            touch[1]={PropContact::Pommel,{swordGrip,Basis{rightward,-swordDir,cross(rightward,-swordDir)}},
                      cap,swordScale};
            break;
        }
        case Local::Bard:{
            lute.p=offset(.065,.265,-.309);
            const V end=offset(-.291,.306,-.109);
            luteReach=length(end-lute.p);
            lute.r=tailoring::orient(unit(end-lute.p),up);
            if(dot(lute.r.y,front)<0){lute.r.x=-lute.r.x;lute.r.y=-lute.r.y;}
            const V grip=lute.at({0,.048,luteReach-.052});
            graspBar(0,grip,lute.r.z,lute.r.x-lute.r.y*.12,.037,.78f);
            touch[0]={PropContact::Fingerboard,{grip,lute.r},.037,1.};
            palmTarget(1,lute.at({.070,.126,-.006})+strum,
                      lute.r.z*.38-lute.r.x*1.09-lute.r.y*.895,-lute.r.y,Form::Sword,.127f);
            touch[1]={PropContact::Strings,lute,.0864,1.,{0.,0.,luteReach}};
            break;
        }
        }
    }
    // Flex the two supported legs without sliding either sole. The world
    // still owns the resident's foot, flight, injury and work destination.
    void braceInWind(){
        if(!weather||length(weather->lean)<.00001)return;
        const V pressure=clampLength(weather->lean,1.);
        const double load=length(pressure);
        const bool flying=reaction&&reaction->airborne;
        const bool planted=!working||(!flying&&reaction&&reaction->braced(now));
        const V lateral=flat(pressure);
        const V axis=cross(Z,lateral);
        const V pivot=b.hip;
        // A worker supporting two tools on a fixed bench can bend less
        // than a person carrying a prop. Sit the pelvis back to leave
        // room for the knees while keeping both wrists within reach.
        const bool supported=id==Local::Smith&&!working;
        const V shift=planted?(supported?-bench.y*(.055*load)-lateral*.011-Z*(load*.038):
                              -lateral*.019-Z*(load*.066))*s:V{};
        if(planted)for(int j:{0,1}){
            const V hip=b.thigh[j],knee=b.knee[j],foot=b.ankle[j];
            const double thigh=length(knee-hip),shin=length(foot-knee);
            const V rootAt=hip+shift,span=foot-rootAt;
            const double r=length(span);
            if(r<=std::abs(thigh-shin)+1.e-6||r>=thigh+shin-.00001)continue;
            const V along=span/r;
            const double t=(thigh*thigh-shin*shin+r*r)/(2.*r);
            const V bendAxis=unit(foot-hip);
            V pole=unit(knee-hip-bendAxis*dot(knee-hip,bendAxis));
            if(length(pole)<.7)pole=b.pelvis.y;
            pole=unit(pole-along*dot(pole,along));
            b.thigh[j]=rootAt;
            b.knee[j]=rootAt+along*t+pole*std::sqrt(std::max(0.,thigh*thigh-t*t));
        }
        b.hip=pivot+shift;
        // The rib cage follows the flow. Counter-rotate the head to keep
        // sight of the work or threat, tucking the chin under an updraft.
        const double angle=(flying?.37:working?.18:supported?.122:.28)*length(lateral);
        auto turn=[&](V v){return wear::rotate(v,axis,angle);};
        auto gaze=[&](V v){
            return wear::rotate(wear::rotate(v,axis,angle*.58),rightward,-load*.105);
        };
        for(auto* q:{&b.waist,&b.ribs,&b.neck})*q=b.hip+turn(*q-pivot);
        for(int j:{0,1}){
            for(V* q:{&b.shoulder[j],&b.elbow[j],&b.wrist[j]})*q=b.hip+turn(*q-pivot);
            b.palm[j]=turn(b.palm[j]);b.fingers[j]=turn(b.fingers[j]);
        }
        b.chest={turn(b.chest.x),turn(b.chest.y),turn(b.chest.z)};
        orientHead(b,id,{gaze(b.skull.x),gaze(b.skull.y),gaze(b.skull.z)});
        root=b.neck;rightward=b.chest.x;front=b.chest.y;up=b.chest.z;
    }
    void act(Motion move){
        if(reaction && move==Motion::Ready){
            working=true;mood=0.;
            const double hurt=reaction->pain(now);
            const double flight=reaction->airborne?sat(length(reaction->velocity)/3.):0.;
            // Move the skeleton before fitting the coat, hair and hands. The
            // free arm trails the pull, the other arm shields the rib cage.
            const double bendAngle=-.29*hurt+flight*(reaction->pulled(now)?-.37:.30);
            auto turnBone=[&](V q){return wear::rotate(q,rightward,bendAngle);};
            for(auto* q:{&b.waist,&b.ribs,&b.neck,&b.eyes,&b.head,&b.crown})
                *q=b.hip+turnBone(*q-b.hip);
            for(auto* frame:{&b.chest,&b.skull})
                *frame={turnBone(frame->x),turnBone(frame->y),turnBone(frame->z)};
            for(int j:{0,1}){
                for(auto q:{&b.shoulder[j],&b.elbow[j],&b.wrist[j]})*q=b.hip+turnBone(*q-b.hip);
                const double lift=flight*(j?.46:-.32);
                for(auto q:{&b.knee[j],&b.ankle[j],&b.toe[j]})
                    *q=b.thigh[j]+wear::rotate(*q-b.thigh[j],rightward,lift);
                for(auto q:{&b.ankle[j],&b.toe[j]})
                    *q=b.knee[j]+wear::rotate(*q-b.knee[j],rightward,-flight*(j?.84:.61));
            }
            root=b.neck;rightward=b.chest.x;front=b.chest.y;up=b.chest.z;
            braceInWind();
            reach(0,offset(.064,.165,-.21),rightward+up*.38,-front,Form::Staff,.72f);
            reach(1,offset(.225+.292*flight,.31-.19*flight,-.25+.36*flight),
                  rightward+front*.22,-up,id==Local::Courier?Form::Pinch:Form::Sword,id==Local::Courier?1.f:.18f);
            if(id==Local::Courier){
                paper.r=axes(std::atan2(front.x,front.y),-.16);
                paper.p=b.wrist[1]+b.fingers[1]*.112+paper.r.world({.078,0.,-.049})*s;
                touch[1]={PropContact::Card,paper,0.,s,{.095*s,.0067*s,.065*s}};
            }
            return;
        }
        const double tau=2.*pi;
        const double speed=id==Local::Smith?.68:id==Local::Bard?.61:id==Local::Scout?.113:.201;
        pulse=.5-.5*std::cos(tau*speed*time+int(id)*.72);
        working=move==Motion::Carry||move==Motion::Walk;
        mood=.22+.21*pulse;
        if(working){braceInWind();return;}
        balance();
        braceInWind();
        switch(id){
        case Local::Potter:case Local::Herbalist:break;
        case Local::Courier:{
            // Catch the satchel strap under the cape hem with the free
            // hand. Placing this wrist at the upper chest puts the cuff and
            // the curled fingers on opposite sides of the same panel.
            reach(0,offset(-.126,.203,-.246),up*.59+front*.34+rightward*.716,
                  -front+rightward*.37,Form::Staff,.555f,true);
            mood=.53+.47*pulse;
            break;
        }
        case Local::Scout:{
            // Lift clear of the chin first. Close the remaining gap
            // along the measured right optical axis, then open the view.
            const V lowered=unit(front+rightward*.25-up*.54);
            const double lift=smooth(observation/.72);
            const double close=smooth((observation-.44)/.56);
            const V lens=b.eyes+b.skull.world({face.eye*.001,.016,face.optic*.001});
            const V clear=lens+b.skull.y*.172+rightward*.032;
            const V raised=tailoring::between(offset(.071,.267,-.086),clear,lift);
            aim=tailoring::orient(unit(tailoring::between(lowered,b.skull.y,lift)),b.skull.x);
            eyepiece=tailoring::between(raised,lens,close);
            telescope=eyepiece+aim.z*(.111*s);
            break;
        }
        case Local::Orchard:{
            // The free hand rests over the flap. Use its actual waist
            // placement so turning to offer the fruit cannot move the
            // torso-mounted wrist through the pelvis-mounted pouch.
            const auto waist=Bodice::waistSize(afedit::residents[int(id)],*afedit::workwear[int(id)]);
            const auto flap=tailoring::Cutter::pouchFrame(b,waist.x/s,waist.y/s,false);
            palmTarget(0,flap.at({.012,.079*s,.027}),-flap.r.z+flap.r.x*.085,
                       -flap.r.y,Form::Sword,.153f);
            mood=.61+.35*pulse;
            break;
        }
        case Local::Smith:
            headOfHammer=stock+Z*((dieHeight+.079)*s+.293*smooth(pulse))-
                bench.y*(.067*pulse)+bench.x*(.057*pulse);
            break;
        case Local::Warden:
            mood=.06;
            break;
        case Local::Bard:
            strum=up*(s*.024*std::sin(time*5.84));
            mood=.21;
            break;
        }
        prepareProp();
    }
    void hands(){for(int j:{0,1})handMesh(j);}
    void handMesh(int j){
        auto& dest=actor.parts[Fabric];
        const int role=lady(id)?1:0;
        const double scale0=role?1.13:1.10;
        auto joints=cast.handRig(role,j).script(forms[j],Cast::source(b.wrist[j]),Cast::source(b.fingers[j]),
                                        Cast::source(b.palm[j]),bend[j]);
        auto scalePoint=[&](V a){return b.wrist[j]+(a-b.wrist[j])*scale0;};
        auto& finger=actor.fingers[j];finger={};finger.valid=finger.hasJoints=true;
        for(int k=0;k<21;++k)finger.joints[k]=scalePoint(Cast::game(joints[k]));
        finger.grasp.p=pinch(j);finger.tip=finger.joints[8];
        const auto contactStart=dest.vertices.size(),indexStart=dest.indices.size();
        touch[j].articulate(finger,j);
        if(touch[j].type!=PropContact::Free)for(int k=1;k<21;++k)
            joints[k]=Cast::source(b.wrist[j]+(finger.joints[k]-b.wrist[j])/scale0);
        const auto& pattern=*afedit::workwear[int(id)];
        const bool rolled=pattern.rolled();
        const auto& seam=cast.forearmSeam(role,j);
        const double reach=std::min(1.,1.-pattern.roll+.135);
        const auto start=contactStart;
        cast.palmMesh(dest,j,joints,b.elbow[j],0.,role,rolled,!fine);
        for(size_t k=start;k<dest.vertices.size();++k){
            auto& v=dest.vertices[k];
            v.position=scalePoint(v.position);
            // Resident hands retain the skinned finger normals and match
            // their own painted complexion, including market shade.
            v.color=style(id).skin;v.rough=.57f;v.u=v.v=0.;
            v.surface=SurfaceGroup::Skin;
        }
        moveSkin[j]=touch[j].seat(dest,contactStart,indexStart);
        if(rolled&&dest.vertices.size()>start){
            if(seam.edge.empty())
                tool.rod(b.wrist[j],tailoring::between(b.wrist[j],b.elbow[j],reach),.032,{style(id).skin,.57f});
            else seam.extend(dest,uint32_t(start),b.wrist[j],b.elbow[j],s,reach,!fine);
        }
    }
    void lathe(V point,Basis basis,int count,std::initializer_list<std::array<double,2>> rings,Finish surface){
        for(auto h=rings.begin();h+1<rings.end();++h){
            const auto& l=*h;const auto& r=*(h+1);
            tool.cut(count,1,surface,[&](double u,double t){
                double w=l[0]+(r[0]-l[0])*t,z=l[1]+(r[1]-l[1])*t;
                return point+basis.world({w*std::cos(u*2*pi),w*std::sin(u*2*pi),z})*s;
            });
        }
    }
    void ceramic(){
        const V c=ceramicBase;
        const Finish clay{0xcc8656,.49f,0,ClothFinish::Glaze},glaze{0x223b79,.237f,.1f,ClothFinish::Glaze};
        const int n=fine?40:20;
        lathe(c,b.chest,n,{{.001,.0},{.048,.0},{.052,.009},{.049,.014},{.076,.038},{.084,.067},
                 {.083,.09},{.073,.113},{.057,.122},{.058,.135}},clay);
        lathe(c,b.chest,n,{{.058,.134},{.064,.135},{.064,.141},{.057,.142},{.051,.137},{.05,.112},{.066,.095},{.01,.065}},glaze);
        lathe(c,b.chest,n,{{.064,.138},{.065,.139},{.064,.141}},gold);
        for(int i=0;i<14;++i){
            double a=2*pi*i/14;
            auto ray=[&](double angle,double h,double r){return c+b.chest.world({r*std::sin(angle),r*std::cos(angle),h})*s;};
            tool.rod(ray(a,.118,.068),ray(a+.062,.10,.083),.002,glaze);
            tool.rod(ray(a+.062,.10,.083),ray(a+.15,.075,.085),.0022,glaze);
            tool.pad(ray(a+.126,.096,.084),b.chest,.0042,.0034,.007,glaze);
        }
    }
    void apple(){
        const V c=appleCentre;
        const auto skin=Finish{0xb52120,.32f};
        tool.cut(fine?30:16,fine?21:11,skin,[&](double u,double t){
            double a=2.*pi*u,phi=pi*(t-.5),x=std::cos(phi),z=std::sin(phi);
            double r=.053*x*(1.+.064*z+.027*std::sin(5*a)*std::abs(z));
            return c+b.chest.world({r*std::cos(a),r*std::sin(a),.052*z-.011*std::pow(z,7)})*s;
        });
        tool.rod(c+up*.039,c+up*.064-rightward*.009,.0024,wood);
        tool.pad(c+up*.056+rightward*.011,b.chest,.022,.008,.005,{0x617e41},1.2);
    }
    void post(){
        const Basis f=paper.r;
        const V letter=paper.p;
        tool.pad(letter,f,.095,.002,.065,{0xe8c797},.17,16);
        for(double side:{1.,-1.})tool.rod(letter+f.world({side*.089,.0024,.052})*s,letter+f.y*.004-f.z*.013,.0018,{0x9a683d});
        tool.pad(letter+f.y*.004-f.z*.012,f,.018,.006,.017,{0xb12521,.34f},.89,14);
        tool.pad(letter+f.y*.010-f.z*.012,f,.009,.003,.009,gold,.54,8);
    }
    void herbs(){
        const V bottle=bottleBase;
        lathe(bottle,b.chest,16,{{.013,.009},{.014,-.015},{.031,-.031},{.037,-.046},{.033,-.069},
              {.022,-.076},{.003,-.077}},Finish{0x8bdac2,.29f,.16f,ClothFinish::Glaze});
        lathe(bottle,b.chest,16,{{.011,.024},{.013,.024},{.013,.012},{.017,.008}},wood);
        lathe(bottle,b.chest,16,{{.016,.009},{.017,.003}},gold);
        tool.pad(bottle+front*.032-up*.049,b.chest,.011,.005,.013,pale,.51);
        V start=bouquet;
        for(int j=-1;j<=1;++j){
            V end=start+up*(.213-.038*std::abs(j))+rightward*(.042*j);
            tool.rod(start-up*.039,end,.0021,{0x618148});
            for(int k=0;k<8;++k){
                double u=2.399*k;
                V q=end-up*(k*.0081)+rightward*(.008*std::sin(u))+front*(.009*std::cos(u));
                tool.pad(q,b.chest,.007,.006,.009,{k%2?0xb49cd2u:0x805999u});
                if(k%3==1)tool.pad(q-up*.077,b.chest,.016,.004,.01,{0x5b844a});
            }
        }
    }
    void optics(){
        const V tube=telescope;
        lathe(tube,aim,20,{{.012,-.111},{.023,-.108},{.021,-.097},{.021,-.041},
            {.026,-.036},{.028,.036},{.034,.041},{.036,.12},{.001,.12}},bronze);
        for(double z:{-.106,-.039,.037,.115}){
            double r=z<-.09?.024:z<0?.029:.038;
            lathe(tube,aim,20,{{r,z-.006},{r+.001,z+.004}},gold);
        }
        lathe(tube,aim,20,{{.033,.121},{.02,.126},{.0001,.127}},{0x24465e,.26f,.48f});
    }
    void forge(){
        const V handle=unit(headOfHammer-hammerGrip);
        tool.rod(headOfHammer-handle*.341,headOfHammer,.015,wood);
        tool.pad(headOfHammer,bench,.042,.042,.076,black,.27,12);
        tool.pad(headOfHammer-Z*(.068*s),bench,.044,.041,.011,silver,.32);
        tool.rod(stock-Z*.828,stock-Z*.064,.139,wood);
        tool.pad(stock,bench,.128,.097,.084,black,.53);
        tool.pad(stock+Z*(.09*s),bench,.214,.107,.026,silver,.29);
        tool.pad(stock+Z*(.125*s),bench,.126,.031,.008,{0xde6b26,.35f,.44f},.42);
        auto hinge=stock-bench.x*.141-bench.y*.051+Z*(.144*s);
        for(int k:{-1,1}){
            V start=tongsGrip+unit(tongsGrip-hinge)*.063+Z*(k*tongSpread);
            V q=stock+Z*(.125*s)-bench.x*.073-bench.y*(k*.031);
            tool.rod(start,hinge,tongRadius,black);tool.rod(hinge,q,.005,black);
        }
        tool.pad(hinge,bench,.012,.012,.009,bronze);
        if(pulse<.056){
            double t=1.-smooth(pulse/.056);
            for(int j=0;j<8;++j){
                double a=j*2.399;
                V dir=unit(V{std::cos(a),std::sin(a),.18+.14*j});
                V q=stock+Z*(.133*s)+dir*(.027+.064*(1.-t));
                tool.rod(q,q+dir*(.012*t),.00095,{0xffd464,.046f});
            }
        }
    }
    void instrument(){
        const V body=lute.p;
        const Basis base=lute.r;
        auto B=[&](double x,double y,double z){return body+base.world({x,y,z});};
        auto shell=[&](double a,double h,double air){
            double f=.94-.206*std::sin(a)+.102*std::cos(2.*a);
            return B(std::cos(a)*(.148*f+air),h,.182*std::sin(a));
        };
        int n=fine?48:24;
        tool.cut(n,11,{0x71341f,.54f,0,ClothFinish::Timber},[&](double u,double v){
            V plate=shell(u*2*pi,.041,0.);
            return tailoring::between(body-base.y*.079,plate,std::sin(v*pi*.5))+base.y*(.015*std::sin(v*2*pi));
        });
        tool.cut(n,8,{0xc5924d,.58f,0,ClothFinish::Timber},[&](double u,double v){
            double q=2*pi*u;V edge=shell(q,.066,0.);
            return tailoring::between(B(0,.072,0),edge,.0005+.9995*v);
        });
        tool.cut(n,4,wood,[&](double u,double v){return shell(u*2*pi,.039+.028*v,.001);});
        for(int j=0;j<n;++j)tool.rod(shell(2*pi*j/n,.067,0.),shell(2*pi*(j+1)/n,.067,0.),.0026,gold);
        tool.pad(B(0,.074,.034),base,.04,.005,.04,dark,1.,14);
        const double reach0=luteReach;
        tool.pad(B(0,.036,.5*reach0+.102),base,.027,.019,.5*reach0-.013,wood,.22);
        tool.pad(B(0,.045,reach0+.126),base,.043,.026,.055,bronze,.45);
        tool.pad(B(0,.076,-.076),base,.058,.01,.013,dark,.27);
        for(int j=-2;j<=2;++j)tool.rod(B(.0105*j,.085,-.074),B(.0075*j,.079,reach0+.113),.00126,
            j%2?gold:Finish{0xeae2c4,.37f,.56f});
        for(int j=0;j<7;++j)tool.rod(B(-.029,.056,.194+j*.025),B(.029,.056,.194+j*.025),.0018,gold);
        for(double sign:{-1.,1.})for(int k=0;k<3;++k)
            tool.pad(B(sign*.042,.046,reach0+.092+k*.026),base,.013,.01,.008,gold,.48);
    }
    void command(){
        const auto h=swordGrip;
        const auto point=h+swordDir*.78;
        Weapon sword;sword.tool=Tool::Sword;sword.side=0;sword.state=Weapon::State::Sheathed;
        sword.center=h;sword.axis=unit(point-h);sword.across=rightward;
        Model prop;drawWeapon(prop,sword);
        auto& dest=tool.mesh;
        for(const auto& part:prop.w.parts)for(const auto& tri:part.tris){
            auto color=pigment(int(tri.tone));
            auto byte=[](double x){return uint32_t(std::sqrt(sat(x))*255.);};
            auto rgb=(byte(color.r)<<16)+(byte(color.g)<<8)+byte(color.b);
            V n=unit(cross(tri.b-tri.a,tri.c-tri.a));
            auto start=uint32_t(dest.vertices.size());
            for(V v:{tri.a,tri.b,tri.c})dest.add({h+(v-h)*swordScale,n,0,0,rgb,.38f,float(color.metal)});
            dest.tri(start,start+1,start+2);
        }
    }
    void dress(){
        auto& mesh=actor.parts[Fabric];
        Costume costume(mesh,b,id,time,fine);
        if(!working&&id==Local::Bard)costume.cut.soundboard=&lute;
        actor.wardrobe.panels.begin(int(id),time,actor.hairFrame.wind,actor.hairFrame.rain);
        costume.cut.motion=&actor.wardrobe.panels;costume.cut.list=seams;
        costume.cut.returnStride=returnStride;
        for(int j:{0,1})costume.cut.soleAdjustment[j]=soleAdjustment[j];
        costume.cut.planted=!working;costume.cut.groundZ=floorZ;
        costume.make(&actor.mantle,actor.hairFrame.wind,actor.hairFrame.rain,&face);
    }
    void props(Motion action){
        if(working && reaction && id==Local::Courier && action==Motion::Ready)post();
        if(!working)switch(id){
        case Local::Potter:ceramic();break;
        case Local::Courier:post();break;
        case Local::Herbalist:herbs();break;
        case Local::Scout:optics();break;
        case Local::Smith:forge();break;
        case Local::Orchard:apple();break;
        case Local::Warden:command();break;
        case Local::Bard:instrument();break;
        }
    }
    struct Parts { size_t hands=0,head=0,hair=0,tools=0; };
    void render(Motion action,V look,const portrait::State* settings,Parts* ranges=nullptr){
        actor.clear();actor.pose=b;
        auto& mesh=actor.parts[Fabric];
        dress();
        const auto palmStart=mesh.vertices.size(),palmIndex=mesh.indices.size();
        hands();
        if(seams)seams->push_back({tailoring::Cut::Hands,palmIndex,mesh.indices.size()});
        if(!working){
            if(id==Local::Scout)look=tailoring::between(look,eyepiece+b.skull.y*9.,observation);
            else if(id==Local::Smith)look=stock+Z*.133;
            else if(id==Local::Bard)look=pinch(1);
            else if(id==Local::Herbalist)look=pinch(0)-up*.046;
            else if(id==Local::Potter && pulse<.375)look=(palm(0)+palm(1))*.5+up*.058;
        }
        const auto headStart=mesh.vertices.size();
        const double strain=weather?.68*sat(length(weather->lean)):0.;
        const double distress=std::max(strain,reaction?std::max(reaction->pain(now),reaction->airborne?.53:0.):0.);
        face.apply(mesh,id,b,time,mood,look,observation,settings,fine,distress);
        const auto hairStart=mesh.vertices.size();
        coiffure(mesh,face,b,time,fine,settings,actor.hairFrame,id==Local::Courier?&actor.mantle:nullptr);
        const auto hairEnd=mesh.vertices.size();
        props(action);
        if(settings)finishResident(mesh,b,*settings,headStart,hairStart,hairEnd);
        if(ranges)*ranges={palmStart,headStart,hairStart,hairEnd};
    }
    void play(Motion action,V look,const portrait::State* settings=nullptr){
        act(action);
        render(action,look,settings);
    }
};
inline void perform(const Cast& cast,Person& person,const FaceBase& face,Local id,V foot,double yaw,
                    double stamp,double time,Motion move,V look,bool detailed,const portrait::State* controls=nullptr,
                    bool drapeOnly=false,const ResidentBody* reaction=nullptr,double now=0.,
                    const WindLoad* weather=nullptr){
    auto p=cast.clips.sample(move,std::fmod(stamp/cast.clips.duration(move),1.),foot,yaw,height(id),false);
    stature(p,id,yaw,time);
    Life life(cast,person,face,id,p,time,detailed,foot,yaw);
    life.reaction=reaction;life.now=now;life.weather=weather;
    if(weather)person.hairFrame.wind=weather->air;
    if(drapeOnly&&id==Local::Courier){
        life.act(move);
        person.mantle.advance(life.b,time,person.hairFrame.wind,person.hairFrame.rain);
        return;
    }
    life.play(move,look,controls);
}
} // namespace ain::people::town
