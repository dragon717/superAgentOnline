// Shared AF control field. This arithmetic is included by C++ and embedded in GLSL.
float fourth(float x){return x*x*x*x;}
float fade(float a,float b,float x){
    // GLSL leaves smoothstep undefined for reversed bounds.
    float t=clamp((x-a)/(b-a),0.,1.); return t*t*(3.-2.*t);
}
float bell(float x,float centre,float width){
    float t=(x-centre)/width;return exp(-t*t);
}
vec3 jaw(vec3 p,int key){
    float W=sizes.x,H=sizes.y;
    float a=abs(p.x)/W,F=p.y/W,D=-p.z/H;
    if(D<16. || D>226. || a>121.)return p;
    float mass=bell(F,-66.,23.)*bell(D,70.,21.)*fade(31.,53.,a)*fade(42.,59.,D);
    float scale=AF_VALUE(edge);
    float drop=AF_VALUE(chinDrop)*fade(62.,113.,D)*fade(-71.,-14.,F)*fade(138.,117.,D)
         -1.82*bell(a,28.,11.)*bell(F,-9.,24.)*fade(85.,109.,D)*scale;
    float d=D+drop/H;
    float sweep=fade(49.,96.,d-.17*F)*fade(-62.,-15.,F)*fade(31.,7.,F);
    float shelf=bell(d,94.-.226*F,20.)*fade(-83.,-46.,F)*fade(9.,-26.,F)*fade(16.,45.,a);
    float dx=AF_VALUE(gonion)*mass+AF_VALUE(chinSpan)*.5*sweep*fade(0.,24.,a)*fade(130.,112.,d)+AF_VALUE(jawPlane)*shelf;
    float zone=fade(76.,115.,D)*fade(220.,146.,D)*fade(-14.,-39.,F)*fade(-157.,-94.,F);
    dx+=AF_VALUE(neckWidth)*.5*zone*fade(15.,48.,a);
    float dy=-AF_VALUE(throat)*zone+AF_VALUE(chinProjection)*fade(70.,100.,d)*fade(-39.,5.,F)*fade(42.,9.,a);
    dy+=scale*(-1.56*bell(d,91.,4.88)*fade(3.,20.,F)-3.03*fade(107.,119.,d)*fade(0.,17.,F)
               +.55*bell(d,100.,6.5)*fade(1.,20.,F));
    float line=77.4+tan(0.4035634451+radians(AF_VALUE(jawPitch)))*(F+68.);
    float v=(d-line)/3.5;
    float under=3.5*(max(v,0.)+log(1.+exp(-abs(v))));
    float release=(1.-exp(-under/9.1))*fade(137.,107.,d);
    float side=fade(11.,44.,a);
    dx+=scale*(-9.6*release*bell(F,-51.,30.)*fade(5.,36.,a)*(1.-.47*fade(-61.,-82.,F))
       +1.04*bell(d-line,-1.8,7.1)*bell(F,-57.,26.)*side-1.57*bell(d,65.,26.)*bell(F,-19.,31.)*side);
    vec2 q=(vec2(p.x,p.y)+vec2(sign(p.x)*dx,dy))/W;
    float centre=-86.8-.70*AF_VALUE(throat)-.019*(d-114.);
    vec2 axis=q-vec2(0.,centre);axis/=max(1.,length(axis));
    vec2 neck=vec2(axis.x*((sizes.z-1.27)/W+.075*(d-109.))*(1.-.213*fade(.34,.985,axis.y)),
                   centre+axis.y*(50.+.046*(d-118.)));
    float z0=86.5+(F+64.)*.415;
    float t=mix(fade(z0,z0+32.,d)*fade(-24.,-47.,F)*fade(202.,160.,d),
                fade(66.,107.,d)*fade(205.,156.,d),fade(-66.,-101.,F));
    t*=fade(93.,75.,a)*fade(-182.,-148.,F)*scale;
    return vec3(mix(q,neck,min(t,1.))*W,p.z-drop);
}
vec3 face(vec3 src,vec3 p,int key){
    // Native millimetres prevent a moved lip from changing its own mask.
    float x=abs(src.x),y=src.y,z=src.z,sg=sign(src.x);
    if(y<=39.||z< -114.357||z>61.643||x>=87.)return p;
    float front=fade(43.,79.,y);
    if(nativePoint.w>=4.&&nativePoint.w<=6.){
        p.z=mix(p.z,z*.92,AF_VALUE(socketFit));return p;
    }
    float dx=0.,dy=0.,dz=0.;
    if(x<43.&&z<32.){
        float wing=bell(z,-36.7,7.3)*bell(x,10.45,6.4)*front;
        float dome=bell(z,-31.82,10.7)*bell(x,0.,9.54)*front;
        float bridge=bell(x,0.,8.73)*front*bell(z,-14.8,18.9);
        float inner=bell(z,-38.,5.4)*bell(x,0.,4.12)*front;
        dx=.5*AF_VALUE(alarSpan)*wing*fade(0.,8.8,x);
        dy=AF_VALUE(dorsum)*bridge-AF_VALUE(radix)*bell(x,0.,11.)*bell(z,.46,10.65)*front;
        dy+=dome*AF_VALUE(tipOut)+AF_VALUE(alarRound)*wing;
        dy-=AF_VALUE(alarCrease)*bell(z,-36.1,6.3)*bell(x,15.49,2.99)*front;
        dz=dome*AF_VALUE(tipRise)-AF_VALUE(column)*inner-.47*wing*AF_VALUE(alarRound);
        float wall=bell(z,-25.,21.)*bell(x,8.3,6.44);
        float plane=bell(z,-35.,9.3)*bell(x,14.3,4.3);
        dy-=AF_VALUE(sidewall)*front*fade(0.,5.4,x)*(10.15*wall+6.84*plane)*fade(-1.,-13.,z);
        float base=AF_VALUE(alarBase)*front*bell(z,-35.73,8.9);
        dz-=base*bell(x,10.1,8.1);
        dy-=.57*AF_VALUE(sidewall)*front*bell(z,-29.,8.)*bell(x,9.,4.8)*4.1;
        dy+=base*(.36*bell(x,11.6,4.4)+.21*bell(x,0.,4.4));
        dy+=.43*base*bell(x,0.,4.31)*bell(z,-38.,4.87);
        dz-=.52*base*bell(x,0.,5.2)*bell(z,-38.,5.06);
        dy-=.54*base*bell(x,14.,2.71)*bell(z,-29.,4.04);
        float r=min(1.15,x/24.014);
        float h=z+58.73-2.584*fourth(min(1.,r))+.53*bell(r,0.,.115);
        float extra=max(0.,max(AF_VALUE(stomionDrop)+8.*(AF_VALUE(lowerLip)-1.)+.72*AF_VALUE(lowerRoll)-6.5,14.*(AF_VALUE(lowerLip)-1.14)));
        float upper=max(0.,-AF_VALUE(stomionDrop))+max(0.,AF_VALUE(upperLip)-1.13)*16.;
        float width=18.+(h<0.?2.28*extra:2.21*upper);
        float cut=fade(38.,24.,x)*fade(width,7.8,abs(h))*fade(64.,89.,y);
        float drag=fade(6.5,7.35,AF_VALUE(stomionDrop)+abs(AF_VALUE(cornerLift)));
        float pressure=max(max(drag,fade(.93,.8,AF_VALUE(lowerLip))),max(fade(1.15,1.28,AF_VALUE(upperLip)),
                      max(fade(1.15,1.26,AF_VALUE(lowerLip)),fade(1.3,2.1,abs(AF_VALUE(lipDepth))))));
        float rr=abs(p.x)/(.5*mouthFrame.x);
        float dist=abs(p.z-sizes.w+mouthFrame.y);
        float sheet=fade(1.92,1.23,rr)*fade(28.,10.,dist)*fade(49.,70.,p.y+mouthFrame.z);
        float guard=pressure*fade(.43,.88,r);
        float radius=mix(r,clamp(rr,0.,1.15),guard);
        float region=mix(cut,sheet,guard);
        dx+=AF_VALUE(oralSpan)*.5*min(1.,radius)*region;
        float mouth=bell(r,0.,.861)*cut*(1.-guard*fade(.61,.96,r));
        dz+=AF_VALUE(cornerLift)*fade(.22,1.,radius)*region;
        dz+=AF_VALUE(bow)*(bell(r,.249,.168)-.54*bell(r,0.,.135))*fade(.05,4.3,h)*mouth;
        float stretch=(h>0.?AF_VALUE(upperLip):AF_VALUE(lowerLip))-1.;
        float ext=max(abs(h)-5.9,0.),taper=ext-1.36*tanh(ext/1.36);
        dz+=mouth*(h*stretch-sign(h)*taper*max(stretch-.13,0.));
        float limit=1.32*fade(.78,.97,AF_VALUE(lowerLip));
        float pad=AF_VALUE(lipDepth)-max(0.,AF_VALUE(lipDepth)-limit)*fade(.53,.92,r);
        dy+=pad*(.72*bell(h,-5.,4.76)+.32*bell(h,-8.2,7.1))*mouth;
        float broad=fade(44.,29.,x)*fade(width+7.,9.,abs(h))*fade(44.,72.,y);
        dz-=AF_VALUE(stomionDrop)*(region+drag*(1.-guard)*(broad-cut))*(1.-.222*fade(.4,1.,radius));
        cut*=1.-guard*fade(.66,1.,r);
        dz-=AF_VALUE(lowerRoll)*cut*fade(0.,-7.,h)*.72;
        dy+=AF_VALUE(lowerRoll)*bell(r,.45,.53)*cut*(3.04*bell(h,6.,4.4)+2.33*bell(h,-10.,3.2));
        dy+=AF_VALUE(lowerRoll)*cut*(2.48*bell(h,-7.35,4.68)-1.02*bell(h,1.3,2.24))*bell(r,.22,.705);
        dy-=front*(AF_VALUE(philtrum)*bell(x,0.,2.38)*bell(z,-48.56,6.34)+AF_VALUE(chinCrease)*bell(z,-72.2,5.04)*bell(x,0.,14.6));
        float risk=fade(.1,2.9,upper)*fade(-2.,4.,AF_VALUE(alarBase)+AF_VALUE(column)-AF_VALUE(tipRise));
        dz*=1.-risk*.68*bell(z,-43.,6.8)*bell(x,0.,18.7)*front;
    }
    dy+=AF_VALUE(browRidge)*bell(x,30.,24.)*bell(z,16.,10.)*front;
    float lid=fade(7.,15.,x)*fade(59.,45.,x)*fade(17.,6.,abs(z))*fade(41.,67.,y);
    dz+=lid*(.91*fade(15.,44.,x)*AF_VALUE(canthalTilt)+(z+1.49)*(AF_VALUE(lidOpen)-1.));
    dx+=AF_VALUE(fissureSpan)*lid*fade(25.,44.,x);
    dz-=AF_VALUE(socketFit)*sizes.w*fade(3.,15.,x)*fade(67.,48.,x)*fade(34.,9.,abs(z))*fade(36.,61.,y);
    return p+vec3(dx*sg,dy,dz);
}
vec3 shift(vec3 src,vec3 p){
    vec3 old=p,next=p;
    if(changed.x>0.){old=jaw(p,0);next=jaw(p,1);}
    if(changed.y+changed.z+changed.w>0.){
        old=face(src,old,0);next=face(src,next,1);
    }
    return next-old;
}

// Monotone cubic interpolation through head, apex and tail. The endpoint
// slope limit prevents a second artificial peak on a near-horizontal brow.
float endSlope(float h,float a,float b){
    float s=(1.+h)*a-h*b;
    if(s*a<=0.)return 0.;
    return a*b<0.&&abs(s)>3.*abs(a)?3.*a:s;
}
float arch(float u,int key){
    vec3 v=heights+vec3(AF_VALUE(browHead),AF_VALUE(browPeak),AF_VALUE(browTail));
    float a=AF_VALUE(peakAt),b=1.-a,l=(v.y-v.x)/a,r=(v.z-v.y)/b;
    float m=l*r>0.?3.*l*r/((2.*b+a)*r+(b+2.*a)*l):0.;
    vec2 sides=u<a?vec2(v.x,v.y):vec2(v.y,v.z);
    vec2 slopes=u<a?vec2(endSlope(a,l,r),m)*a:vec2(m,endSlope(b,r,l))*b;
    float t=clamp(u<a?u/a:(u-a)/b,0.,1.);
    return mix(sides.x,sides.y,t*t*(3.-2.*t))+t*(1.-t)*((1.-t)*slopes.x-t*slopes.y);
}
float thickness(float u){
    return (.93+.11*bell(u,.209,.28))*(1.-.933*fade(.54,1.,u));
}
vec2 turn(vec2 p,float a){
    return vec2(cos(a)*p.x-sin(a)*p.y,sin(a)*p.x+cos(a)*p.y);
}
vec3 strand(vec3 p,vec3 root,vec3 centre,float t,int key){
    float side=sign(root.x);
    vec3 radius=p-centre,shaft=centre-root;
    if(nativePoint.w<61.5){
        float u=clamp((abs(root.x)-browFrame.x)/(browFrame.z-browFrame.x),0.,1.);
        float halfGap=.5*(AF_VALUE(browGap)-AF_BASE(browGap));
        float inc=AF_VALUE(tailLength)-AF_BASE(tailLength);
        float dx=mix(halfGap,inc,u);
        float w=thickness(u);
        float row=clamp((root.z-arch(u,0))/max(.1,.488*w*AF_BASE(browWidth)),-1.,1.);
        float z0=arch(u,key);
        float rel=u+abs(shaft.x)/max(6.,browFrame.z+inc-browFrame.x-halfGap);
        float rise=.51*fade(.196,.007,u)-row*AF_VALUE(browFlow)*.591-.095*fade(.64,.99,u);
        float lifted=z0+w*AF_VALUE(browWidth)*(row*.488+t*rise)+.883*(arch(rel,key)-z0);
        float dy=0.;
        dy+=AF_VALUE(browRidge)*bell(root.x*side,30.,24.)*bell(root.z,16.,10.);
        return vec3(side*dx,dy,lifted)+radius*(AF_VALUE(browFill)/max(.08,AF_BASE(browFill)));
    }
    // The root follows the lid, while angular controls bend the shaft
    // about that root. Closure never scales the eye itself.
    bool upper=nativePoint.w<62.5;
    float u=clamp((abs(root.x)-browFrame.w*.5+13.)/34.,0.,1.);
    float lateral=fade(.12,.79,u);
    float lift=.91*fade(15.,44.,abs(root.x))*AF_VALUE(canthalTilt)+(root.z+1.49)*(AF_VALUE(lidOpen)-1.);
    vec3 anchor=vec3(side*AF_VALUE(fissureSpan)*fade(25.,44.,abs(root.x)),0.,lift-sizes.w*AF_VALUE(socketFit));
    float curl=radians(AF_VALUE(curl)-AF_BASE(curl))*t*(upper?.51:-.266);
    float fan=side*(radians(AF_VALUE(fan)-AF_BASE(fan))*(1.45*lateral-.29)
          +(AF_VALUE(bundle)-AF_BASE(bundle))*(round(17.*u)/17.-u)*11.6*t);
    float ratio=upper?AF_VALUE(lashUpper)/AF_BASE(lashUpper):AF_VALUE(lashLower)/AF_BASE(lashLower);
    vec2 lifted=turn(vec2(shaft.y,shaft.z),curl);
    shaft=vec3(turn(vec2(shaft.x,lifted.x),-fan),lifted.y);
    return anchor+shaft*ratio+radius*(AF_VALUE(shaft)/AF_BASE(shaft))*(AF_VALUE(lashFill)/max(.08,AF_BASE(lashFill)));
}

// The painted follicle footprint uses exactly the same PCHIP centre,
// width, density and taper as the planted strokes. Skin coordinates remain
// in eye-local millimetres. The scout's scar stays on the skin.
float browWeight(vec3 p,int key){
    if(p.z< -6.||p.z>48.||abs(p.x)>79.||p.y+mouthFrame.z<53.)return 0.;
    float start=browFrame.x+.5*(AF_VALUE(browGap)-AF_BASE(browGap));
    float stop=browFrame.z+AF_VALUE(tailLength)-AF_BASE(tailLength);
    float u=(abs(p.x)-start)/max(.01,stop-start);
    if(u<=-.02||u>=1.02)return 0.;
    float width=.487*thickness(u)*AF_VALUE(browWidth)+.21;
    float band=bell(p.z,arch(u,key),width)*fade(-.02,.082,u)*fade(1.02,.923,u);
    float scar=fade(2.2,.9,abs(p.x-(28.+.19*(p.z-17.))))*fade(2.,11.,p.z)*fade(32.,23.,p.z);
    return fade(53.,74.,p.y+mouthFrame.z)*band*AF_VALUE(browFill)*.814*(1.-browDye.w*scar);
}
// The base packet has C = mix(skin, dye, old). Composing this signed
// factor once against C restores the old footprint and deposits the new
// one without sampling a previous preview frame. Alpha never exceeds .814.
vec2 browCoat(vec3 p,vec3 delta,int key){
    float old=browWeight(p,0);
    float value=browWeight(p+delta,key);
    return vec2((value-old)/max(.186,1.-old),value/.814);
}
// Reproject the centre of each tapered ring, not five independent vertices.
// Retain the original signed gap to the skin including the root embed.
vec3 moveFibre(vec3 p,vec3 root,vec3 centre,float t){
    vec3 d=strand(p,root,centre,t,1)-strand(p,root,centre,t,0);
    if(nativePoint.w<61.5){
        vec3 mid=strand(centre,root,centre,t,1)-strand(centre,root,centre,t,0);
        d.y+=skinY(centre.x+mid.x,centre.z+mid.z)-skinY(centre.x,centre.z);
    }
    return d;
}
