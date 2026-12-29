#version 300 es
precision highp float;
layout(location=0) in vec3 p;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 color;
layout(location=3) in vec2 uv;
layout(location=4) in vec3 growth;
layout(location=5) in uvec4 pins;
layout(location=6) in vec4 weights;
layout(location=7) in vec4 mask;
layout(location=8) in vec3 expression;
uniform float t,shoot,fold,windFrame,mood,blink,run,motion,cycle,drop,sway,turn,lean;
uniform vec4 armL,armR,legL,legR;
uniform mat3 view,lightView;
uniform vec3 look,lampFocus;
uniform vec4 lens;
uniform vec2 pivot;
uniform highp sampler2D simulation;
uniform int pass,layer;
out vec3 xyz,N,bind,C,shadowUV,bone;
out vec2 tex;
out float field,heat,ambient,fabric;
flat out int mat;
const float PI=3.14159265359;
float ramp(float a,float b,float x){return smoothstep(0.,1.,(x-a)/(b-a));}
mat2 rot(float a){return mat2(cos(a),sin(a),-sin(a),cos(a));}
vec3 gust(uint k){
 int j=int(windFrame);
 return mix(texelFetch(simulation,ivec2(int(k),j),0).xyz,texelFetch(simulation,ivec2(int(k),min(j+1,120)),0).xyz,fract(windFrame));
}
// Analytical corneal seat in the same rest coordinates as PortraitProfile.
// The sphere never follows the eyelids. Only skin and lash roots move.
float corneaAt(float dx,float height){
 float r2=dx*dx+(height-1.519357)*(height-1.519357);
 float h=.07183+sqrt(max(0.,.01575*.01575-r2));
 if(r2<.005873*.005873){
    float irisR=.005873,rc=irisR*1.356;
    float a=sqrt(rc*rc-r2)-sqrt(rc*rc-irisR*irisR);
    float b=sqrt(.01575*.01575-r2)-sqrt(.01575*.01575-irisR*irisR);
    h+=(a-b)*ramp(irisR,irisR-.000617,sqrt(r2));
 }
 return h;
}
void main(){
 vec3 q=p,n=normal;mat=int(color.a*255.+.5);
 float x=abs(p.x),d=sign(p.x),z=p.z;
 bool cap=mask.w>.5;
 bool shawl=(mat==8||mat==9||mat==11||mat==18||mat==24||mat==25)&&!cap;
 bool coat=mat==46||mat==50||mat==51;
 bool skirt=mat==33||mat==47||mat==48||mat==49;
 bool cloth=skirt||coat||shawl||mat==31||mat==32;
 bool optics=mat==4||mat==5||mat==6;
 float side=step(0.,p.x);
 float arm=mask.y,leg=mask.z;
 bind=p;field=20.;heat=0.;fabric=cloth?1.:0.;ambient=mask.x;
 tex=uv;C=color.rgb;

 if(layer==0){
   // Build from section rings and grow the limbs outwards.
   float arrival=3.48+clamp((z-.861)/.54,0.,1.)*1.94;
   if(z>1.402)arrival=7.62+clamp((z-1.402)/.221,0.,1.)*1.07;
   if(z<.859)arrival=6.47+(.859-z)*1.292;
   if(z>1.16&&z<1.397&&x>.119)
      arrival=mix(arrival,5.42+.98*(x-.119)/.69,ramp(.121,.174,x));
   if(mat==3||mat==21||optics||mat==14||mat==13||mat==15)arrival=8.54+min(.23,x*4.4);
   field=t-arrival;
   if(t>8.86)field=(8.93+z*1.30)-t;
 }else{
   if(t>=2.34&&t<11.11)field=t-(8.93+z*1.30);
   if(cap&&t>=2.34){
      float root=ramp(1.67,1.348,z);
      float spread=clamp(.13+.79*root+.1*abs(sin(uv.x*3.14)) +p.x*.83,0.,1.);
      field=t-11.51-2.31*spread;
      heat=1.-ramp(0.,.57,field);
      q+=growth*((shoot-1.)/.28);
      heat=max(heat,.69*ramp(16.75,16.96,t)*(1.-ramp(18.63,19.01,t))*ramp(.001,.022,length(growth)));
   }
   if((coat||shawl)&&t>=2.34){
      float arrival=14.81+clamp((1.45-z)*.38+.1*x,0.,.38);
      field=t-arrival;
      float wrap=ramp(15.13,16.71,t-.24*ramp(1.36,.65,z));
      // Unroll the pattern about the centre back edge, then fit it.
      vec3 flatPoint=vec3(p.x*(coat?2.17:3.33),coat?-.418:-.37,p.z+.07);
      q=mix(flatPoint,q,wrap);n=normalize(mix(vec3(0,1,0),n,wrap));
      heat=max(heat,.95*(1.-ramp(16.53,17.12,t)));
   }
   if(coat){
      q.z-=fold*ramp(1.13,.672,z);
      heat=max(heat,.77*ramp(18.51,18.78,t)*(1.-ramp(20.57,21.11,t)));
   }
   if(windFrame>0.&&dot(abs(weights),vec4(1.))>0.){
     vec3 f=(gust(pins.x)*weights.x+gust(pins.y)*weights.y+gust(pins.z)*weights.z+gust(pins.w)*weights.w)/32000.;
     q+=f*mix(.65,.31,motion);
   }
   if(t>20.&&mat!=43)q+=expression*mood;
   if(blink>0.&&!optics&&z>1.501&&z<1.532&&x>.009&&x<.053&&p.y>.061){
     float dx=x-.029,B=clamp(dx/.014796,-1.,1.),u=.5+.5*B;
     float arch=max(.0001,1.-B*B);
     float line=1.519237-.00437+.00486*u;
     float upper=line+.00702*pow(arch,.93)*(1.2-.40*u);
     float lower=line-.00308*pow(arch,.892)*(.85+.30*u);
     float contact=line-.00121*arch;
     float top=mix(upper,contact,blink),bottom=mix(lower,contact,blink);
     if(mat==0){
        float oldEdge=max(z-upper,lower-z);
        float newEdge=max(z-top,bottom-z);
        float feather=1.-ramp(.014,.0162,abs(dx));
        float area=feather*(1.-ramp(.0029,.0065,oldEdge));
        float roundness=.00102*exp(-pow(abs((newEdge-.00082)/.00217),2.));
        float surface=corneaAt(dx,z)+.00075+roundness;
        float cover=ramp(-.00051,.00032,newEdge);
        cover=max(cover,ramp(.869,.984,blink));
        float amount=ramp(-.00016,.00061,newEdge-oldEdge);
        q.y=mix(q.y,max(q.y,surface),area*cover*amount);
        vec3 sphere=vec3(d*dx,max(.0045,q.y-.07183),z-1.519357);
        n=normalize(mix(n,normalize(sphere),area*cover*amount*.767));
     }
     if(mat==3||mat==15||mat==21){
        bool up=mat==3||(mat==21&&z>line);
        float before=up?upper:lower,after=up?top:bottom;
        float lock=1.-ramp(.0146,.0179,abs(dx));
        float travel=after-before;
        // Retain the section of the wet line and let upper lashes
        // turn down slightly as their roots roll over the cornea.
        float spread=mat==21?.57:1.;
        q.z+=lock*travel*spread;
        q.y+=lock*(corneaAt(dx,after)-corneaAt(dx,before)+.00101*blink);
        if(mat==21)q.z+=lock*blink*(up?-.0018:.00036);
     }
   }
 }
 if(shawl||coat){
    float shoulderFold=ramp(.104,.238,x)*ramp(.962,1.233,p.z)*ramp(7.9,9.25,t);
    float angle=-d*.60*shoulderFold;
    vec2 seam=vec2(d*.13,1.304);
    q.xz=seam+rot(angle)*(q.xz-seam);n.xz=rot(angle)*n.xz;
    q.y-=shoulderFold*.0029;
 }
 float emphasis=field>=0.?1.-ramp(.014,.132,field):0.;
 heat=max(heat,emphasis);
 if(layer==1&&t>2.34&&t<26.29&&shawl){
    float needle=24.78+1.192*clamp((.228-p.x)/.456,0.,1.)+.093*tex.x;
    if(mat==24||mat==25){
       field=min(field,t-needle);
       heat=max(heat,1.-ramp(.0,.156,field));
    }else if(t>24.52)heat=max(heat,.41*(1.-ramp(.0,.197,abs(t-needle))));
 }
 // One two-link solution drives the visible meshes and the diagnostic colours.
 vec4 armPose=mix(armL,armR,side),legPose=mix(legL,legR,side);
 vec3 upper=vec3(.151*d,-.014,1.303);
 vec3 hip=vec3(.082*d,.019,.85849);
 float elbow=ramp(.343,.446,x),knee=1.-ramp(.387,.508,z),shoe=1.-ramp(.063,.165,z);
 if(arm>.0&&armPose.x>0.){
    // Pronation and a smooth curl along the phalanges. The terminal
    // action is stronger on the outside fingers and at a running pace.
    if(x>.627){
       float rate=ramp(7.90,9.39,t);
       float localY=q.y+.016;
       float r=max(0.,x-.713);
       float u=clamp((.012-q.y)/.074,0.,1.);
       float k=(9.6+7.8*u+15.*run+6.6*motion)*rate;
       if(k>.001&&r>0.){
          float a=k*r;
          float rz=q.z-1.301;
          q.x=d*(.713+sin(a)*(1./k+rz));
          q.z=1.301+(cos(a)-1.)/k+cos(a)*rz;
          n.xz=rot(-a*d)*n.xz;
          q.y-=localY*.153*rate*min(r/.068,1.);
       }
       float roll=(-.61+.249*sin(cycle-1.445)*motion)*rate*ramp(.596,.725,x);
       q.yz=vec2(-.016,1.301)+rot(roll)*(q.yz-vec2(-.016,1.301));
       n.yz=rot(roll)*n.yz;
    }
    float lag=armPose.w*ramp(.625,.711,x);
    vec2 wrist=vec2(d*.646,-.016);
    q.xy=wrist+rot(lag*d)*(q.xy-wrist);n.xy=rot(lag*d)*n.xy;
    vec3 a=q-upper;
    mat2 down=rot(-d*armPose.x);
    a.xz=down*a.xz;
    vec3 bend=vec3(.252*d,0.,0.);
    bend.xz=down*bend.xz;
    a.yz=bend.yz+rot(armPose.z*elbow)*(a.yz-bend.yz);
    a.yz=rot(armPose.y)*a.yz;
    q=mix(q,a+upper,arm);
    n.xz=rot(-d*armPose.x*arm)*n.xz;
    n.yz=rot((armPose.y+armPose.z*elbow)*arm)*n.yz;
 }
 if(motion>0.&&leg>0.){
    vec3 local=q-hip;
    vec2 b=vec2(0,-.40853),c=vec2(0,-.78442);
    float a=legPose.x,bb=legPose.y,cc=legPose.z;
    vec2 upperLeg=rot(a)*local.yz;
    vec2 lowerLeg=rot(a)*b+rot(bb)*(local.yz-b);
    vec2 foot=rot(a)*b+rot(bb)*(c-b)+rot(cc)*(local.yz-c);
    vec2 posed=mix(mix(upperLeg,lowerLeg,knee),foot,shoe);
    q.yz=mix(q.yz,hip.yz+posed,leg);
    n.yz=rot(mix(mix(a,bb,knee),cc,shoe)*leg)*n.yz;
 }
 if(motion>0.){
    float wave=sin(cycle-1.1);
    float torso=ramp(.88,1.285,z);
    float head=ramp(1.374,1.50,z);
    if(arm>0.)torso=max(torso,arm);
    if(skirt||coat){
        float bottom=ramp(1.027,.59,z);
        float pickup=max(0.,sin(legPose.x))*ramp(-.07,.094,p.y);
        float leak=cos(cycle*2.+3.*z);
        float draw=motion*bottom;
        if(skirt){
           q.y+=draw*(.045*wave*d+.168*pickup+.029*run*leak);
           q.z+=draw*(.020+.069*pickup+.012*leak);
           q.x*=1.+.085*draw;
        }else{
           // The yoke holds the top. Bending lags down the free edge.
           float u=clamp((1.24-z)/.593,0.,1.);
           float freeEnd=u*u*motion;
           float delay=cycle-3.43*u+2.72*p.x;
           float billow=.092+.159*run+.042*sin(delay)+.035*cos(2.*cycle-5.6*u);
           q.y+=.021*sin(3.14*u)*motion-freeEnd*billow;
           q.z+=freeEnd*(.042+.087*run+.026*sin(delay-.641));
           q.x+=freeEnd*.042*sin(delay);
           n.yz=rot(.38*freeEnd*sin(delay-.1))*n.yz;
        }
    }
    float knead=turn*(torso*.97-.45*head)-.054*motion*head;
    q.xy=rot(knead)*q.xy;n.xy=rot(knead)*n.xy;
    float tilt=-lean*torso*(1.-head*.42);
    vec2 neck=vec2(0,1.39);
    q.yz=vec2(0,.919)+rot(-lean*torso)*(q.yz-vec2(0,.919));
    q.yz=neck+rot(lean*head*.60)*(q.yz-neck);
    n.yz=rot(tilt)*n.yz;
    q.z-=drop;q.x+=sway*(.52+.48*torso);
    if(cap){
       float away=ramp(.02,.104,-p.y)*ramp(1.626,1.38,z)*motion;
       q.x+=.057*away*sin(cycle-4.*z);
       q.y-=away*(.038+.068*run+.031*sin(2.*cycle-6.*z));
       q.z+=away*(.02+.026*run+.032*sin(2.*cycle-6.*z));
    }
 }
 float turnHead=ramp(1.368,1.46,p.z)*(ramp(29.,30.4,t)*sin(t*1.31)*.048);
 q.xy=rot(turnHead)*q.xy;n.xy=rot(turnHead)*n.xy;
 bone=mix(mix(vec3(.985,.29,.07),vec3(.72,.83,.08),ramp(.9,1.21,z)),vec3(.07,.58,.92),ramp(1.235,1.50,z));
 bone=mix(bone,mix(vec3(.51,.19,.995),vec3(.98,.21,.58),elbow),arm);
 bone=mix(bone,mix(mix(vec3(.166,.16,.85),vec3(.957,.243,.14),knee),vec3(1.,.67,.061),shoe),leg);
 if(cap)bone=mix(vec3(.03,.63,.92),vec3(.02,.92,.66),ramp(.015,.13,-p.y));
 if(coat||skirt)bone=mix(bone,vec3(.33,.085,.89),ramp(.976,.592,p.z));
 N=n;xyz=q;
 vec3 shadow=lightView*(q-lampFocus);
 shadow*=vec3(lens.z,lens.z,-.69);
 shadowUV=shadow*.5+.5;
 if(pass==1){gl_Position=vec4(shadow,1.);return;}
 if(pass==2)q.z=-q.z;
 vec3 v=view*(q-look);
 float w=max(.04,1.-v.z/(lens.y*lens.x));
 gl_Position=vec4(v.xy*vec2(1.125,2.)/lens.x+pivot*w,-v.z*min(.58,.81/lens.x),w);
}
