#include <metal_stdlib>
using namespace metal;

struct Point { float4 p, n, attributes; };
struct View {
    float4 eye,forward,right,up;
    float4 subject,key,across,top;
    float4 style,ground;
};
struct VOut {
    float4 p [[position]];
    float3 n;
    float value;
    float dist;float3 uv;float4 pigment;float3 location;
};
struct Surface { float4 normal [[color(0)]]; float depth [[color(1)]];float4 reflectance [[color(2)]]; };
vertex VOut castView(uint i [[vertex_id]],const device Point* points [[buffer(0)]],constant View& v [[buffer(1)]]){
    Point x=points[i];float3 q=x.p.xyz-v.eye.xyz;
    float d=dot(q,v.forward.xyz),w=mix(1.f,d,v.forward.w);
    float z=mix((d-.015f)/36.f,d*1.0004002f-.015006f,v.forward.w);
    VOut o;
    o.p=float4(dot(q,v.right.xyz)/v.right.w,dot(q,v.up.xyz)/v.up.w,z,w);
    o.uv=x.attributes.xyz; o.n=x.n.xyz;o.location=x.p.xyz;
    o.dist=d;o.value=x.p.w;
    uint rgb=uint(max(0.f,x.attributes.w));
    float3 linear=float3((rgb>>16)&255u,(rgb>>8)&255u,rgb&255u)*(1.f/255.f);
    if(rgb==0u)linear=float3(x.p.w);
    if(x.attributes.w<-.5f)linear=(x.attributes.w< -1.5f?float3(.70,.42,.235):float3(.128,.155,.202))*(.391f+.95f*x.p.w);
    o.pigment=float4(linear,x.n.w>.002f?x.n.w:(x.attributes.w<0.f?.416f:.723f));
    if(x.n.w<-.1f)o.pigment.a=.039f;
    return o;
}

float2 readSource(uint2 coord,uint4 map,device const uchar* bytes){
    uint p=map.x+2*((coord.y%map.z)*map.y+(coord.x%map.y));
    return float2(bytes[p],bytes[p+1])*(1.f/255.f);
}
float2 sampleSource(float3 uv,device const uint4* data){
    if(uv.z<-.5f)return float2(1.f); // analytic eye or resident textile
    auto m=data[uint(round(uv.z))];
    if(!m.x) return float2(1.f,1.f);
    float2 coord=fract(uv.xy)*float2(m.yz)-0.5f;
    uint2 at=uint2(int2(floor(coord))+int2(m.yz));
    auto bytes=reinterpret_cast<device const uchar*>(data);
    float2 f=fract(coord);
    return mix(mix(readSource(at,m,bytes),readSource(at+uint2(1,0),m,bytes),f.x),
               mix(readSource(at+uint2(0,1),m,bytes),readSource(at+1,m,bytes),f.x),f.y);
}
inline float4 woven(float2 Tr,float2 Fabric){
    return float4(1.f,0.f,0.f,0.f); // AF_WEAVE
}
fragment Surface clay(VOut o [[stage_in]],device const uint4* data [[buffer(0)]]){
    float2 map=sampleSource(o.uv,data);
    if(map.x<.36f)discard_fragment();
    if(o.uv.z>107.5f&&o.uv.z<109.5f)o.value=.114f+.46f*sqrt(saturate(map.y));

    Surface s;
    s.normal=float4(normalize(o.n+float3(0,0,.000001)),o.value);
    s.depth=o.dist;
    if(o.uv.z>107.5f&&o.uv.z<109.5f)o.pigment.rgb=o.value*float3(.875f,.87f,.93f);
    if(o.uv.z>.5f && o.uv.z<90.f){
        // Tangent-aligned microstructure on the tabletop metal study only.
        float2 st=o.uv.xy;
        float grain=sin(st.x*4100.f+.5f*sin(st.y*90.f))*cos(st.y*227.f+st.x*130.f);
        float fibers=sin(st.x*1550.f+.93f*sin(154.f*st.y)+2.7f*sin(st.y*31.f));
        float fade=1.f-smoothstep(.00014f,.0012f,length(fwidth(st)));
        float brushed=(.021f*grain+.016f*fibers)*fade;
        float pores=sin(st.y*2902.f+sin(st.x*7064.f))*cos(st.x*3460.f+st.y*2100.f);
        float response=o.pigment.a<.5f ? brushed:.079f*pores*fade+.056f*fibers;
        o.pigment.rgb*=1.f+response;
        s.normal.xyz=normalize(s.normal.xyz+response*float3(.42f,.09f,.065f));
    }
    if(o.uv.z< -1.5f){
        const float code=-o.uv.z-1.f,kind=floor(code+.5f);
        const float4 grain=woven(o.uv.xy,float2(kind,4.f*(code-kind)));
        o.pigment.rgb*=pow(max(.03f,grain.x),1.f/2.18f);
        o.pigment.a=clamp(o.pigment.a+grain.y,.10f,.98f);
        float3 dx=dfdx(o.location),dy=dfdy(o.location);
        float2 u=dfdx(o.uv.xy),v=dfdy(o.uv.xy);
        float det=u.x*v.y-u.y*v.x;
        if(abs(det)>1.e-17f){
            const float3 tu=dx*v.y-dy*u.y,tv=dy*u.x-dx*v.x;
            const float3 n=s.normal.xyz;
            const float3 a=tu-n*dot(n,tu),b=tv-n*dot(n,tv);
            s.normal.xyz=normalize(n+sign(det)*(a*rsqrt(max(1.e-27f,dot(a,a)))*grain.z+
                b*rsqrt(max(1.e-27f,dot(b,b)))*grain.w));
        }
    }else if(o.uv.z<-.5f){
        // Use the same iris-local coordinates as Editor/People/build_resident_finish.py.
        // The fitting room stores base colour in sRGB until the lighting pass.
        const float2 q=o.uv.xy;
        float radius=length(q),w=clamp(fwidth(radius)*.57f,.018f,.20f);
        float iris=1.f-smoothstep(.96f-w,1.03f+w,radius);
        float pupil=1.f-smoothstep(.48f-w,.51f+w,radius);
        float angle=atan2(q.y,q.x+.00001f);
        float detail=1.f+(.115f*sin(29.f*angle+2.f*radius)+.05f*sin(53.f*angle-8.f*radius))*saturate(1.f-w*8.f);
        float3 dye=pow(o.pigment.rgb,float3(2.18f))*detail*(.54f+.94f*saturate(.5f-q.y));
        dye=mix(dye,float3(.017,.010,.015),.76f*smoothstep(.69f,.97f,radius));
        dye=mix(dye,float3(.0028,.0018,.0034),pupil);
        float3 white=float3(.64,.545,.504)*(1.f-.26f*saturate(.42f+q.y));
        o.pigment.rgb=pow(mix(white,dye,iris),float3(1.f/2.18f));
        o.pigment.a=.51f; // dielectric
    }
    float textile=smoothstep(.68f,.9f,o.pigment.a)*float(o.uv.z>-.5f && o.uv.z<.5f);
    float weave=.033f*cos(904.f*o.uv.x)*cos(829.f*o.uv.y)+.016f*cos(672.f*(o.uv.x+.68f*o.uv.y));
    o.pigment.rgb*=1.f+weave*textile;
    if(o.pigment.a<.01f)o.pigment.a=.798f;
    s.reflectance=o.pigment;
    return s;
}
struct Shadow{float4 pos [[position]];float3 uv;};
fragment void silhouette(Shadow s [[stage_in]],device const uint4* data [[buffer(0)]]){
    if(sampleSource(s.uv,data).x<.36f)discard_fragment();
}
vertex Shadow shadeMap(uint i [[vertex_id]],const device Point* points [[buffer(0)]],constant View& v [[buffer(1)]]){
    float3 q=points[i].p.xyz-v.subject.xyz;
    Shadow out;out.uv=points[i].attributes.xyz;out.pos=float4(dot(q,v.across.xyz)/v.subject.w,dot(q,v.top.xyz)/v.subject.w,.5f-dot(q,v.key.xyz)*.081f,1);return out;
}
float hashD(float2 q){
    return fract(52.982f*fract(.06711056f*q.x+.00583715f*q.y));
}
float3 ws(float2 uv,constant View& v,float dist){
    float3 screen=v.right.xyz*(uv.x*v.right.w)+v.up.xyz*(uv.y*v.up.w);
    return v.eye.xyz+v.forward.xyz*dist+screen*mix(1.f,dist,v.forward.w);
}
constant float2 disk[]={
  {.12,.02},{-.193,.102},{.11,-.232},{.143,.276},{-.33,-.147},{.35,-.083},
  {-.097,.408},{-.228,-.419},{.451,.166},{-.479,.221},{.222,-.536},{.191,.587},
  {-.56,-.348},{.673,-.113},{-.45,.54},{-.052,-.722},{.589,.466},{-.774,.068},
  {.55,-.64},{.054,.81},{-.68,-.47},{.896,-.07},{-.63,.66},{-.01,-.96},
  {.69,.663},{-.98,-.007},{.78,-.57},{-.305,.927},{-.353,-.93},{.92,.357},
  {-.811,.553},{.383,-.889}
};
inline float shadowAt(float3 wp,float3 n,float2 xy,bool floor,constant View& v,depth2d<float,access::sample> sm){
    constexpr sampler bilinear(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::less_equal);
    float3 q=wp-v.subject.xyz;
    float2 loc=.5f+float2(dot(q,v.across.xyz),-dot(q,v.top.xyz))*(.5f/v.subject.w);
    if(any(loc<0.f)||any(loc>1.f))return 1;
    float z=.5f-dot(q,v.key.xyz)*.081f;
    float bias=(.00027f+.00113f*(1.-saturate(dot(n,v.key.xyz))))*max(.34f,v.subject.w)*.081f;
    float r=1.7f/float(sm.get_width()) + .00068f/v.subject.w;
    float sum=0.,w=0.;
    for(int k=0;k<9;k++){
        float block=sm.sample(bilinear,loc+disk[k*3]*.011);
        float diff=clamp((z-block)*12.35f,0.f,1.f);
        if(diff>.002f){sum+=diff;w++;}
    }
    float radius=min(floor?.048f:.012f,r+(sum/max(1.f,w))*(floor?.048:.023)/v.subject.w);
    float phase=hashD(xy)*6.283185f;
    float2 angle=float2(cos(phase),sin(phase));float shade=0;
    for(int i=0;i<24;i++){
        float2 d=disk[(i*3)%32];
        float2 delta=float2(dot(angle,d),dot(float2(-angle.y,angle.x),d));
        shade+=sm.sample_compare(bilinear,loc+radius*delta,z-bias);
    }
    return shade/24.f;
}
inline float occlusion(int2 xy,float3 p,float3 n,float d,constant View& v,texture2d<float,access::read> zBuffer){
    float range=v.style.x;
    float pix=clamp((float(zBuffer.get_height())*.5f*range)/(v.up.w*mix(1.f,d,v.forward.w)),5.f,256.f);
    int2 lim=int2(zBuffer.get_width(),zBuffer.get_height());
    float accum=0.;
    float a=hashD(float2(xy))*6.28318f; float2 t=float2(cos(a),sin(a));
    for(int k=0;k<20;k++){
        float2 v0=disk[k];
        float2 ray=float2(dot(t,v0),dot(float2(-t.y,t.x),v0));
        int2 cursor=xy+int2(round(ray*(pix*(.14+dot(v0,v0)))));
        if(all(cursor>=0)&&all(cursor<lim)){
            float z=zBuffer.read(uint2(cursor)).r;
            if(z>.01f&&abs(z-d)<range){
                float3 diff=ws((float2(cursor)+.5f)/float2(lim)*float2(2,-2)+float2(-1,1),v,z)-p;
                float dd=dot(diff,diff);
                float oc=saturate(dot(n,diff)*rsqrt(max(1.e-8f,dd))-.03f);
                accum+=oc*max(0.f,1.-dd/(range*range));
            }
        }
    }
    return max(.31f,exp(-accum*.088f));
}
inline float3 tone(texture2d<float,access::read> pigment,uint2 xy,constant View& v,texture2d<float,access::read> normals,texture2d<float,access::read> depths,depth2d<float,access::sample> sm){
    float2 st=(float2(xy)+.5f)/float2(normals.get_width(),normals.get_height());
    float2 uv=st*float2(2,-2)+float2(-1,1);
    float d=depths.read(xy).x;
    const float3 ray=ws(uv,v,1.)-ws(uv,v,0.);
    float3 toEye=normalize(-ray);
    float3 p=ws(uv,v,d);
    float edge=saturate(dot(uv,uv)*.41f);
    if(d<=.0001f){
        float light=exp(-1.34f*dot(uv-float2(.03,.25),uv-float2(.03,.25)));
        float3 bg=mix(float3(.073f,.091f,.114f),float3(.235f,.293f,.348f),light*.85f+.2f*v.style.y)-.023f*edge+.035f*uv.y;
        if(v.ground.x< -3.5f)bg=mix(float3(.034f,.041f,.056f),float3(.114f,.124f,.149f),light);
        if((v.ground.x<.5f&&v.ground.x> -3.5f)||ray.z>-.0008)return bg;
        float3 org=ws(uv,v,0.);
        float h=-org.z/ray.z;
        if(h<.005f)return bg;
        p=org+ray*h;
        float r=length(p.xy-v.ground.yz);
        float ambient=1.-smoothstep(.77f*v.ground.w,2.65f*v.ground.w,r);
        if(ambient<.0001)return bg;
        float s=shadowAt(p,float3(0,0,1),float2(xy),true,v,sm);
        float ao=occlusion(int2(xy),p,float3(0,0,1),h,v,depths);
        float3 studio=float3(.303f,.343f,.383f)+.039f*exp(-r*r*.8f);
        if(v.ground.x< -3.5f){
            const float2 grid=abs(fract(p.xy*2.f+.5f)-.5f);
            const float distance=min(grid.x,grid.y);
            studio=float3(.126f,.142f,.169f)+.030f*exp(-r*r*1.6f);
            studio+=.049f*(1.f-smoothstep(.0f,.008f,distance));
        }
        if(v.ground.x>1.5f){
            float dist=abs(r-v.ground.w*.67f);
            studio+=.092f*(1.-smoothstep(0.f,.0039f,dist));
            studio-=.048f*(1.-smoothstep(0.f,.0026f,abs(dist-.014f)));
        }
        return mix(bg,studio*(.67f+.33f*s)*ao,ambient);
    }
    float4 value=normals.read(xy);
    float3 n=normalize(value.xyz);
    if(dot(n,toEye)<0.)n=-n;
    float ao=occlusion(int2(xy),p,n,d,v,depths);
    const float NdotV=saturate(dot(n,toEye));
    float shadow=shadowAt(p+n*.00037f,n,float2(xy),false,v,sm);
    float key=saturate((dot(v.key.xyz,n)+.14f)/1.14f)*(.47f+.53f*shadow);
    float fill=saturate(.46f+.54f*dot(n,normalize(v.right.xyz*.93f+float3(0,0,.41f)+toEye*.15f)));
    float rim=pow(saturate(dot(n,normalize(v.forward.xyz*.94f+v.right.xyz*.46f+float3(0.,0.,.48)))),1.7f);
    float sky=saturate(.5f+.5f*n.z);

    float4 textile=pigment.read(xy);
    if(textile.w<.087f)return saturate(textile.rgb+.089f);
    float gloss=1.f-textile.w;
    float metal=value.w<-.5f?saturate(-value.w-1.f):1.-smoothstep(.34f,.53f,textile.w);
    float3 reflect=pow(max(textile.xyz,float3(.017f)),float3(2.18f));
    float3 cold=float3(.71f,.846f,1.08f),warm=float3(1.064f,.99f,.898f);
    float3 irradiance=.175f+.14f*sky*cold+.199f*fill*cold+.877f*key*warm+rim*float3(.27f,.312f,.39f);
    float3 h=normalize(v.key.xyz+toEye);
    float3 r=normalize(2.f*dot(toEye,n)*n-toEye);
    float3 env=mix(float3(.18,.205,.263),float3(.8,.94,1.05),smoothstep(-.47f,.7f,r.z));
    float band=pow(saturate(dot(r,normalize(.79f*v.right.xyz+.53f*v.up.xyz-.41f*v.forward.xyz))),12.f);
    float ribbon=smoothstep(.74f,.958f,dot(r,normalize(-.75f*v.right.xyz+.61f*v.up.xyz+.15f*v.forward.xyz)));
    float sheen=pow(saturate(dot(n,h)),17.f+102.f*gloss*gloss)*shadow;
    float fresnel=pow(1.f-NdotV,3.3f);
    float3 base=reflect*irradiance*(1.-.35f*metal);
    float3 glaze=(.013f+.121f*gloss+.3f*metal)*sheen*warm;
    glaze+=.029f*fresnel*(sky+.44f)*cold;
    glaze+=metal*reflect*(env*(.348f+.26f*fresnel)+.79f*band+.97f*ribbon);
    glaze+=float3(.21f,.31f,.415f)*pow(rim,4.f)*(.12f+.31f*gloss);
    float3 linear=max(0.f,(base+glaze)*ao*mix(.76f,1.f,ao));
    if(v.ground.x < -1.f){
        // Analytic studio strip lights, reflected by the actual facet normals.
        // The different widths of the lights separate polished and satin edges.
        float3 l=float3(dot(r,v.right.xyz),dot(r,v.up.xyz),dot(r,toEye));
        float line=l.x-.50f*l.y+.91f*dot(p-v.subject.xyz,v.up.xyz);
        float width=.022f+.31f*textile.w;
        float rimA=1.f-smoothstep(width,width*1.4f,abs(line+.41f));
        float rimB=1.f-smoothstep(width*.34f,width*.78f,abs(line-.59f));
        float source=.21f+.53f*smoothstep(-.54f,.43f,l.y)+.089f*cos(7.f*line+3.f*l.y)+
            1.84f*rimA+2.73f*rimB;
        float3 studio=reflect*source*(.57f+.56f*key)+(.034f+.14f*fresnel+.099f*rimB)*source;
        linear=mix(linear,(.24f*linear+studio)*ao*mix(.75f,1.f,shadow),.92f*metal);
        if(textile.w<.2f){
            float angle=dot(n,normalize(float3(.7,-.6,.42)));
            float sparkle=pow(saturate(1.f-abs(angle-.53f)),17.f);
            linear=linear*.65f+reflect*(.21f+.61f*sky+1.7f*band)+sparkle*.5f*float3(.8,.95,1.f);
        }
        linear+=max(value.w,0.f)*reflect*.69f;
    }
    float3 screen=pow(linear/(1.f+.28f*linear),float3(.454545f));
    return saturate((screen-.46f)*1.072f+.476f);
}
kernel void composite(constant View& v [[buffer(0)]], texture2d<float,access::read> normals [[texture(0)]],
    texture2d<float,access::read> depths [[texture(1)]],depth2d<float,access::sample> sm [[texture(2)]],
    texture2d<float,access::write> film [[texture(3)]],texture2d<float,access::read> pigment [[texture(4)]],uint2 id [[thread_position_in_grid]]){
    if(id.x>=film.get_width() || id.y>=film.get_height())return;
    uint samples=normals.get_width()/film.get_width();
    // -3 is a straight-alpha edit plate and -4 its lit studio proof.
    // Count geometric subsamples before compositing. A black boot and
    // the pupil have full coverage even when the pigment is nearly zero.
    if(v.ground.x< -2.5f){
        const bool matte=v.ground.x> -3.5f;
        float3 premultiplied=0.f;
        float coverage=0.f;
        for(uint j=0;j<samples;++j)for(uint i=0;i<samples;++i){
            const auto xy=id*samples+uint2(i,j);
            if(depths.read(xy).x<=.0001f){
                if(!matte){
                    premultiplied+=tone(pigment,xy,v,normals,depths,sm);
                }
                continue;
            }
            coverage+=1.f;
            premultiplied+=tone(pigment,xy,v,normals,depths,sm);
        }
        premultiplied/=float(samples*samples);
        coverage/=float(samples*samples);
        const int2 limit=int2(normals.get_width(),normals.get_height())-1;
        float3 halo=0.f;
        for(uint k=0;k<28;k++){
            const float u=(float(k)+.5f)/28.f;
            const float a=2.399963f*k;
            const float r=(.001f+.017f*u*u)*float(normals.get_height());
            const uint2 q=uint2(clamp(int2(id*samples)+int2(float2(cos(a),sin(a))*r),int2(0),limit));
            const float light=saturate(normals.read(q).w-1.f);
            halo+=pigment.read(q).rgb*(light*(1.-u*.72f)/28.f);
        }
        const float glow=max(halo.x,max(halo.y,halo.z));
        const float alpha=matte?coverage+(1.f-coverage)*glow:1.f;
        const float3 rgb=(premultiplied+halo*(1.f-.71f*premultiplied))/max(.00001f,alpha);
        film.write(float4(saturate(rgb),alpha),id);
        return;
    }
    float3 total=float3(0.);
    for(uint j=0;j<samples;j++)for(uint i=0;i<samples;i++)
        total+=tone(pigment,id*samples+uint2(i,j),v,normals,depths,sm);
    float3 image=total/float(samples*samples);
    if(v.ground.x < -1.f){
        float3 spill=0.f;
        // Integrate emission from neighbouring fragments using a rotated disk.
        // Fixed points in screen space avoid random flicker across frames.
        const int2 limit=int2(normals.get_width(),normals.get_height())-1;
        for(uint k=0;k<50;k++){
            float f=(float(k)+.5f)/50.f,a=2.399963f*k;
            int2 pos=clamp(int2(id*samples)+int2(float2(cos(a),sin(a))*(1.f+f*f*35.f)*samples),int2(0),limit);
            float e=normals.read(uint2(pos)).w;
            spill+=pigment.read(uint2(pos)).rgb*max(0.f,e-.28f)*(.54f-.32f*f);
        }
        image+=spill/50.f*(1.f-image*.67f);
    }
    film.write(float4(image,1.),id);
}
