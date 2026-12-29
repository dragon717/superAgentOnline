#include <metal_stdlib>
using namespace metal;
// Standalone, offscreen Metal exercises. No game material or global render
// setting is modified. Positions use normalized device coordinates.
struct Config {float dial,seconds;uint mode,count;};
struct Surface {
    float4 position [[position]];
    float4 tint;
    float2 uv;
};
constant float pi=3.14159265359f;
constant float2 corner[6]={{0,0},{1,0},{0,1},{0,1},{1,0},{1,1}};
static Surface makeSurface(float2 p,float3 rgb,float2 uv){
    return {float4(p,0,1),float4(rgb,1),uv};
}
fragment half4 colorPass(Surface in [[stage_in]]){return half4(in.tint);}
vertex Surface wave(uint vid [[vertex_id]],constant Config& settings [[buffer(0)]]){
    uint cell=vid/6;
    float2 uv=(float2(cell%38,cell/38)+corner[vid%6])/float2(38,16);
    float h=sin(8*uv.x+uv.y*2+settings.seconds);
    float2 p=uv*float2(1.66,.94)-float2(.83,.47);
    p.x+=.18*(uv.y-.5);
    p.y+=.38*(settings.mode==6?.70:settings.dial)*h;
    return makeSurface(p,mix(float3(.06,.46,.56),float3(.31,.97,.68),.47+.39*h),uv);
}
fragment half4 textile(Surface in [[stage_in]],constant Config& c [[buffer(0)]]){
    float2 grid=abs(fract(in.uv*float2(38,16)+.5)-.5)/fwidth(in.uv*float2(38,16));
    float edge=saturate(min(grid.x,grid.y));
    float stripe=c.mode==6?(.6+.4*sin((in.uv.x+.17*in.uv.y)*2*pi*c.dial)):.96;
    return half4(half3(in.tint.rgb*(.37+.63*edge)*stripe),1);
}
kernel void diffusion(device const float* in [[buffer(0)]],device float* out [[buffer(1)]],
                      uint2 p [[thread_position_in_grid]]){
    constexpr uint w=128,h=64;
    if(p.x>=w||p.y>=h)return;
    uint j=p.y*w+p.x;
    if(!p.x||!p.y||p.x+1==w||p.y+1==h){out[j]=0;return;}
    out[j]=.2*(in[j]+in[j-1]+in[j+1]+in[j-w]+in[j+w]);
}
struct Payload {float2 center;uint sides;};
using Fan=mesh<Surface,void,13,12,topology::triangle>;
[[object, max_total_threads_per_threadgroup(1)]]
void selectFans(object_data Payload& block [[payload]],mesh_grid_properties grid,
                constant Config& settings [[buffer(0)]],uint cell [[threadgroup_position_in_grid]]){
    uint row=cell/13,col=cell%13;
    float2 center=float2(-.88+.141*col+.058*(row%2),-.707+.283*row);
    float distance=length(center*float2(1,.5));
    block.center=center;
    block.sides=distance<.35?12:6;
    grid.set_threadgroups_per_grid(uint3(distance<=settings.dial?1:0,1,1));
}
[[mesh, max_total_threads_per_threadgroup(16)]]
void buildFans(Fan meshOut,const object_data Payload& block [[payload]],uint j [[thread_index_in_threadgroup]]){
    if(j==0){
        meshOut.set_primitive_count(block.sides);
        meshOut.set_vertex(0,makeSurface(block.center,float3(.13,.19,.28),float2(0)));
    }
    if(j>=block.sides)return;
    float a=2*pi*j/block.sides;
    float2 p=block.center+float2(.065*cos(a),.130*sin(a));
    float3 tint=block.sides==6?float3(.25,.94,.78):float3(1,.65,.18);
    meshOut.set_vertex(j+1,makeSurface(p,tint,float2(1)));
    meshOut.set_index(3*j,0);
    meshOut.set_index(3*j+1,j+1);
    meshOut.set_index(3*j+2,1+(j+1)%block.sides);
}
vertex Surface coverage(uint vid [[vertex_id]]){
    constexpr float2 p[]={{-.92,-.72},{.77,.51},{-.29,.59}};
    return makeSurface(p[vid],float3(.33,.91,.78),float2(0));
}
struct Particle {float2 p,v;};
kernel void transport(device Particle* pool [[buffer(0)]],constant Config& c [[buffer(1)]],uint k [[thread_position_in_grid]]){
    if(k>=c.count)return;
    Particle a=pool[k];
    float2 force=float2(-a.p.y,a.p.x)*c.dial-.65*a.p;
    a.v=.985*a.v+force*.0125;
    a.p+=a.v*.0125;
    pool[k]=a;
}
struct Point {float4 position [[position]];float size [[point_size]];float4 color;};
vertex Point points(device const Particle* pool [[buffer(0)]],uint vid [[vertex_id]]){
    Particle p=pool[vid];
    float t=saturate(2*length(p.v));
    float3 color=mix(float3(.11,.83,.84),float3(.90,.58,1),t);
    return {float4(p.p,0,1),2.37f,float4(color,1)};
}
fragment half4 spark(Point in [[stage_in]]){return half4(in.color);}
vertex Surface decodeVAT(uint vid [[vertex_id]],texture2d<float,access::read> atlas [[texture(0)]],
                         constant Config& settings [[buffer(0)]]){
    uint index=vid/2;
    float frame=fract(settings.seconds)*atlas.get_height();
    uint lo=uint(frame),hi=(lo+1)%atlas.get_height();
    float3 center=mix(atlas.read(uint2(index,lo)).xyz,atlas.read(uint2(index,hi)).xyz,fract(frame));
    float edge=vid%2?1.:-1.;
    return makeSurface(center.xy+float2(0,edge*.17),mix(float3(.06,.38,.78),float3(.37,1,.72),center.z*.5+.5),float2(edge,frame));
}
// All three draw strategies consume the same position/color records.
vertex Surface tile(uint vid [[vertex_id]],uint iid [[instance_id]],
                    device const float4* offsets [[buffer(0)]]){
    uint index=iid+vid/6;
    float4 item=offsets[index];
    float2 uv=corner[vid%6]-.5;
    float2 xy=item.xy+uv*float2(.135,.27);
    float3 c=mix(float3(.93,.57,.12),float3(.04,.82,.65),item.z);
    return makeSurface(xy,c*(.6+.32*uv.y+.24*item.w),uv);
}
vertex Surface screenQuad(uint vid [[vertex_id]]){
    float2 st=corner[vid%6];
    return makeSurface(st*float2(2,-2)+float2(-1,1),float3(1),st);
}
fragment half4 texturePass(Surface in [[stage_in]],texture2d<half> target [[texture(0)]],
                           constant Config& c [[buffer(0)]]){
    constexpr sampler linearSampler(filter::linear,mip_filter::linear,address::clamp_to_edge);
    float2 uv=in.uv;
    if(c.mode==98)uv.y=(uv.y-.5)*(.98+.62*uv.x)+.5;
    if(any(uv<0)||any(uv>1))return half4(.04,.11,.16,1);
    return target.sample(linearSampler,uv,level(c.dial));
}

// MSL ray queries against a real triangle acceleration structure.
// The two runs share geometry. Mode 2 follows a mirror ray while mode 3
// integrates cosine-weighted diffuse bounces against an emissive sky.
using namespace raytracing;
static float uniformSample(thread uint& seed){
    seed=seed*747796405u+2891336453u;
    uint mixed=((seed>>((seed>>28u)+4u))^seed)*277803737u;
    return float((mixed>>22u)^mixed)/4294967296.f;
}
static float3 traceRoom(primitive_acceleration_structure scene,
                        device const packed_float3* positions,ray r,uint mode,uint limit0,thread uint& rng){
    intersector<triangle_data> query;
    query.assume_geometry_type(geometry_type::triangle);
    query.force_opacity(forced_opacity::opaque);
    float3 value=0.,attenuation=1.;
    for(uint bounce=0;bounce<=limit0;++bounce){
        auto hit=query.intersect(r,scene);
        if(hit.type==intersection_type::none){
            float3 env=mix(float3(.14,.27,.48),float3(.78,.94,1.36),saturate(r.direction.y));
            float disk=pow(saturate(dot(r.direction,normalize(float3(-.68,1.,-.25)))),22.f);
            value+=attenuation*(env+float3(5.7,4.72,3.42)*disk);
            break;
        }
        uint start=hit.primitive_id*3;
        float3 a=positions[start],b=positions[start+1],c=positions[start+2];
        float3 normal=normalize(cross(b-a,c-a));
        if(dot(r.direction,normal)>0)normal=-normal;
        float3 p=r.origin+r.direction*hit.distance;
        r.origin=p+normal*.001f;
        bool floor0=hit.primitive_id<2;
        bool copper=p.x>0;
        int checker=int(floor(p.x*2)+floor(p.z*2))&1;
        float3 color=floor0?mix(float3(.08,.105,.14),float3(.825,.73,.56),float(checker)):
             copper?float3(.944,.40,.144):float3(.46,.81,.86);
        if(mode==2){
            ray shadow=r;
            shadow.direction=normalize(float3(-.7,1,-.32));
            bool clear=query.intersect(shadow,scene).type==intersection_type::none;
            float direct=saturate(dot(normal,shadow.direction))*(clear?1.f:0.f);
            if(floor0){
                value+=attenuation*color*(.164f+.85*direct);
                break;
            }
            value+=attenuation*color*(.045f+.085*direct);
            attenuation*=color*.91f;
            r.direction=reflect(r.direction,normal);
        }else{
            float3 axis=abs(normal.y)>.95?float3(1,0,0):float3(0,1,0);
            float3 t=normalize(cross(axis,normal)),b0=cross(normal,t);
            float xi=uniformSample(rng),phi=6.2831853f*uniformSample(rng);
            r.direction=normalize(t*sqrt(xi)*cos(phi)+b0*sqrt(xi)*sin(phi)+normal*sqrt(1-xi));
            attenuation*=color;
        }
    }
    return value;
}
kernel void tracing(primitive_acceleration_structure scene [[buffer(0)]],
                    device const packed_float3* positions [[buffer(1)]],
                    constant Config& c [[buffer(2)]],
                    texture2d<float,access::write> target [[texture(0)]],uint2 tid [[thread_position_in_grid]]){
    if(tid.x>=target.get_width()||tid.y>=target.get_height())return;
    uint seed=(tid.x+target.get_width()*tid.y)^0xbcdd7049u;
    float3 color=0.;
    for(uint i=0;i<c.count;i++){
        float2 off=.5f;
        if(c.mode==3){off.x=uniformSample(seed);off.y=uniformSample(seed);}
        float2 p=(float2(tid)+off)/float(target.get_height())-float2(1,.5);
        ray r;
        r.origin=float3(0,1.21,-3.34);
        r.direction=normalize(float3(p.x,-p.y-.31,1.82));
        r.min_distance=.0001f;r.max_distance=100.f;
        color+=traceRoom(scene,positions,r,c.mode,uint(c.dial),seed);
    }
    color/=float(c.count);
    target.write(float4(sqrt(color/(1.f+color)),1),tid);
}

// One opaque test plate feeds the forward, deferred and visibility probes.
vertex Surface plate(uint k [[vertex_id]]){
    constexpr float3 points[]={{-.93,.57,.13},{-.06,-.84,.43},{.68,.50,.89},
                               {-.74,-.39,.85},{.90,-.704,.17},{.12,.87,.46}};
    float3 p=points[k];
    // Deliberately reverse the winding of the second triangle.
    if(k==4)p=points[5];
    if(k==5)p=points[4];
    return {float4(p,1),k<3?float4(.094,.768,.727,1):float4(.984,.431,.328,1),p.xy};
}
static float3 plateNormal(float2 p){
    float2 slopes=.46*float2(cos(8*p.x+1.6*p.y),sin(7*p.y+.5*p.x));
    return normalize(float3(slopes,1));
}
static float3 plateLight(float3 base,float3 n,float2 p){
    float3 total=base*.18;
    for(int j=0;j<4;++j){
        float3 location=float3(-.71+.47*j,.47*sin(j*2.07),.25);
        float3 d=location-float3(p,0);
        float fade=1/(1+10*dot(d,d));
        total+=base*(2.35*fade*max(dot(n,normalize(d)),0.f));
    }
    return total;
}
fragment half4 litForward(Surface in [[stage_in]]){
    return half4(half3(plateLight(in.tint.rgb,plateNormal(in.uv),in.uv)),1);
}
struct Attachments {half4 base [[color(0)]];half4 normal [[color(1)]];};
fragment Attachments geometryPass(Surface in [[stage_in]]){
    return {half4(in.tint),half4(half3(plateNormal(in.uv)*.5+.5),1)};
}
fragment half4 litDeferred(Surface in [[stage_in]],texture2d<half,access::read> base [[texture(0)]],
                           texture2d<half,access::read> normal [[texture(1)]]){
    uint2 pixel=uint2(in.position.xy);
    half4 color=base.read(pixel);
    if(color.a<.5h)return half4(.044,.086,.134,1);
    float3 n=normalize(float3(normal.read(pixel).xyz)*2-1);
    return half4(half3(plateLight(float3(color.rgb),n,in.uv*float2(2,-2)+float2(-1,1))),1);
}
