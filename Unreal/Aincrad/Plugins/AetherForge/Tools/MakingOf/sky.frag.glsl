#version 300 es
precision highp float;
in vec2 vert;
uniform mat3 view;
uniform vec3 eye,cam;
uniform vec4 lens;
uniform vec2 pivot;
uniform float t,world,travel,drop,cycle,motion;
uniform sampler2D randMap,wallMap;
out vec4 frag;
const float TAU=6.28318530718;
float ramp(float a,float b,float x){return smoothstep(0.,1.,(x-a)/(b-a));}
float hash(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float line(float x,float width){
 float d=abs(fract(x+.5)-.5);
 return 1.-smoothstep(width,width+max(.00001,fwidth(x)*1.25),d);
}
float fbm(vec2 p){
 vec4 a=texture(randMap,p*.00390625),b=texture(randMap,p*.0337);
 return (a.x*.55+texture(randMap,p*.009).y*.25+b.z*.126+texture(randMap,p*.087).w*.074);
}
vec3 stars(vec3 d){
    vec2 a=d.xy/(.8+abs(d.z));a.x+=2.*step(0.,d.z);
    float galaxy=exp(-abs(d.z+.22*d.x-.141*d.y-.32)*6.);
    vec2 q=d.xz/(abs(d.y)+.89)+d.y*.221;
    float nebula=fbm(q*11.)+.35*fbm(q*43.)-.29;
    vec3 c=vec3(.011,.022,.064)+vec3(.042,.055,.107)*(1.-d.z);
    c+=vec3(.22,.288,.574)*galaxy*pow(max(.0,nebula),1.54);
    c+=vec3(.337,.19,.19)*galaxy*smoothstep(.49,.78,nebula);
    for(int j=0;j<3;j++){
       float k=float(j);
       vec2 f=a*(159.+114.*k);
       vec2 b=floor(f);float rnd=hash(b);
       float r=length(fract(f)-vec2(.5,.5));
       float dotLight=pow(max(0.,1.-r*2.),max(1.,10.-k*3.));
       c+=mix(vec3(.41,.65,.99),vec3(1.,.812,.646),hash(b+.2))*dotLight*step(.91+k*.021,rnd)*(.77+.22*sin(2.*t+87.*rnd));
    }
    // A blue moon just beyond the port rail. Atmospheric falloff is tied to its limb.
    vec3 centre=normalize(vec3(.29,-1.,-.228));
    vec3 axis=normalize(cross(centre,vec3(0,0,1))),top=cross(axis,centre);
    vec2 v=vec2(dot(d,axis),dot(d,top))/.613;
    float r2=dot(v,v);
    if(dot(d,centre)>.47){
       float alt=sqrt(max(0.,1.-r2));
       vec3 norm=normalize(vec3(v.x,v.y,alt+.001));
       float sun=max(0.,dot(norm,normalize(vec3(-.63,.68,.35))));
       vec2 chart=vec2(atan(norm.x,norm.z),asin(norm.y));
       float land=fbm(9.42*chart+.6*fbm(chart*36.));
       float swirl=fbm(chart*4.4)*2.+.08*sin(23.*chart.x);
       vec2 turns=vec2(chart.x+swirl*.18,chart.y+.054*sin(chart.x*9.+swirl*4.));
       float clouds=smoothstep(.48,.68,fbm(28.*turns)*.78+fbm(6.*chart)*.22);
       vec3 ocean=mix(vec3(.009,.038,.148),vec3(.065,.328,.734),.15+.85*sun);
       vec3 earth=mix(ocean,vec3(.051,.29,.343)*(.43+sun),smoothstep(.46,.51,land));
       float cities=smoothstep(.79,.91,texture(randMap,56.*chart).g)*smoothstep(.46,.54,land)*(1.-smoothstep(.58,.65,land));
       earth+=vec3(1.,.555,.226)*cities*(1.-sun);
       earth=mix(earth,vec3(.86,.94,.992)*(.177+sun),clouds);
       vec3 air=vec3(.18,.54,1.)*pow(1.-alt,3.)*(.65+sun);
       c=mix(c,earth+air,1.-smoothstep(.995,1.004,r2));
       c+=vec3(.124,.409,.928)*exp(-abs(r2-1.)*28.)*(.22+sun);
    }
    return c*vec3(.646,.704,.858);
}
vec3 room(vec3 o,vec3 v,vec3 c){
    // Intersect the ray with the circular gallery of actual source columns.
    float r=29.,b=dot(o.xy,v.xy),a=dot(v.xy,v.xy);
    float dd=b*b-a*(dot(o.xy,o.xy)-r*r);
    if(dd<.0||a<.0001)return c;
    float h=(-b+sqrt(dd))/a;
    if(h<=0.)return c;
    vec3 p=o+h*v;
    float u=atan(p.y,p.x)/TAU;
    vec2 uv=vec2(u*4.4,1.-p.z*.026);
    vec3 code=texture(wallMap,uv).rgb;
    float time=ramp(38.72,40.19,t-p.z*.026-.29*hash(vec2(floor(u*52.),1.)));
    float size=step(-.0003,p.z)*(1.-smoothstep(19.,23.,p.z));
    return mix(c,vec3(.063,.062,.073)+code*1.1,time*size);
}
void main(){
 vec2 f=(vert-pivot)*vec2(1.77777778,1.)*.5;
 vec3 d=normalize(transpose(view)*vec3(f,-lens.y));
 bool floorHit=d.z<-.0001&&eye.z>0.;
 vec3 o=eye;
 float vignette=length(vert*vec2(.77,.98));
 vec3 c=vec3(.058,.058,.068)+.058*exp(-dot(vert-vec2(.21,.12),vert-vec2(.21,.12))*1.1);
 c+=vec3(.027,.022,.018)*max(0.,1.-vignette);
 float fade=ramp(38.59,40.12,t),opening=ramp(41.81,42.94,t-abs(vert.x)*.21-.25*vert.y);
 if(floorHit){
    float z=-eye.z/d.z;
    o+=d*z;
    vec2 tile=o.xy;tile.y+=travel;
    float m=length(o.xy);
    float grid=max(line(tile.x*1.43,.00108),line(tile.y*1.43,.00108));
    float decay=exp(-m*.296);
    float shine=exp(-abs(m-13.*ramp(38.37,39.21,t))*6.)*ramp(38.33,38.58,t)*(1.-ramp(39.23,39.64,t));
    c=mix(c,vec3(.083,.081,.091)+vec3(.083,.089,.114)*exp(-.22*m),decay);
    c+=grid*vec3(.12,.126,.161)*decay*.839+shine*vec3(.86,.575,.168);
    if(fade>0.){
       if(length(o.xy)>29.){
          c=room(eye,d,c);
       }else{
          vec3 refl=room(o,vec3(d.xy,-d.z),vec3(.055,.055,.068));
          c=mix(c,c*.54+refl*.527,fade);
       }
    }
    if(opening>0.){
       vec2 v=o.xy+vec2(0,travel);
       vec3 refl=stars(vec3(d.xy,-d.z));
       float br=abs(v.x),panels=max(line(v.y/.96,.0019),line(v.x/.774,.003));
       float scuff=hash(floor(v*vec2(183.,719.)));
       float footlights=exp(-abs(br-1.761)*3.8)*max(0.,.36+.21*cos(3.14*v.y));
       vec3 deck=vec3(.126,.149,.18)+refl*.237+vec3(.158,.182,.23)*pow(1.+d.z,4.);
       deck+=footlights*vec3(.73,.384,.142);
       deck+=.019*scuff+.012*hash(floor(v*vec2(1./.774,1./.96)));
       deck*=1.-.79*panels;
       float track=smoothstep(.808,.812,br)*(1.-smoothstep(.934,.94,br));
       deck=mix(deck,vec3(.015,.021,.035)+.069*line(v.y*13.,.12),track);
       deck+=vec3(1.,.68,.32)*ramp(.009,.001,abs(br-.953))*.92;
       deck+=vec3(.75,.79,.868)*ramp(.014,.004,abs(br-.777))*.568;
       deck*=mix(.92,1.,cos(.36*v.y)*.5+.5);
       c=mix(c,mix(deck,refl,smoothstep(2.36,2.39,br)),opening);
    }
    vec2 q=o.xy;
    float soft=dot(q*vec2(2.9,2.2),q*vec2(2.9,2.2));
    c*=1.-.36*exp(-soft);
    float foot=0.;
    for(int j=0;j<2;j++){
       float a=float(j)*2.-1.;
       vec2 local=q-vec2(.085*a,.044+.222*motion*a*cos(cycle-.4));
       foot+=exp(-dot(local*vec2(13.,6.4),local*vec2(13.,6.4)))*(.75+.2*cos(cycle)*a);
    }
    c*=1.-.69*min(1.,foot)*(1.-ramp(.07,.84,t)+ramp(6.94,7.64,t));
 }else{
    if(fade>0.)c=room(o,d,c);
    if(opening>0.)c=mix(c,stars(d),opening);
 }
 c*=1.-.187*smoothstep(.62,1.25,vignette);
 c+=(hash(gl_FragCoord.xy)-.5)*.004;
 frag=vec4(c,1.);
}
