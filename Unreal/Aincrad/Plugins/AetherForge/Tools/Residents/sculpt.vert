#version 300 es
precision highp float;
precision highp int;

// The two columns of each uniform hold the last committed recipe and
// the current drag. Dollar names resolve from the server's field schema.
uniform vec2 controls[50];
uniform vec4 sizes;        // width and length normalisation, neck radius, socket Z
uniform vec4 mouthFrame;   // mouth span, design drop, eye Y and absolute eye Z
uniform vec4 browFrame;    // start, apex fraction, stop and optical spacing
uniform vec3 heights;
uniform vec4 browDye;
uniform highp sampler2D browSurface;
float skinY(float x,float z){
    vec2 uv=clamp(vec2(x+72.,z)*2.,vec2(0.),vec2(288.,80.));
    ivec2 i=ivec2(min(uv,vec2(287.,79.)));vec2 d=uv-vec2(i);
    float a=mix(texelFetch(browSurface,i,0).r,texelFetch(browSurface,i+ivec2(1,0),0).r,d.x);
    float b=mix(texelFetch(browSurface,i+ivec2(0,1),0).r,texelFetch(browSurface,i+ivec2(1,1),0).r,d.x);
    return mix(a,b,d.y);
}
uniform bool maskOnly;
uniform float maskScale;
uniform vec4 changed;      // jaw, nose/lips, brow and lids
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 nativePoint; // XYZ of the AF generator + material
layout(location=3) in vec4 rest;        // eye-local rest position or fibre centre + t
layout(location=4) in float layer;
out vec3 translation;
out vec3 normalDelta;
out float influence;
out vec2 rootLayer;
// INSERT_AF_FIELD
void main(){
    translation=vec3(0.);normalDelta=vec3(0.);influence=0.;rootLayer=vec2(0.);
    gl_Position=vec4(0.,0.,0.,1.);
    if(layer>.5)return;
    vec3 p=position*1000.-vec3(0.,mouthFrame.z,mouthFrame.w);
    vec3 src=nativePoint.xyz,q=rest.xyz;
    vec3 offset;
    if(nativePoint.w>=61.){
        if(changed.z+changed.w==0.)return;
        offset=moveFibre(p,src,q,rest.w);

    }else{
        bool forehead=nativePoint.w<.5&&p.z> -6.&&p.z<48.&&abs(p.x)<79.&&p.y+mouthFrame.z>=53.;
        if(forehead)rootLayer.y=browWeight(p,0)/.814;
        if(changed.x==0.&&(src.y<=39.||src.z< -114.357||src.z>61.643||abs(src.x)>=87.))return;
        if(changed.x+changed.y==0.&&abs(src.z)>44.)return;
        offset=shift(src,q);
        if(forehead&&!maskOnly)rootLayer=browCoat(p,offset,1);
        if(dot(offset,offset)<.00000025){
            // Very small displacements do not need a tangent reconstruction.
            if(!maskOnly)translation=offset*.001;
            influence=clamp(length(offset)*maskScale,0.,1.);
            return;
        }
        // A normal is a direction. Transport two tangent vectors with the
        // local differential, then rebuild the normal in the same space.
        vec3 a=normalize(cross(normal,abs(normal.z)<.87?vec3(0.,0.,1.):vec3(0.,1.,0.)));
        vec3 b=cross(normal,a);
        vec3 scale=vec3(1./sizes.x,1./sizes.x,1./sizes.y);
        vec3 u=.25*a+shift(src+.25*a*scale,q+.25*a)-offset;
        vec3 v=.25*b+shift(src+.25*b*scale,q+.25*b)-offset;
        vec3 n=cross(u,v);
        if(dot(n,n)>1.e-10)normalDelta=normalize(n)*sign(dot(n,normal))-normal;

    }
    influence=clamp(length(offset)*maskScale,0.,1.);
    if(maskOnly)normalDelta=vec3(0.);
    else translation=offset*.001;
}
