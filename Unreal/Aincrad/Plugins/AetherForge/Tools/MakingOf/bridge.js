// A modular astronomical gallery. Each bay is a single instanced frame.
// The reflection is a mirrored pass of those same struts and lamps.
const vertex=`#version 300 es
precision highp float;precision highp int;
layout(location=0) in vec3 p;
layout(location=1) in vec3 n;
layout(location=2) in float m;
layout(location=3) in vec2 st;
uniform mat3 view;
uniform vec3 look;
uniform vec4 lens;
uniform vec2 pivot;
uniform float t,travel;
uniform int mirror;
out vec3 N,P;
out vec2 uv;
flat out int kind;
out float assembly;
void main(){
    vec3 q=p;kind=int(m+.5);uv=st;
    float row=float(gl_InstanceID-17);
    q.y+=row*2.65-mod(travel,2.65);
    float f=clamp((t-42.13-abs(q.y)*.024-q.z*.058)/.71,0.,1.);
    f=f*f*(3.-2.*f);
    q.x*=1.+.54*(1.-f);
    q.z+=sign(q.z-1.27)*(1.-f)*1.27;
    P=q;N=n;assembly=f;
    if(mirror==1)q.z=-q.z;
    vec3 v=view*(q-look);
    float w=1.-v.z/(lens.y*lens.x);
    gl_Position=vec4(v.xy*vec2(1.125,2.)/lens.x+pivot*w,-v.z*.216,w);
}`;
const fragment=`#version 300 es
precision highp float;precision highp int;
in vec3 N,P;
in float assembly;
in vec2 uv;
flat in int kind;
uniform vec3 eye;
uniform float travel,t;
uniform int mirror;
out vec4 frag;
float border(vec2 x){return min(min(x.x,x.y),min(1.-x.x,1.-x.y));}
void main(){
    if(assembly<=.011)discard;
    vec3 V=normalize(eye-P),n=normalize(N);
    float shine=abs(dot(n,normalize(V+vec3(-.27,.38,.82))));
    float edge=pow(1.-abs(dot(n,V)),4.);
    float upper=.49+.51*abs(n.z),front=.58+.42*max(0.,n.z);
    float diff=.69+.24*dot(n,vec3(-.57,.29,.71))+.26*max(n.z,0.);
    vec3 sky=vec3(.184,.324,.617)*max(.0,n.z);
    float bay=mod(P.y+travel+1.325,2.65)-1.325;
    vec3 c=vec3(.064,.092,.159)*diff+.4*sky;
    if(kind==1)c=vec3(.228,.296,.387)*diff+.21*sky;
    if(kind==2)c=vec3(.484,.32,.153)*diff+.13*sky;
    if(kind==3)c=vec3(.72,.775,.899)*diff+.08*sky;
    if(kind==4)c=vec3(.033,.063,.092)*diff;
    if(kind<=4){
       c+=pow(shine,28.)*vec3(.45,.373,.209)+edge*.13;
       c+=vec3(.134,.086,.069)*exp(-abs(bay)*3.);
       c+=vec3(.203,.169,.151)*(1.-smoothstep(.0,.014,border(uv)));
    }
    float luminous=0.;
    if(kind==5){c=vec3(1.,.886,.619);luminous=1.;}
    if(kind==6){c=vec3(.504,.906,1.);luminous=1.;}
    if(kind==7){
       vec2 q=uv*vec2(14.,4.);
       float u=fract(q.x),v=fract(q.y);
       float flicker=step(.33,fract(sin(dot(floor(q),vec2(8.721,42.9)))*3419.));
       c=vec3(.049,.127,.216)+vec3(.136,.454,.661)*flicker*step(.64,u)*step(.13,v)*step(v,.77);
       c+=vec3(.22,.168,.085)*exp(-21.*abs(uv.y-.076));
    }
    float fog=exp(-.017*max(0.,length(P-eye)-6.));
    c=mix(vec3(.056,.111,.212),c,fog);
    c+=vec3(.96,.56,.134)*pow(1.-assembly,.51);
    float opacity=1.;
    if(mirror==1){
       vec3 reflected=vec3(P.xy,-P.z);
       vec3 intersection=mix(eye,reflected,eye.z/(eye.z+P.z));
       if(abs(intersection.x)>2.37||P.z<.001)discard;
       float brush=.8+.2*fract(sin(dot(floor(gl_FragCoord.xy),vec2(45.2,8.67)))*1001.);
       opacity=(.241+.16*luminous)*brush*exp(-.219*P.z);
       c*=vec3(.84,.895,1.);
    }
    frag=vec4(c,opacity*assembly);
}`;
export class Bridge{
 constructor(g,program){
   this.gl=g;this.bind=program(vertex,fragment);
   const a=[];
   // Beams are extrusions between any two points in the XZ section.
   function rail(A,B,width,dy,depth,kind){
      const dx=B[0]-A[0],dz=B[1]-A[1],l=Math.hypot(dx,dz),ux=dx/l,uz=dz/l;
      const corner=i=>[(i&1?B:A)[0]-(i&2?.5:-.5)*uz*width,
         dy+(i&4?.5:-.5)*depth,(i&1?B:A)[1]+(i&2?.5:-.5)*ux*width];
      const side=(I,J,K,L,n)=>{
         for(let [p,u,v] of [[I,0,0],[J,1,0],[K,1,1],[K,1,1],[L,0,1],[I,0,0]])a.push(...corner(p),...n,kind,u,v)
      };
      side(0,1,3,2,[0,-1,0]);side(4,5,7,6,[0,1,0]);
      side(0,1,5,4,[uz,0,-ux]);side(2,3,7,6,[-uz,0,ux]);
      side(0,2,6,4,[-ux,0,-uz]);side(1,3,7,5,[ux,0,uz])
   }
   function box(x,y,z,w,d,h,k){rail([x-w*.5,z],[x+w*.5,z],h,y,d,k)}
   for(let sign of [-1,1]){
     let path=[[2.274,.02],[2.274,2.32],[2.228,2.56],[2.088,2.794],[1.781,3.153],[1.536,3.36],[1.102,3.572],[.478,3.802],[0,3.923]];
     const sc=(p,f)=>[p[0]*sign*f,1.417+(p[1]-1.417)*f];
     for(let i=0;i<path.length-1;i++){
       let a=path[i],b=path[i+1];
       rail(sc(a,1),sc(b,1),.133,0,.183,0);
       for(let s of [-1,1]){
         rail(sc(a,.999),sc(b,.999),.087,.094*s,.018,2);
         rail(sc(a,.997),sc(b,.997),.032,.109*s,.013,5);
       }
       rail(sc(a,.966),sc(b,.966),.022,0,.088,3);
       rail(sc(a,.96),sc(b,.96),.009,0,.038,6);
       if(i===2||i===5)box(sign*a[0],0,a[1],.178,.228,.214,2);
     }
     for(let [x,z,w,h,k] of [[2.30,.358,.216,.717,0],[2.19,.066,.12,.132,4],[2.16,.165,.186,.053,2],[2.21,.717,.215,.074,3],[2.17,.78,.142,.031,2],[2.2,1.052,.089,.057,2],[2.187,1.081,.041,.012,5],[2.262,2.26,.062,.074,0],[1.762,3.18,.083,.079,1],[.466,3.824,.062,.051,2],[.789,.004,.014,.008,3]])box(sign*x,1.325,z,w,2.65,h,k);
     for(let i=0;i<3;i++){
       const y=.445+i*.883;
       box(sign*2.18,y,.419,.054,.825,.424,1);
       box(sign*2.139,y,.437,.035,.714,.296,4);
       box(sign*2.119,y,.449,.014,.673,.245,7);
       box(sign*2.093,y,.103,.032,.478,.039,5);
       for(let v of [-1,1])box(sign*2.109,y+v*.391,.377,.031,.019,.442,2);
     }
     box(sign*2.274,1.325,1.575,.031,.037,1.518,1);
     box(sign*2.177,0,.526,.142,.255,.962,4);
     box(sign*2.102,0,.526,.017,.104,.793,2);
     box(sign*2.087,0,.532,.017,.034,.661,5);
     box(sign*1.225,0,3.437,.202,.194,.119,2);
     box(sign*1.223,0,3.402,.082,.142,.117,5);
   }
   box(0,0,3.881,.209,.296,.17,2);
   box(0,0,3.783,.11,.142,.077,6);
   this.count=a.length/9;this.vao=g.createVertexArray();g.bindVertexArray(this.vao);
   g.bindBuffer(g.ARRAY_BUFFER,g.createBuffer());g.bufferData(g.ARRAY_BUFFER,new Float32Array(a),g.STATIC_DRAW);
   for(let [i,n,offset] of [[0,3,0],[1,3,12],[2,1,24],[3,2,28]]){
      g.enableVertexAttribArray(i);g.vertexAttribPointer(i,n,g.FLOAT,false,36,offset)
   }
   g.bindVertexArray(null);
 }
 draw(values,mirror){
    const g=this.gl;this.bind({...values,mirror:+mirror});
    g.enable(g.BLEND);g.blendFunc(g.SRC_ALPHA,g.ONE_MINUS_SRC_ALPHA);
    g.bindVertexArray(this.vao);g.drawArraysInstanced(g.TRIANGLES,0,this.count,35);g.bindVertexArray(null);g.disable(g.BLEND)
 }
}
