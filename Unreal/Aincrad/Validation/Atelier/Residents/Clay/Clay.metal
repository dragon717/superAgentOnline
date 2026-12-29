// Shared depth and visibility routines are prefixed from Forms/Proof.metal at build time.
// No textures on the residents. Legacy alpha cutouts on the two reference assets
// only affect coverage. Fixed diffuse clay, no bloom, rim term, vignette or grade.
inline float tone(uint2 xy,constant View& v,texture2d<float,access::read> normals,
                  texture2d<float,access::read> depths,depth2d<float,access::sample> sm) {
    float d=depths.read(xy).x;
    if (v.style.y<0.f) return d>0.f?0.f:1.f;
    if (d<=.0001f) return v.style.y;
    float2 st=(float2(xy)+.5f)/float2(normals.get_width(),normals.get_height());
    float2 uv=st*float2(2,-2)+float2(-1,1);
    float3 p=ws(uv,v,d), toEye=normalize(ws(uv,v,0.f)-ws(uv,v,1.f));
    float3 n=normalize(normals.read(xy).xyz);
    if(dot(n,toEye)<0.f)n=-n;
    float shade=shadowAt(p+n*.00021f,n,float2(xy),false,v,sm);
    float ao=occlusion(int2(xy),p,n,d,v,depths);
    float key=saturate(dot(n,v.key.xyz)*.88f+.12f);
    float fill=saturate(dot(n,normalize(v.right.xyz*.96f+float3(0.,0.,.24)+toEye*.35f)));
    float light=.128f+.094f*(.5f+.5f*n.z)+.185f*fill+.735f*key*(.17f+.83f*shade);
    // A separate diagnostic export carries achromatic densities on actual
    // eye vertices. Plain clay stays at exactly one and has no specular.
    float value=normals.read(xy).a;
    float gloss=0.f;
    if(value<0.f){
        // Low studio card reflected by the curved eye. It can pass behind
        // a lid, unlike a white marking attached to the pupil.
        float3 bounce=normalize(v.right.xyz*(-.338f)-v.forward.xyz+v.up.xyz*.239f);
        float3 card=normalize(bounce+toEye);
        float3 soft=normalize(v.right.xyz*.536f-v.forward.xyz+v.up.xyz*.085f+toEye);
        float keyDot=saturate(dot(n,card));
        gloss=(1.76f*pow(keyDot,1320.f)+.19f*pow(keyDot,81.f)
               +.50f*pow(saturate(dot(n,soft)),2050.f))*(.81f+.19f*shade);
    }
    return pow(saturate(.64f*light*ao*abs(value)+gloss),1.f/2.2f);
}
