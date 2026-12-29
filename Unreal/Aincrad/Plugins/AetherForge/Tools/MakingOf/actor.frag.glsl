#version 300 es
precision highp float;
precision highp int;
in vec3 xyz,N,bind,C,shadowUV,bone;
in vec2 tex;
in float field,heat,ambient,fabric;
flat in int mat;
uniform vec3 eye,key,cam;
uniform int pass,layer;
uniform float t,light,world,mood,blink,fold,cycle;
uniform highp sampler2D depthMap;
out vec4 frag;
float ramp(float a,float b,float x){return smoothstep(0.,1.,(x-a)/(b-a));}
float lit(float nv){
 vec2 st=shadowUV.xy;
 if(any(lessThan(st,vec2(0)))||any(greaterThan(st,vec2(1))))return 1.;
 float occ=0.;vec2 u=vec2(.66,.47);
 float bias=mix(.00113,.00048,ramp(1.33,1.475,bind.z));
 for(int i=0;i<10;i++){
   u=mat2(-.737369,.67549,-.67549,-.737369)*u;
   vec2 dx=u*.00072*sqrt(float(i)+.1);
   occ+=smoothstep(bias,bias*2.2,shadowUV.z-texture(depthMap,st+dx).r);
 }
 return 1.-occ*.1*smoothstep(-.26,.41,nv);
}
float stripe(float u,float count){
 float x=u*count;float w=max(.0001,fwidth(x));
 return (1.-smoothstep(.12*w,1.21*w,abs(fract(x+.5)-.5)))*(1.-smoothstep(.27,.65,w));
}
float bell(float x){return exp(-x*x);}
float disk(vec2 x,float a){return 1.-smoothstep(a-fwidth(length(x)),a+fwidth(length(x))+.004,length(x));}
vec3 iris(vec2 off,vec3 base){
 float radius=length(off),angle=atan(off.y,off.x);
 float twist=angle+.024*sin(9.*angle+4.*radius)+.013*sin(15.*angle-7.*radius);
 float thread=sin(39.*twist+1.49*radius)+sin(23.*twist-4.*radius)+.49*sin(61.*twist);
 vec3 amber=mix(vec3(.235,.102,.075),vec3(.85,.436,.177),clamp(.47-.55*off.y+.077*thread,0.,1.));
 amber+=vec3(.25,.177,.071)*bell((radius-.568)*13.)*max(0.,.22-off.y);
 vec3 lagoon=mix(vec3(.039,.172,.248),vec3(.106,.829,.71),clamp(.43-.61*off.y+.076*thread,0.,1.));
 vec3 c=mix(amber,lagoon,ramp(28.52,28.87,t)-ramp(28.97,29.31,t));
 c=mix(c,vec3(.121,.061,.065),smoothstep(.825,1.,radius));
 c=mix(c,vec3(.055,.024,.05),disk(off,.416)*(t<26.?1.:ramp(27.88,28.08,t)));
 float progress=(t>26.2&&t<28.1)?ramp(27.39,27.871,t):1.;
 vec3 eyeWhite=vec3(.843,.817,.798)*(.996-.114*max(0.,off.y));
 c=mix(eyeWhite,c,1.-smoothstep(progress*.98,progress*1.04+.006,radius));
 float spark=disk(off-vec2(.336,.345),.172)+.81*disk(off-vec2(.56,.146),.049)+.65*disk(off-vec2(-.32,-.618),.064);
 c+=vec3(.981,.964,.976)*spark*(t<26.?1.:ramp(28.,28.31,t));
 c+=vec3(.14,.101,.06)*disk((off-vec2(.01,-.58))*vec2(1.,3.),.414);
 return c;
}
void main(){
 if(field<0.)discard;
 if(pass==1){frag=vec4(1.);return;}
 bool hair=mat==1||mat==2||mat==16;
 bool optics=mat>=4&&mat<=6;
 bool lash=mat==3||mat==21;
 bool skin=mat==0||mat==13||mat==15||mat==43;
 bool metal=mat==9||mat==24||mat==25||mat==36||mat==42||mat==48||mat==51;
 vec3 V=normalize(eye-xyz);
 vec3 n=normalize(N);
 if(dot(n,V)<-.044)n=-n;
 float nd=dot(n,key),nv=clamp(dot(n,V),0.,1.),edge=pow(1.-nv,3.);
 float shadow=lit(nd);
 float rim=pow(max(dot(n,normalize(-cam+vec3(.82,-.19,1.28))),0.),2.)*(.38+.62*edge);
 float gloss=max(dot(n,normalize(key+V)),0.);
 float lambert=clamp(.43+.545*nd+.17*n.z,0.,1.);
 float tone=.27*lambert+.57*ramp(.27,.37,lambert)+.16*ramp(.64,.73,lambert);
 float soft=pow(.51+.49*nd,.75);
 vec3 clay=vec3(.256,.255,.279)+vec3(.396,.379,.358)*soft+vec3(.13,.12,.126)*pow(gloss,24.);
 clay*=.7+.3*shadow;
 clay+=vec3(.274,.211,.141)*rim+vec3(.14,.15,.175)*edge;
 if(lash||optics)clay*=.65;
 if(hair)clay*=.83;
 if(layer==0)clay=clay*.89+vec3(.031,.04,.046);
 vec3 pigment=C;
 if(fabric>.5&&C.r>C.g*1.2)pigment*=vec3(1.12,.814,1.055);
 if(hair)pigment=pigment*vec3(.92,.879,1.02);
 if(skin)pigment=mix(pigment,pigment*vec3(1.06,1.113,1.14)+.028,.75);
 vec3 base=pigment*mix(vec3(.52,.47,.56),vec3(1.157,1.107,1.098),mix(tone,soft,skin?.81:.33));
 base*=mix(vec3(.6,.603,.69),vec3(1.),.05+.95*shadow);
 if(skin){
    base=mix(base,pigment*vec3(1.03,.99,1.0),.18+.14*max(0.,n.z));
    base*=1.-ambient*vec3(.19,.29,.30);
    float blush=bell((abs(bind.x)-.038)/.019)*bell((bind.z-1.494)/.014)*smoothstep(.049,.079,bind.y);
    base+=vec3(.085,-.013,.005)*blush+vec3(.037,.033,.021)*pow(gloss,31.);
 }
 if(lash)base*=.815;
 if(mat==0&&blink>.02&&bind.y>.068){
    float bx=(abs(bind.x)-.029)/.01481;
    float h=(bind.z-(1.517297+.00243*bx-.00121*(1.-bx*bx)))/.00059;
    float cover=ramp(.0,.64,blink)*(1.-ramp(.7,1.103,abs(bx)));
    float upper=1.517297+.00243*bx+.00702*max(0.,1.-bx*bx);
    float nearLid=(1.-ramp(.001,.00423,abs(bind.z-upper)));
    float under=ramp(1.503,1.5145,bind.z)*(1.-ramp(1.5145,1.516,bind.z));
    // Reuse the surrounding skin swatch on the moving fold. The baked
    // cavity at the open rim should not appear as a stationary second lid.
    float local=clamp(cover*(.76*nearLid+.68*under),0.,.89);
    vec3 smoothSkin=vec3(.974,.717,.579)*(.80+.20*soft);
    base=mix(base,smoothSkin,local);
    float closed=bell(h)*ramp(1.02,.72,abs(bx))*ramp(.8,.96,blink);
    base=mix(base,vec3(.092,.041,.043),closed);
 }
 if(hair){
    float band=bell((bind.z-1.599+bind.y*.084-.005*sin(89.*bind.x))/.013);
    base+=vec3(.159,.102,.079)*band*max(.3,nd)*(.61+pow(gloss,4.));
    base+=vec3(.094,.072,.055)*pow(max(0.,1.-abs(n.z-.36)),6.);
 }
 if(optics){
    vec2 eyeCoord=vec2(abs(bind.x)-.02906,bind.z-1.51842)/.00588;
    base=iris(eyeCoord,base)*mix(.705,1.03,ramp(.99,-.38,eyeCoord.y));
 }
 if(fabric>.5){
    float fibre=sin(bind.x*2410.+bind.y*823.+bind.z*2851.);
    base*=1.+.024*fibre*(1.-smoothstep(.00051,.0017,fwidth(bind.z)));
 }
 base+=vec3(1.,.814,.581)*pow(gloss,metal?44.:23.)*shadow*(metal?.525:hair?.089:skin?.037:.031);
 base+=vec3(1.,.721,.49)*rim*(skin?.194:.275)+vec3(.065,.095,.18)*edge;
 if(world>0.)base+=world*(vec3(.086,.117,.16)*(.35+.64*max(0.,n.z))+vec3(.06,.11,.19)*edge);
 base=mix(base,vec3(.058,.031,.044),.21*edge);
 float sweep=(light*2.24-.24)-xyz.z;
 vec3 c=mix(clay,base,ramp(-.032,.02,sweep));
 if(light>0.&&light<1.)c+=vec3(1.,.72,.29)*bell(sweep/.026);
 float f=ramp(30.56,30.98,t)-ramp(31.77,32.36,t);
 float r=ramp(31.73,32.48,t)*(1.-ramp(33.46,34.39,t+xyz.z*.62-.595));
 c=mix(c,vec3(.056,.058,.074)+.097*base+vec3(.86,.80,.693)*pow(edge,.76),f);
 c=mix(c,bone*(.66+.43*lambert)*(.69+.31*shadow)+vec3(.06,.09,.11)*edge,r);
 if(t>33.25&&t<34.96)c+=vec3(.831,.672,.334)*bell((t+xyz.z*.62-34.57)*38.);
 float grid=max(stripe(tex.x,hair?4.:18.),stripe(tex.y,hair?8.:26.));
 vec3 honey=vec3(1.,.656,.263);
 if(heat>.0){
    c=mix(c,honey*(.22+.64*soft)+.16,heat*.47);
    c+=vec3(1.,.83,.485)*grid*heat*.66+pow(heat,4.)*vec3(.85,.46,.103)*.59;
 }
 if((mat==24||mat==25)&&t>24.5)c+=vec3(1.,.724,.31)*bell(field/.051);
 if(layer==0&&field<.073)c+=vec3(.615,.38,.14)*bell(field/.044);
 if(pass==3){frag=vec4(vec3(.176,.168,.182)+rim*.065,1.);return;}
 if(pass==2){
   float amount=(.21+.17*world)*exp(-1.46*max(0.,xyz.z));
   frag=vec4(c*vec3(.72,.86,1.),amount);return;
 }
 frag=vec4(c,1.);
}
