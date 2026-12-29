// Recover the circular columns of the bind mesh. One 32-sample atlas per
// lock is shared by its tapered fibres. Nothing is allocated on a tick.
function packFilaments(g,buf,n) {
 const bytes=new Uint8Array(buf,24,52*n),coords=new Float32Array(buf,24,13*n),words=new Uint16Array(buf,24,26*n);
 const columns=[], hairs=[], pins=new DataView(buf,24,52*n);
 const tagged=i=>i<n&&(bytes[52*i+34]&1)&&bytes[52*i+27]===3&&words[26*i+25]>=4096;
 const along=i=>words[26*i+25]&4095;
 for(let first=0;first<n;){
    if(!tagged(first)||along(first)!==0){++first;continue}
    let cols=1;while(first+cols<n&&tagged(first+cols)&&!along(first+cols)&&cols<=80)++cols;
    if(cols<6||cols>80){++first;continue}
    let rows=1,at=first+cols;
    while(tagged(at)&&rows<512&&along(at)>along(at-cols)){
       ++rows;if(along(at)===4095)break;
       at+=cols;
    }
    if(rows<5||at+cols+2>n||along(at)!==4095){++first;continue}
    const mode=words[26*first+25]>>12, count=words[26*first+24]>>8;
    const curve=columns.length/512;
    const owner=words[26*first+18];
    const lanes=Math.min(mode===1?19:mode===2?44:35,Math.max(2,Math.round(count*.54)));
    if(count<=4||mode===5){first+=rows*cols+2;continue}
    const cos=[],sin=[];
    for(let k=0;k<cols;k++){cos.push(2*Math.cos(Math.PI*2*k/cols)/cols);sin.push(2*Math.sin(Math.PI*2*k/cols)/cols)}
    for(let j=0;j<32;j++){
       const r=(rows-1)*j/31, lo=Math.min(rows-2,Math.floor(r)), a=first+lo*cols;
       const w=r-lo;
       let x=0,y=0,z=0,u=0,v=0,h=0,l=0,m=0,o=0;
       for(let k=0;k<cols;k++){
          const i=(a+k)*13,p=i+cols*13;
          let X=coords[i]+w*(coords[p]-coords[i]);
          let Y=coords[i+1]+w*(coords[p+1]-coords[i+1]);
          let Z=coords[i+2]+w*(coords[p+2]-coords[i+2]);
          x+=X;y+=Y;z+=Z;u+=cos[k]*X;v+=cos[k]*Y;h+=cos[k]*Z;l+=sin[k]*X;m+=sin[k]*Y;o+=sin[k]*Z;
       }
       const idx=52*(a+(curve*7)%cols)+24;
       const t=owner?(1-w)*pins.getFloat32(52*a+38,true)+w*pins.getFloat32(52*(a+cols)+38,true):j/31;
       columns.push(x/cols,y/cols,z/cols,t,u,v,h,owner,l,m,o,mode,
                    bytes[idx]/255,bytes[idx+1]/255,bytes[idx+2]/255,0.);
    }
    for(let j=0;j<lanes;j++)hairs.push(curve,j*.61803398875+curve*.113,lanes,count);
    first+=rows*cols+2;
 }
 if(!hairs.length)return null;
 const upload=(samples,width)=>{
   const height=Math.ceil(samples.length/(width*4));
   const tex=g.createTexture(),data=new Float32Array(width*height*4);
   data.set(samples);g.bindTexture(g.TEXTURE_2D,tex);
   g.texImage2D(g.TEXTURE_2D,0,g.RGBA32F,width,height,0,g.RGBA,g.FLOAT,data);
   for(const k of [g.TEXTURE_MIN_FILTER,g.TEXTURE_MAG_FILTER])g.texParameteri(g.TEXTURE_2D,k,g.NEAREST);
   return tex
 };
 return {count:hairs.length/4,locks:upload(columns,128),lanes:upload(hairs,256)};
}

// Visible strands sample the same per-knot NeDO transforms as the solid hair.
const fineVs=`#version 300 es
precision highp float;
precision highp int;
uniform highp sampler2D pathMap, fibers, guidePose;
uniform mat3 basis;
uniform vec2 lens,extent;
uniform vec3 focus,view,key;
uniform vec4 dye;
uniform float eyeLine;
uniform vec4 pivotAngle;
uniform bool hasGuides,elastic;
out vec4 tone;

vec3 turn(vec4 q,vec3 v) {
 vec3 h=2.*cross(q.xyz,v);
 return v+h*q.w+cross(q.xyz,h);
}
vec3 place(vec3 p,int id,float arc) {
 if(hasGuides && elastic && id>=0) {
    float u=clamp(arc,0.,1.)*8.;
    int j=min(7,int(u));float t=u-float(j);
    ivec2 tap=ivec2(2*j,id);
    vec4 a=texelFetch(guidePose,tap,0),b=texelFetch(guidePose,tap+ivec2(2,0),0);
    vec3 d=texelFetch(guidePose,tap+ivec2(1,0),0).xyz,e=texelFetch(guidePose,tap+ivec2(3,0),0).xyz;
    p=mix(turn(a,p)+d,turn(b,p)+e,t);
 }
 if(hasGuides){
    float c=cos(pivotAngle.w),s=sin(pivotAngle.w);
    p.xy=pivotAngle.xy+mat2(c,s,-s,c)*(p.xy-pivotAngle.xy);
 }
 return p;
}
float r0(float x){return fract(sin(x*3.71+1.11)*7141.9);}
vec3 strand(vec4 f,int k,out vec3 rgb,out vec3 lateral) {
 ivec2 b=ivec2(4*clamp(k,0,31),int(f.x));
 vec4 p=texelFetch(pathMap,b,0),u=texelFetch(pathMap,b+ivec2(1,0),0),v=texelFetch(pathMap,b+ivec2(2,0),0);
 rgb=texelFetch(pathMap,b+ivec2(3,0),0).rgb;
 float t=clamp(float(k)/31.,0.,1.);
 float x=f.y*6.283185307;
 float wave=sin(6.2*t+x);
 float l=r0(f.y+.86);
 float h=sin(3.1*x+4.*t);
 float phase=x+(.082+.275*l)*wave+.19*t*h;
 lateral=u.xyz*cos(phase)+v.xyz*sin(phase);
 // Keep the extra strokes in the contact envelope near the face and
 // neck. Upper and outward-facing layers have a little more separation.
 float open=smoothstep(eyeLine-.092,eyeLine+.011,p.z)*
            (1.-smoothstep(.038,.084,p.y)*(1.-smoothstep(eyeLine+.018,eyeLine+.061,p.z)));
 float alpha=mix(.88+.105*l,1.02+.28*l+.062*h,open)*(.46+.54*smoothstep(.0,.22,t));
 vec3 offset=lateral*alpha;
 return place(p.xyz+offset,int(u.w)-1,p.w);
}
void main(){
 int k=gl_VertexID/2;
 vec4 f=texelFetch(fibers,ivec2(gl_InstanceID%256,gl_InstanceID/256),0);
 vec3 base,radial,skipA,skipB;
 vec3 p=strand(f,k,base,radial);
 vec3 a=strand(f,k-1,skipA,skipB),b=strand(f,k+1,skipA,skipB);
 vec3 T=normalize(b-a+vec3(.0000001));
 vec3 F=normalize(cross(T,view)+vec3(.0000001));
 float t=float(k)/31.,seed=r0(f.y);
 float tip=1.-smoothstep(.53+.35*seed,1.,t);
 float radius=(.000055+.000093*seed)*(.19+.81*tip);
 float px=2./(lens.y*extent.y);
 float width=max(px*.54,radius);
 float alpha=clamp(radius/(px*.45),.17,.94)*(.82+.17*tip);
 vec3 q=basis*(p+F*((gl_VertexID%2==0?-1.:1.)*width)-focus);
 gl_Position=vec4(q.xy*lens,-q.z*.62,1.);
 float angle=dot(T,normalize(view+key))-.12+.17*seed;
 float sheen=exp(-angle*angle*54.);
 float scale=.63+.64*r0(f.y+4.);
 vec3 color=mix(base,pow(dye.rgb,vec3(.454545)),dye.a)*scale;
 tone=vec4(clamp(color+(vec3(1.)-color)*.265*sheen,0.,1.),alpha*smoothstep(1.5,2.5,lens.y));
}
`;
import {lookGLSL,setAppearance} from './appearance.js';
// Live orthographic comparison. Both views use the same camera, exposure,
// directional light and unit conversion. No photographs are projected.
// Temporary preview during an edit only. The final geometry, exported
// recipe and review shots always use the native evaluated surface.
const previewGLSL=`
uniform vec4 brush;
vec3 previewPoint(vec3 p){
 if(all(equal(brush.xyz,vec3(0))))return p;
 float x=abs(p.x),z=p.z-brush.w;
 if((brush.x!=0.||brush.y!=0.)&&x>.046){
   vec2 local=vec2(p.y+.003,z+.019);
   float f=smoothstep(.046,.059,x)*(1.-smoothstep(.77,1.31,length(local/vec2(.026,.037))));
   p.yz+=local*(brush.x*f);
   p.x+=sign(p.x)*f*(brush.y*max(0.,x-.060)+.002*brush.x);
 }
 if(brush.z!=0.&&p.y>.045&&z>.006&&z<.037){
   float dx=(x-.036)/.0186;
   float mask=smoothstep(.006,.014,z)*(1.-smoothstep(.024,.037,z));
   p.z+=brush.z*exp(-dx*dx)*mask*.001;
 }
 return p;
}`;
const vs=`#version 300 es
precision highp float;
layout(location=0) in vec3 p;
layout(location=1) in vec3 n;
layout(location=2) in vec4 ink;
layout(location=3) in vec3 expression;
layout(location=4) in uvec4 pins;
layout(location=5) in vec4 blend;
layout(location=6) in float blocked;
layout(location=7) in float layer;
layout(location=8) in vec3 sculptMove;
layout(location=9) in vec3 sculptNormal;
layout(location=10) in float sculptWeight;
layout(location=11) in vec2 rootLayer;
uniform vec4 follicleInk;
out float browCoverage;
out float affect;
uniform mat3 basis;
uniform mat3 lights;
${previewGLSL}
uniform vec3 focus;
uniform vec2 lens;
uniform float moment,mood;
uniform bool casting,underCape;
uniform highp sampler2D motion;
out vec3 world,normal,albedo,projected,bind;
out vec4 fiberArc,fiberAxis;
flat out int kind;
out float moved,cavity;
flat out float woven;
flat out int garment;
uniform highp sampler2D guidePose;
uniform vec4 pivotAngle;
uniform bool hasGuides,elastic;
vec3 spin(vec4 q,vec3 x){
 vec3 w=2.*cross(q.xyz,x);
 return x+w*q.w+cross(q.xyz,w);
}
void groomVertex(int flags,inout vec3 at,inout vec3 dir,inout vec3 strand){
 if(!hasGuides)return;
 bool lock=(flags&1)!=0;
 if(lock && elastic && pins.x!=0u){
    // Each knot is a world-space affine transform (quaternion plus metres).
    // Interpolate transformed endpoints. Interpolating quaternions here
    // would diverge from the collision audit at fractional arc lengths.
    int row=int(pins.x)-1;
    float u=8.*uintBitsToFloat(pins.y|(pins.z<<16u));
    int j=min(7,int(u)); float f=clamp(u-float(j),0.,1.);
    ivec2 tap=ivec2(2*j,row);
    vec4 qa=texelFetch(guidePose,tap,0),qb=texelFetch(guidePose,tap+ivec2(2,0),0);
    vec3 a=texelFetch(guidePose,tap+ivec2(1,0),0).xyz,b=texelFetch(guidePose,tap+ivec2(3,0),0).xyz;
    at=mix(spin(qa,at)+a,spin(qb,at)+b,f);
    dir=normalize(mix(spin(qa,dir),spin(qb,dir),f));
    strand=mix(spin(qa,strand),spin(qb,strand),f);
 }
 float follow=lock?1.:(flags&2)==0?smoothstep(-.137,-.075,p.z-pivotAngle.z)*(1.-smoothstep(.088,.128,abs(p.x))):0.;
 float a=pivotAngle.w*follow;
 mat2 turn=mat2(cos(a),sin(a),-sin(a),cos(a));
 at.xy=pivotAngle.xy+turn*(at.xy-pivotAngle.xy);
 dir.xy=turn*dir.xy;strand.xy=turn*strand.xy;
}

vec3 offset(uint id){
 int a=int(moment);int b=min(a+1,120);
 return mix(texelFetch(motion,ivec2(int(id),a),0).xyz,texelFetch(motion,ivec2(int(id),b),0).xyz,fract(moment));
}
void main(){
 // Panel identity is independent of guide count and of material finish.
 int flags=int(layer+.5);
 if(underCape&&(flags&8)!=0){
   gl_Position=vec4(3.,3.,3.,1.);return;
 }
 bind=p;world=previewPoint(p)+expression*(mood*.000001)+sculptMove;affect=sculptWeight;
 moved=0.;cavity=blocked;woven=(flags&4)!=0?1.:0.;garment=flags;
 if((flags&1)==0 && moment>0. && dot(abs(blend),vec4(1.))>0.){
   world+=(offset(pins.x)*blend.x+offset(pins.y)*blend.y+offset(pins.z)*blend.z+offset(pins.w)*blend.w)/32000.;
   moved=1.;
 }
 vec3 T=vec3(0.,0.,1.);
 fiberArc=vec4(0.);fiberAxis=vec4(0.);
 bool silk=(flags&1)!=0 && int(ink.a*255.+.5)==3 && blend.w>=4096.;
 if(silk){
    vec2 uv=blend.xy/32760.;
    T=vec3(uv,1.-abs(uv.x)-abs(uv.y));
    if(T.z<0.)T.xy=(1.-abs(T.yx))*sign(uv);
    T=normalize(T);
    int section=int(blend.z)&65535;
    float angle=float(section&255)*(6.283185307/256.);
    fiberArc=vec4(cos(angle),sin(angle),float(section>>8),float(int(blend.w)&4095)/4095.);
 }
 vec3 posed=normalize(n+sculptNormal);groomVertex(flags,world,posed,T);
 if(silk)fiberAxis=vec4(T,floor(blend.w/4096.));
 bool head=lens.y>2.5;
 vec3 lightPos=lights*(world-(head?focus:vec3(0.,0.,.83)));
 float dens=head?min(6.5,lens.y*.635):.87;
 lightPos*=vec3(dens,dens,-.62);
 vec3 pt=basis*(world-focus);
 gl_Position=casting?vec4(lightPos,1.):vec4(pt.xy*lens,-pt.z*.62,1.);
 normal=posed;albedo=clamp(mix(ink.rgb,follicleInk.rgb,rootLayer.x),0.,1.);kind=int(ink.a*255.+.5);
 browCoverage=follicleInk.w>.5?rootLayer.y:-1.;
 projected=lightPos*.5+.5;
}`;
const fs=`#version 300 es
precision highp float;
precision highp int;
uniform bool gray;
uniform float portrait;
uniform vec3 view,key,fill,rim;
uniform highp sampler2D depthMap;
in vec3 world,normal,albedo,projected,bind;
in vec4 fiberArc,fiberAxis;
in float affect;
in float browCoverage;
uniform bool showInfluence;
flat in int kind;
in float moved,cavity;
flat in float woven;
flat in int garment;
uniform float inspectHip;
uniform sampler2D twill;
out vec4 outColor;
uniform float eyeLine;
${lookGLSL}
// Stable longitudinal fibres. The cross-section is periodic, so its
// seam stays closed as a lock twists or crosses the camera silhouette.
vec3 fiberLight(vec3 N,vec3 dye,vec3 lit,float visibility){
    vec3 T=normalize(fiberAxis.xyz);
    vec2 a=normalize(fiberArc.xy+vec2(.00001,0.));
    float t=fiberArc.w,size=fiberArc.z,group=fiberAxis.w;
    float angle=atan(a.y,a.x);
    float shift=sin(3.*angle+t*8.5)+.55*sin(7.*angle-t*5.);
    float phase=size*angle+shift+.4*sin(13.*angle+3.7*t);
    float bundle=cos(floor(.24*size+1.)*angle+.47*shift);
    float width=length(vec2(dot(dFdx(fiberArc.xy),vec2(-a.y,a.x)),dot(dFdy(fiberArc.xy),vec2(-a.y,a.x))))*size;
    float aa=1.-smoothstep(.7,4.,width);
    float singles=(cos(phase)+.38*sin(2.*phase+.6*shift))*aa;
    float pairs=cos(floor(size*.51)*angle+.64*shift)*(1.-smoothstep(2.,9.,width));
    float roots=smoothstep(.015,.23,t);
    float luster=clamp(1.+.19*singles+.14*pairs+.102*bundle,.48,1.52);
    float fly=step(4.5,group)*step(group,5.5);
    float stray=step(3.5,group)*step(group,5.5);
    float freedom=step(1.5,group)*step(group,5.5);
    // The terminal fringe becomes porous along the physical hair flow.
    float crack=cos(floor(.19*size+1.)*angle+.48*shift+.24*pairs);
    float broken=smoothstep(.36,.88,t)*freedom;
    float gaps=.82-.46*broken-.14*stray+.07*cos(angle*3.+2.*t);
    float silhouette=abs(dot(N,view));
    if((crack>gaps||silhouette<.19*roots) && t>.14 && fly<.5 && (broken>.08||stray>.5))discard;
    float raised=dot(N,view);
    vec3 H=normalize(key+view);
    float grazing=dot(H,T)+.058*dot(H,N)+.039*singles+.021*pairs;
    float R=exp(-grazing*grazing*128.);
    float inner=dot(H,T)-.13*dot(N,H)+.015*bundle;
    float TRT=exp(-inner*inner*55.);
    float K=clamp(.57+.43*dot(N,key),.04,1.);
    float n=dot(T,key);
    float fiberDiffuse=sqrt(max(.0,1.-n*n));
    vec3 soft=mix(lit,dye*(vec3(.25,.27,.32)+vec3(.93,.86,.82)*fiberDiffuse*(.26+.74*visibility)*K),.39);
    float through=smoothstep(.17,1.,-dot(view,key))+.34*max(dot(N,rim),0.);
    vec3 scatter=sqrt(dye)*vec3(1.0,.89,.745);
    float airy=clamp((1.-abs(raised))*.49+stray*.36+.27*fly,0.,1.);
    vec3 primary=vec3(1.,.965,.898)*R*(.068+.081*airy);
    vec3 secondary=scatter*TRT*(.23+.13*airy);
    vec3 glow=scatter*(.09+.27*airy)*through;
    float shine=clamp(.84+.34*singles+.15*pairs+.19*bundle,.18,1.53);
    return soft*luster*(.80+.21*roots)+glow+vec3(.092,.061,.041)*(.31+.69*luster)*pow(clamp(1.-abs(N.z-.31)*1.47,0.,1.),2.2)*(.57+.43*visibility)+(primary+secondary)*shine*K*(.25+.75*visibility);
}

float shadow(float facing){
 vec2 st=projected.xy;
 if(any(lessThan(st,vec2(0)))||any(greaterThan(st,vec2(1))))return 1.;
 vec3 ux=dFdx(projected),uy=dFdy(projected);
 float det=ux.x*uy.y-uy.x*ux.y;
 vec2 grad=abs(det)>.0000000001?vec2(ux.z*uy.y-uy.z*ux.y,ux.x*uy.z-uy.x*ux.z)/det:vec2(0);
 grad=clamp(grad,vec2(-.52),vec2(.52));
 float bias=mix(.0011,.000196,portrait);
 float halfwidth=mix(.00081,.00027,portrait);
 float occ=0.;
 float spread=mix(.00122,.0126,portrait);
 // Receiver-plane slope correction and a disk of taps prevent staircase
 // shadows from crossing the cheek as the orthographic camera rotates.
 int taps=portrait>.5?28:12;
 vec2 d=vec2(.9,.37);
 for(int i=0;i<28;++i){
   if(i>=taps)break;
   d=mat2(-.7373689,.6754903,-.6754903,-.7373689)*d;
   vec2 delta=d*spread*sqrt((float(i)+.45)/float(taps));
   float z=texture(depthMap,st+delta).r;
   float dep=projected.z+dot(grad,delta)-z;
   occ+=smoothstep(bias,bias+halfwidth,dep);
 }
 float a=occ/float(taps);
 return 1.-a*smoothstep(-.17,.39,facing);
}
void main(){
 if(inspectHip>0.&&(garment&32)!=0&&world.z>inspectHip-.135){
   float f=step(.54,fract((gl_FragCoord.x-gl_FragCoord.y)*.128));
   outColor=vec4(.72+.25*f,.13,.58+.21*f,1.);return;
 }
 vec3 N=normalize(normal);
 if(dot(N,view)<-.06)N=-N;
 if(moved>.5){
   vec3 D=normalize(cross(dFdx(world),dFdy(world)));
   if(dot(D,view)<0.)D=-D;
   N=normalize(mix(N,D,.46));
 }
 bool skin=kind==1, eye=kind==2, hair=kind==3, metal=kind==4, lash=kind==6;
 // Triplanar coordinates remain fixed to the unstrained fabric, even under
 // wind. Hardware mip levels average the yarns before they become subpixel.
 float fibreDye=1.,rough=.77;
 if(woven>.5&&!gray){
   vec3 local=bind/.024;
   vec3 axis=normalize(normal);
   vec3 w=pow(abs(axis),vec3(4.));w/=max(.0001,w.x+w.y+w.z);
   vec4 a=texture(twill,local.yz),b=texture(twill,local.xz),c=texture(twill,local.xy);
   vec4 textile=a*w.x+b*w.y+c*w.z;
   vec3 slope=vec3(0.,a.rg-.5)*w.x+vec3(b.r-.5,0.,b.g-.5)*w.y+vec3(c.rg-.5,0.)*w.z;
   N=normalize(N+.85*(slope-N*dot(N,slope)));
   fibreDye=clamp(1.+.84*(textile.b-.496),.77,1.29);
   rough=textile.a;
 }
 float nd=dot(N,key);
 float visibility=shadow(nd);
 float edge=pow(1.-clamp(dot(N,view),0.,1.),3.);
 float broad=clamp((nd+.34)/1.34,0.,1.);
 float side=max(dot(N,fill),0.),back=max(dot(N,rim),0.);
 vec3 c=pow(max(albedo,vec3(.005)),vec3(2.2));
 if(kind==8||(gray&&portrait<.5)){
   // Use a camera-relative modelling light on the turntable so the back
   // and the fronts of the calves have equal tonal separation.
   vec3 screenLeft=normalize(cross(vec3(0,0,1),view));
   vec3 inspection=normalize(.75*view-.52*screenLeft+vec3(.0,.0,.65));
   float plane=clamp(.408+.413*dot(N,inspection)+.082*side+.09*edge,0.,1.);
   float step1=smoothstep(.16,.325,plane),step2=smoothstep(.41,.598,plane);
   float step3=smoothstep(.648,.841,plane);
   vec3 clay=vec3(.365,.453,.522)+vec3(.164,.151,.14)*step1+vec3(.124,.107,.092)*step2+vec3(.112,.101,.092)*step3;
   clay+=.143*(plane-.55)+.073*back;
   clay*=.924+.076*visibility;
   float hairs=kind==8?bodyFuzz(bind*1000.):0.;
   outColor=vec4(clay*(1.-.24*edge)*(1.-.42*hairs),1.);return;
 }
 if(gray){
   c=mix(vec3(.35,.402,.443),vec3(.478,.50,.515),portrait);
   if(eye||lash)c=mix(c,vec3(dot(albedo,vec3(.28,.6,.12))*.53),.43);
 }
 float dew=0.;
 if(!gray){
    vec3 mark=vec3(bind.x,bind.y-.078,bind.z-eyeLine)*1000.;
    c=applyLookAt(c,mark,kind,dew,browCoverage);
 }
 vec3 light=vec3(.227,.25,.296)+vec3(.18,.204,.249)*side+vec3(.092,.104,.128)*max(N.z,0.);
 light+=vec3(.993,.906,.796)*broad*(.19+.81*visibility);
 light+=vec3(1.,.795,.557)*back*(.234+.55*edge);
 if(skin&&!gray)light+=vec3(.123,.078,.059)*(1.-broad);
 if(portrait>.5){
   float soft=clamp(.5+.5*nd,0.,1.);
   vec3 bounce=vec3(.228,.245,.28)+vec3(.248,.275,.32)*side+vec3(.13,.147,.183)*max(N.z,0.);
   bounce+=vec3(.854,.796,.744)*soft*(.73+.27*visibility);
   bounce+=vec3(1.,.765,.512)*max(.0,back)*(.41+.97*edge);
   light=mix(light,bounce,gray?.8:skin?1.:.72);
 }
 float incidence=max(0.,dot(N,normalize(key+view)));
 float gloss=pow(incidence,eye?139.:metal?48.:hair?41.:skin?26.:22.);
 vec3 color=c*light*fibreDye;
 if(gray)color+=vec3(.046*gloss*visibility+.039*edge);
 else{
   color+=vec3(1.,.926,.793)*gloss*visibility*(metal?.51:eye?.58:skin?.032:hair?.072:.019+max(0.,.77-rough)*.15);
   color+=vec3(.98,.723,.478)*edge*back*(hair?.29:.076);
   if(hair)color+=vec3(.082,.041,.025)*pow(max(0.,1.-abs(N.z-.31)*2.3),3.)*visibility;
   if(eye)color+=.15*vec3(1.,.95,.89)*pow(max(dot(N,normalize(view+vec3(.159,.05,.178))),0.),672.);
   if(lash)color*=.71;
 }
 if(portrait>.5&&!gray){
   if(skin){
     color=mix(color,vec3(dot(color,vec3(.27,.65,.08))),.085)*vec3(.875,.961,1.041);
     color+=.068*vec3(1.,.89,.78)*pow(incidence,34.)*visibility;
     color+=vec3(.075,.038,.018)*pow(1.-max(dot(N,view),0.),2.)*back;
   }
   if(eye){
     color*=1.-.26*smoothstep(.001,.005,bind.z-eyeLine);
     color+=vec3(.69,.637,.571)*pow(max(dot(N,normalize(view+vec3(-.231,.021,.237))),0.),387.);
   }
   if(skin)color+=dew*(vec3(.183,.133,.119)*pow(incidence,16.)+vec3(.024,.013,.012));
   if(hair)color+=vec3(.091,.057,.026)*pow(clamp(back,0.,1.),3.5);
 }
 if(!gray && hair && fiberAxis.w>.5)color=fiberLight(N,c,c*light,visibility);
 if(skin)color*=vec3(1.)-cavity*vec3(.43,.51,.54);
 color=mix(color,vec3(.025,.024,.026),.12*edge);
 color+=.0036*(fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.005837))))-.5);
 if(showInfluence&&affect>.001){
    vec3 heat=mix(vec3(.024,.46,.431),vec3(.97,.315,.059),smoothstep(.22,.94,affect));
    color=mix(color,heat*(.57+.52*incidence),.78*smoothstep(.001,.15,affect));
 }
 outColor=vec4(pow(clamp(color,0.,1.),vec3(.454545)),1.);
}`;
const fibreVertex=`#version 300 es
precision highp float;
uniform highp sampler2D pathMap;
${previewGLSL}
uniform mat3 basis;
uniform vec3 focus,view,key;
uniform vec2 lens;
uniform vec2 extent;
uniform float mood,eyeLine;
uniform vec2 density;
uniform vec4 dye;
out vec3 strandColor;
vec4 point(int k){return texelFetch(pathMap,ivec2((gl_InstanceID%32)*32+clamp(k,0,31),gl_InstanceID/32),0);}
float hash(float x){return fract(sin(x*27.456)*12123.47);}
void main(){
   int j=gl_VertexID/2;
   float f=float(j)/31.;
   vec4 p=point(j);
   bool brow=p.w<0.;
   if(brow)p.xyz=previewPoint(p.xyz);
   bool arch=point(0).w<0.&&point(0).z>eyeLine+.009;
   if(brow&&hash(float(gl_InstanceID)+.39)>(arch?density.x:density.y)){
     gl_Position=vec4(3.,3.,3.,1.);strandColor=vec3(0);return;
   }
   vec3 tang=normalize(point(j+1).xyz-point(j-1).xyz);
   vec3 across=normalize(cross(tang,view)+vec3(1.e-8));
   float signSide=(gl_VertexID%2==0)?-1.:1.;
   float r=max(abs(p.w),(.49-.34*f)*2./(extent.y*lens.y));
   if(brow){
     float width=(abs(p.x)-.0158)/.0159;
     float height=(p.z-(eyeLine+.016))/ .0062;
     p.z-=.00149*exp(-width*width-height*height)*mood;
   }
   vec3 q=basis*(p.xyz+across*(signSide*r)-focus);
   gl_Position=vec4(q.xy*lens,-q.z*.62,1.);
   float sheen=sqrt(max(0.,1.-pow(abs(dot(tang,normalize(view+key))),2.)));
   float g=hash(float(gl_InstanceID)+.31);
   if(brow)strandColor=mix(vec3(.155,.085,.076),vec3(.37,.224,.146),.66*g);
   else strandColor=mix(vec3(.105,.061,.049),vec3(.349,.204,.144),g)+
       vec3(.157,.112,.076)*pow(sheen,25.)*(.36+.64*g);
   strandColor=mix(strandColor,pow(dye.rgb,vec3(.454545))*(.63+.43*g),dye.a);
}`;
const fibrePixel=`#version 300 es
precision highp float;in vec3 strandColor;out vec4 result;
void main(){result=vec4(strandColor,1.);}`;
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const norm=a=>{const d=Math.hypot(...a);return a.map(x=>x/d)};
const basis=(a,b,c)=>[a[0],b[0],c[0],a[1],b[1],c[1],a[2],b[2],c[2]];
export class Stage {
 constructor(canvas){
   const g=canvas.getContext('webgl2',{alpha:true,antialias:true,premultipliedAlpha:true,preserveDrawingBuffer:true});
   if(!g)throw Error('此窗口不支持 WebGL 2');
   this.g=g;this.canvas=canvas;
   const program=(fragment,vertex=vs)=>{
     let p=g.createProgram();
     for(let [kind,source] of [[g.VERTEX_SHADER,vertex],[g.FRAGMENT_SHADER,fragment]]){
       let s=g.createShader(kind);g.shaderSource(s,source);g.compileShader(s);
       if(!g.getShaderParameter(s,g.COMPILE_STATUS))throw Error(g.getShaderInfoLog(s));
       g.attachShader(p,s);g.deleteShader(s);
     }
     g.linkProgram(p);if(!g.getProgramParameter(p,g.LINK_STATUS))throw Error(g.getProgramInfoLog(p));
     let loc={};for(let k of ['basis','lights','focus','lens','moment','mood','casting','motion','gray','portrait','view','key','fill','rim','depthMap','extent','pathMap','eyeLine','density','dye','twill','brush','limits','underCape','inspectHip','showInfluence','follicleInk','guidePose','pivotAngle','hasGuides','elastic','fibers'])loc[k]=g.getUniformLocation(p,k);
     return {p,loc};
   };
   this.casting=program('#version 300 es\nprecision highp float;void main(){}');
   this.exposure=program(`#version 300 es
precision highp float;
in vec3 world;
uniform vec3 limits;
out vec4 result;
void main(){
 if(world.z<limits.x||world.z>limits.y||abs(world.x)>limits.z)discard;
 float hatch=step(.42,fract((gl_FragCoord.x+gl_FragCoord.y)*.11));
 result=vec4(1.,.242+.263*hatch,.044,1.);
}`);
   this.beauty=program(fs);this.fibre=program(fibrePixel,fibreVertex);
   this.fine=program('#version 300 es\nprecision highp float;in vec4 tone;out vec4 result;void main(){result=tone;}',fineVs);
   this.fbo=g.createFramebuffer();this.tex=g.createTexture();g.bindTexture(g.TEXTURE_2D,this.tex);
   g.texImage2D(g.TEXTURE_2D,0,g.DEPTH_COMPONENT24,2048,2048,0,g.DEPTH_COMPONENT,g.UNSIGNED_INT,null);
   this.sampleSettings();g.bindFramebuffer(g.FRAMEBUFFER,this.fbo);
   g.framebufferTexture2D(g.FRAMEBUFFER,g.DEPTH_ATTACHMENT,g.TEXTURE_2D,this.tex,0);g.drawBuffers([g.NONE]);g.readBuffer(g.NONE);
   if(g.checkFramebufferStatus(g.FRAMEBUFFER)!==g.FRAMEBUFFER_COMPLETE)throw Error('阴影缓冲不可用');
   g.bindFramebuffer(g.FRAMEBUFFER,null);g.enable(g.DEPTH_TEST);
   this.blank=this.motion(null);
 }
 sampleSettings(){
   const g=this.g;
   for(const p of [g.TEXTURE_MIN_FILTER,g.TEXTURE_MAG_FILTER])g.texParameteri(g.TEXTURE_2D,p,g.NEAREST);
   for(const p of [g.TEXTURE_WRAP_S,g.TEXTURE_WRAP_T])g.texParameteri(g.TEXTURE_2D,p,g.CLAMP_TO_EDGE);
 }
 motion(data){
    const g=this.g,t=g.createTexture();
    if(data&&data.byteLength!==121*1540*16)throw Error('仿真帧未对齐');
    g.bindTexture(g.TEXTURE_2D,t);this.sampleSettings();
    g.texImage2D(g.TEXTURE_2D,0,g.RGBA32F,data?1540:1,data?121:1,0,g.RGBA,g.FLOAT,data?new Float32Array(data):new Float32Array(4));
    g.bindTexture(g.TEXTURE_2D,null);return t;
 }
 upload(buf){
    const g=this.g,[magic,n,count,stride,strands,tileSize]=new Uint32Array(buf,0,6);
    if(magic!==0x32504f54||stride!==52||![0,262144].includes(tileSize)||buf.byteLength!==24+n*stride+count*4+512*strands+tileSize)throw Error('网格包与渲染器不匹配');
    const vao=g.createVertexArray(),v=g.createBuffer(),i=g.createBuffer();
    g.bindVertexArray(vao);g.bindBuffer(g.ARRAY_BUFFER,v);
    g.bufferData(g.ARRAY_BUFFER,new Uint8Array(buf,24,n*stride),g.STATIC_DRAW);
    for(const [slot,dim,ty,normalized,off] of [[0,3,g.FLOAT,false,0],[1,3,g.FLOAT,false,12],[2,4,g.UNSIGNED_BYTE,true,24],[3,3,g.SHORT,false,28],[4,4,g.UNSIGNED_SHORT,false,36],[5,4,g.SHORT,false,44],[6,1,g.UNSIGNED_BYTE,true,35],[7,1,g.UNSIGNED_BYTE,false,34]]){
      g.enableVertexAttribArray(slot);
      if(slot===4)g.vertexAttribIPointer(slot,dim,ty,stride,off);
      else g.vertexAttribPointer(slot,dim,ty,normalized,stride,off);
    }
    g.bindBuffer(g.ELEMENT_ARRAY_BUFFER,i);
    g.bufferData(g.ELEMENT_ARRAY_BUFFER,new Uint32Array(buf,24+n*stride,count),g.STATIC_DRAW);g.bindVertexArray(null);
    const at=24+n*stride+count*4;
    let paths=null,weave=null;
    if(tileSize){
        weave=g.createTexture();g.bindTexture(g.TEXTURE_2D,weave);
        g.texImage2D(g.TEXTURE_2D,0,g.RGBA,256,256,0,g.RGBA,g.UNSIGNED_BYTE,new Uint8Array(buf,buf.byteLength-tileSize));
        g.texParameteri(g.TEXTURE_2D,g.TEXTURE_MIN_FILTER,g.LINEAR_MIPMAP_LINEAR);
        g.generateMipmap(g.TEXTURE_2D);g.bindTexture(g.TEXTURE_2D,null);
    }
    if(strands){
        const height=Math.ceil(strands/32);
        const data=new Float32Array(1024*height*4);
        data.set(new Float32Array(buf,at,strands*128));paths=g.createTexture();
        g.bindTexture(g.TEXTURE_2D,paths);this.sampleSettings();
        g.texImage2D(g.TEXTURE_2D,0,g.RGBA32F,1024,height,0,g.RGBA,g.FLOAT,data);
        g.bindTexture(g.TEXTURE_2D,null);
    }
    return {vao,v,i,count,vertices:n,anim:null,strands,paths,weave,filaments:packFilaments(g,buf,n)};
 }
 release(actor){
    if(!actor)return;
    if(actor.filaments){this.g.deleteTexture(actor.filaments.locks);this.g.deleteTexture(actor.filaments.lanes);}
    let g=this.g;g.deleteVertexArray(actor.vao);g.deleteBuffer(actor.v);g.deleteBuffer(actor.i);if(actor.anim)g.deleteTexture(actor.anim);if(actor.comparison)g.deleteTexture(actor.comparison);if(actor.paths)g.deleteTexture(actor.paths);if(actor.weave)g.deleteTexture(actor.weave);
 }
 draw(actors,{yaw=0,elevation=.03,span=1.89,focus=[0,0,.837],gray=false,moment=0,mood=0,profile=null,pupil=58,preview=null,inspection=null,underCape=false,eyeLine=1.519,align=false}){
    const g=this.g,w=this.canvas.width/actors.length,h=this.canvas.height;
    const s=Math.sin(yaw),c=Math.cos(yaw),ce=Math.cos(elevation),se=Math.sin(elevation);
    const view=[s*ce,c*ce,se],right=[-c,s,0],up=cross(view,right),camera=basis(right,up,view);
    const key=span<.8?norm([.409,.925,.595]):norm([.56,.74,.92]);
    const rim=norm([-.674,-.729,.54]),fill=norm([-.73,.32,.23]);
    const lr=norm(cross([0,0,1],key)),lu=cross(key,lr),lights=basis(lr,lu,key);
    g.bindFramebuffer(g.FRAMEBUFFER,null);g.clearColor(0,0,0,0);g.clear(g.COLOR_BUFFER_BIT|g.DEPTH_BUFFER_BIT);
    for(let j=0;j<actors.length;j++){
      let actor=actors[j];if(!actor)continue;
      const headY=actor.line??(j===0?eyeLine:1.518766);
      const delta=j===0&&preview?[...preview,headY]:[0,0,0,0];
      // Multi-resident studies register both eye centres in metres. The
      // usual A02 editor uses its existing absolute turntable coordinates.
      const pivot=align&&actor.anchor?focus.map((v,k)=>v+actor.anchor[k]):
         align&&j===0?[focus[0],focus[1],focus[2]+(headY-1.519)]:focus;
      g.bindVertexArray(actor.vao);
      for(let casting of [true,false]){
         const {p,loc:L}=casting?this.casting:this.beauty;
         g.useProgram(p);g.bindFramebuffer(g.FRAMEBUFFER,casting?this.fbo:null);
         if(casting){g.viewport(0,0,2048,2048);g.clear(g.DEPTH_BUFFER_BIT)}
         else {g.viewport(j*w,0,w,h);g.enable(g.SCISSOR_TEST);g.scissor(j*w,0,w,h)}
         const hair=actor.groom;
         g.uniform1i(L.hasGuides,+!!hair);g.uniform1i(L.elastic,+!!hair?.elastic);
         if(hair)g.uniform4f(L.pivotAngle,...hair.pivot,hair.angle);
         g.activeTexture(g.TEXTURE4);g.bindTexture(g.TEXTURE_2D,hair?.texture||this.blank);g.uniform1i(L.guidePose,4);
         g.uniform1i(L.underCape,Number(!j&&underCape));g.uniform4fv(L.brush,delta);g.uniform1i(L.casting,Number(casting));g.uniformMatrix3fv(L.basis,false,camera);g.uniformMatrix3fv(L.lights,false,lights);
         g.uniform3fv(L.focus,pivot);g.uniform2f(L.lens,2*h/(span*w),2/span);
         g.uniform1f(L.mood,j===0?mood:0);g.uniform1f(L.moment,actor.anim?moment:0);
         g.activeTexture(g.TEXTURE0);g.bindTexture(g.TEXTURE_2D,actor.anim||this.blank);g.uniform1i(L.motion,0);
         if(!casting){
           g.uniform1i(L.showInfluence,Number(!!actor.showInfluence));
           const dye=actor.browDye;
           g.uniform4f(L.follicleInk,dye?.[0]||0,dye?.[1]||0,dye?.[2]||0,dye?1:0);
           setAppearance(g,p,j===0?profile:null,actor.spacing!=null?actor.spacing*.5:j===0?pupil*.5:29.13);
           g.activeTexture(g.TEXTURE3);g.bindTexture(g.TEXTURE_2D,actor.weave||this.blank);g.uniform1i(L.twill,3);
           g.uniform1f(L.inspectHip,!j&&inspection?inspection.hip:0);
           g.uniform1f(L.eyeLine,headY);
           g.uniform1i(L.gray,Number(gray));g.uniform1f(L.portrait,span<.8?1:0);g.uniform3fv(L.key,key);g.uniform3fv(L.view,view);
           g.uniform3fv(L.fill,fill);g.uniform3fv(L.rim,rim);
           g.activeTexture(g.TEXTURE1);g.bindTexture(g.TEXTURE_2D,this.tex);g.uniform1i(L.depthMap,1);
         }
         g.drawElements(g.TRIANGLES,actor.count,g.UNSIGNED_INT,0);
         if(!casting&&!j&&inspection){
           // Preserve the real garment depth, including the selected wind
           // frame. The inspection shell never participates in shading.
           const {p:overlay,loc:T}=this.exposure;
           g.useProgram(overlay);g.bindVertexArray(inspection.actor.vao);
           g.uniform3fv(T.limits,inspection.limits);g.uniform3fv(T.focus,pivot);
           g.uniformMatrix3fv(T.basis,false,camera);g.uniform2f(T.lens,2*h/(span*w),2/span);
           g.uniform1i(T.motion,0);g.uniform1i(T.casting,0);g.uniform1f(T.moment,0);
           g.uniform4f(T.brush,0,0,0,0);g.depthMask(false);
           g.drawElements(g.TRIANGLES,inspection.actor.count,g.UNSIGNED_INT,0);
           g.depthMask(true)
         }
         if(!casting&&!gray&&actor.filaments&&span<1.34){
           const {p,loc:S}=this.fine;g.useProgram(p);g.bindVertexArray(null);
           g.uniform1f(S.eyeLine,headY);
           const dyes=[[0,0,0,0],[.029,.018,.016,1],[.126,.059,.036,1],[.064,.047,.045,1],[.37,.363,.35,1]];
           g.uniform4fv(S.dye,dyes[profile?.hairTint||0]);
           g.uniformMatrix3fv(S.basis,false,camera);g.uniform3fv(S.focus,pivot);
           g.uniform3fv(S.key,key);g.uniform3fv(S.view,view);
           g.uniform2f(S.extent,w,h);g.uniform2f(S.lens,2*h/(span*w),2/span);
           g.uniform1i(S.hasGuides,+!!hair);g.uniform1i(S.elastic,+!!hair?.elastic);
           if(hair)g.uniform4f(S.pivotAngle,...hair.pivot,hair.angle);
           g.activeTexture(g.TEXTURE4);g.bindTexture(g.TEXTURE_2D,hair?.texture||this.blank);g.uniform1i(S.guidePose,4);
           g.activeTexture(g.TEXTURE5);g.bindTexture(g.TEXTURE_2D,actor.filaments.locks);g.uniform1i(S.pathMap,5);
           g.activeTexture(g.TEXTURE6);g.bindTexture(g.TEXTURE_2D,actor.filaments.lanes);g.uniform1i(S.fibers,6);
           g.enable(g.BLEND);g.blendFuncSeparate(g.SRC_ALPHA,g.ONE_MINUS_SRC_ALPHA,g.ONE,g.ONE_MINUS_SRC_ALPHA);
           g.depthMask(false);
           g.drawArraysInstanced(g.TRIANGLE_STRIP,0,64,actor.filaments.count);
           g.depthMask(true);g.disable(g.BLEND);
         }
         if(!casting&&!gray&&actor.paths&&span<.8){
           const {p,loc:S}=this.fibre;g.useProgram(p);g.bindVertexArray(null);
           g.uniform4fv(S.brush,delta);g.uniform1f(S.eyeLine,headY);
           g.uniform2f(S.density,profile?.brows??.88,profile?.lashes??.88);
           const dyes=[[0,0,0,0],[.029,.018,.016,1],[.126,.059,.036,1],[.064,.047,.045,1],[.37,.363,.35,1]];
           g.uniform4fv(S.dye,dyes[profile?.hairTint||0]);
           g.uniformMatrix3fv(S.basis,false,camera);g.uniform3fv(S.focus,pivot);
           g.uniform3fv(S.key,key);g.uniform3fv(S.view,view);g.uniform1f(S.mood,mood);
           g.uniform2f(S.extent,w,h);g.uniform2f(S.lens,2*h/(span*w),2/span);
           g.activeTexture(g.TEXTURE2);g.bindTexture(g.TEXTURE_2D,actor.paths);g.uniform1i(S.pathMap,2);
           g.drawArraysInstanced(g.TRIANGLE_STRIP,0,64,actor.strands);
           g.bindTexture(g.TEXTURE_2D,null);
         }
         if(!casting){g.disable(g.SCISSOR_TEST);g.activeTexture(g.TEXTURE1);g.bindTexture(g.TEXTURE_2D,null)}
      }
    }
    g.bindVertexArray(null);
 }
}
