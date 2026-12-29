// The facial render pass uses the same VAOs as the height room. Actor-local
// studio lights and the floor-wide material controls are deliberately separate.
const faceVertex=`#version 300 es
layout(location=0) in vec3 P;
layout(location=1) in vec3 N;
layout(location=2) in vec3 K;
layout(location=3) in vec3 paint;
layout(location=4) in vec3 fiber;
layout(location=7) in vec3 bindPoint;
layout(location=8) in vec2 rootLayer;
uniform vec4 rootInk;
out float browCoverage;
uniform vec3 R,U,B,centre;
uniform vec4 lens,clip;
uniform mat3 lightBasis;
uniform vec3 lightOrigin;
${hairVertex}
out vec3 normal,albedo,gray,tangent,shadowUV,basePoint,lookPoint;
void main(){
  normal=N;gray=K;tangent=fiber;
  lookPoint=vec3(bindPoint.x-lightOrigin.x,lightOrigin.z-bindPoint.z,bindPoint.y-lightOrigin.y)*1000.;
  basePoint=groomed(P,normal,tangent);
  vec3 q=basePoint-centre;
  browCoverage=rootLayer.y;
  albedo=pow(clamp(mix(paint,rootInk.rgb,rootLayer.x),.001,1.),vec3(2.2));
  vec3 l=lightBasis*(basePoint-lightOrigin);
  shadowUV=vec3(l.xy/.72+.5,.5-l.z/1.35);
  float z=lens.z-dot(q,B),w=mix(1.,z,lens.w),k=mix(1.,lens.z,lens.w);
  gl_Position=vec4(dot(q,R)*lens.x*k,dot(q,U)*lens.y*k,
      mix((z-clip.x)*clip.z-1.,clip.w*z-clip.z*clip.x*clip.y,lens.w),w);
}`;
const faceFragment=`#version 300 es
precision highp float;
precision highp sampler2D;
in vec3 normal,albedo,gray,tangent,shadowUV,basePoint,lookPoint;
in float browCoverage;
out vec4 pix;
uniform vec3 B,L;
uniform vec4 lamps;
uniform vec4 surface;
uniform vec4 env,world;
uniform int material;
uniform sampler2D shadowTex;
uniform float split;
${lookGLSL}
float visibility(float dotNL){
  if(any(lessThan(shadowUV,vec3(.001))) || any(greaterThan(shadowUV,vec3(.999))))return 1.;
  float part=0.,bias=.00078+.00110*(1.-max(0.,dotNL));
  for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
    float z=texture(shadowTex,shadowUV.xy+vec2(float(i),float(j))/1024.).r;
    part+=step(shadowUV.z-bias,z);
  }
  return mix(1.,.33+.67*part/9.,world.z);
}
vec3 film(vec3 c){c=max(c,vec3(0.));return clamp((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14),0.,1.);}
void main(){
  bool left=gl_FragCoord.x<split;
  bool painted=surface.x>.5&&!left, lit=surface.y>.5&&!left;
  bool skin=material==1,eye=material==2,hair=material==3,metal=material==4;
  vec3 N=normalize(normal);if(dot(N,B)<-.12)N=-N;
  vec3 base=painted?albedo:gray*.62;
  if(!painted && !eye && material!=6)base=vec3(hair?.36:.47);
  float dew=0.;
  if(painted)base=applyLookAt(base,lookPoint,material,dew,browCoverage);
  if(material==8){
    float plane=dot(normalize(normal),normalize(vec3(.5,.75,-.58)));
    vec3 v=vec3(.46,.57,.63)+vec3(.184)*smoothstep(.08,.53,plane)+vec3(.117)*smoothstep(.61,.81,plane);
    float hairs=bodyFuzz(vec3(basePoint.x,-basePoint.z,basePoint.y)*1000.);
    pix=vec4(v*(1.-.41*hairs),1.);return;
  }
  vec3 key=lit?L:normalize(vec3(.61,.73,-.82));
  vec3 bounce=normalize(vec3(-.77,.20,-.66)),back=normalize(vec3(-.58,.63,.63));
  float f=dot(N,key),shade=lit?visibility(f):1.;
  float roll=skin && painted?.22*surface.w*env.w:0.;
  float diffuse=clamp((f+roll)/(1.+roll),.0,1.);
  float side=max(0.,dot(N,bounce)),rim=pow(max(.0,dot(N,back)),1.5);
  float edge=pow(1.-clamp(dot(N,B),0.,1.),3.);
  vec3 warm=vec3(1.+.24*lamps.w,1.,1.-.29*lamps.w);
  vec3 direct=warm*diffuse*shade*(lit?lamps.x:1.);
  vec3 fill=vec3(.72,.83,1.)*(.43*side+.11)*(lit?lamps.y:.67);
  vec3 wrap=vec3(.88,.27,.14)*roll*min(.23,1.-diffuse);
  vec3 ambient=vec3(.175,.173,.186)*(.90+.10*N.y);
  vec3 reflectance=vec3(.84,.9,1.)*(.12+.88*edge)*rim*world.w*(lit?lamps.z:.64);
  vec3 H=normalize(B+key);
  float rough=clamp((eye?.19:hair?.36:metal?.31:skin?.51:.72)+(env.x-.5)*.58,.12,.96);
  rough=clamp(rough-.21*dew,.12,.96);
  float spec=pow(max(.0,dot(H,N)),2./(rough*rough*rough*rough))*shade;
  vec3 c=base*(ambient+direct+fill+wrap+reflectance);
  float keyPower=lit?lamps.x:1.;
  if(hair && painted){
    vec3 T=length(tangent)>.12?normalize(tangent):normalize(cross(N,vec3(.07,.94,.31)));
    // Two longitudinal lobes shifted about the real root-to-tip tangent.
    float h=dot(T,H);
    float lobe=(h+.095)/(.087+.22*rough);float primary=exp(-lobe*lobe);
    lobe=(h-.22)/(.14+.32*rough);float secondary=exp(-lobe*lobe);
    vec3 glint=vec3(.084,.078,.079)*primary+sqrt(base)*.31*secondary;
    c+=glint*keyPower*surface.z*shade*(.22+.78*diffuse)*env.y + reflectance*.27*surface.z;
  }else{
    c+=vec3(eye?.49:metal?.41:skin?.035:.017)*spec*env.y*keyPower;
    if(eye){
      c+=.20*base+vec3(.012,.011,.011);
      vec3 a=normalize(B+normalize(vec3(.33,.23,-.92)));
      c+=vec3(1.,.96,.89)*pow(max(dot(a,N),0.),1020.)*.92*env.y;
    }
    if(metal)c+=edge*base*.29;
  }
  c+=edge*.034*env.y+vec3(.119,.10,.096)*dew*spec;
  if(painted)c=film(c*(skin?.98:.91));
  if(split>0. && abs(gl_FragCoord.x-split)<1.2)c=vec3(.96);
  pix=vec4(pow(max(c,vec3(.0009)),vec3(1./2.2)),1.);
}`;
const castVS=`#version 300 es
layout(location=0) in vec3 P;
uniform mat3 lightBasis;
uniform vec3 lightOrigin;
${hairVertex}
void main(){vec3 a=vec3(0.),b=vec3(0.);vec3 q=lightBasis*(groomed(P,a,b)-lightOrigin);gl_Position=vec4(q.xy*(2./.72),-q.z*(2./1.35),1.);}`;
const castFS=`#version 300 es
precision highp float;
void main(){}`;
const cross3=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const norm3=v=>v.map(x=>x/Math.hypot(...v));
function lightingProgram(g,vs,fs){
  const p=g.createProgram();
  for(const [type,text] of [[g.VERTEX_SHADER,vs],[g.FRAGMENT_SHADER,fs]]){
    const s=g.createShader(type);g.shaderSource(s,text);g.compileShader(s);
    if(!g.getShaderParameter(s,g.COMPILE_STATUS))throw Error('人物着色器 '+g.getShaderInfoLog(s));
    g.attachShader(p,s);g.deleteShader(s);
  }
  g.linkProgram(p);if(!g.getProgramParameter(p,g.LINK_STATUS))throw Error(g.getProgramInfoLog(p));
  return p;
}
function makeLight(g){
  const main=lightingProgram(g,faceVertex,faceFragment),cast=lightingProgram(g,castVS,castFS);
  const map=g.createTexture(),fbo=g.createFramebuffer();
  g.bindTexture(g.TEXTURE_2D,map);
  g.texImage2D(g.TEXTURE_2D,0,g.DEPTH_COMPONENT24,1024,1024,0,g.DEPTH_COMPONENT,g.UNSIGNED_INT,null);
  for(const k of [g.TEXTURE_MIN_FILTER,g.TEXTURE_MAG_FILTER])g.texParameteri(g.TEXTURE_2D,k,g.NEAREST);
  for(const k of [g.TEXTURE_WRAP_S,g.TEXTURE_WRAP_T])g.texParameteri(g.TEXTURE_2D,k,g.CLAMP_TO_EDGE);
  g.bindFramebuffer(g.FRAMEBUFFER,fbo);
  g.framebufferTexture2D(g.FRAMEBUFFER,g.DEPTH_ATTACHMENT,g.TEXTURE_2D,map,0);
  g.drawBuffers([g.NONE]);g.readBuffer(g.NONE);
  const ok=g.checkFramebufferStatus(g.FRAMEBUFFER)===g.FRAMEBUFFER_COMPLETE;
  g.bindFramebuffer(g.FRAMEBUFFER,null);g.bindTexture(g.TEXTURE_2D,null);
  if(!ok)throw Error('人物深度缓冲未就绪');
  let stamp='';
  function paint(target,c,layer,face,flags,near,far){
    const W=g.drawingBufferWidth,H=g.drawingBufferHeight;
    const [x,y,z,k,f,r,t,shine,wrap]=face.lamps;
    const env=window.FieldLight.values();
    const key=norm3([x-.24*(env.rake-.18),y-.58*(env.rake-.18),z+.08*(env.rake-.18)]),right=norm3(cross3(key,[0,1,0])),up=cross3(right,key);
    const matrix=[right[0],up[0],key[0],right[1],up[1],key[1],right[2],up[2],key[2]];
    const draw=(p,casting)=>{
      let n=0;
      const loc=s=>g.getUniformLocation(p,s);
      g.useProgram(p);g.uniform3fv(loc('lightOrigin'),face.origin);
      g.uniformMatrix3fv(loc('lightBasis'),false,matrix);
      g.activeTexture(g.TEXTURE3);g.bindTexture(g.TEXTURE_2D,face.comb);
      g.uniform1i(loc('comb'),3);g.uniform1i(loc('moveLocks'),face.moveLocks);
      g.vertexAttrib2f(5,0,0);
      if(!casting){
        setAppearance(g,p,face.look,face.info.eye,face.info.lip,face.info.width);
        g.uniform4fv(loc('rootInk'),face.info.rootInk);
        g.uniform3fv(loc('centre'),c.center);
        for(const d of ['R','U','B'])g.uniform3fv(loc(d),d==='R'?c.right:d==='U'?c.up:c.back);
        g.uniform4f(loc('clip'),near,far,2/(far-near),(far+near)/(far-near));
        g.uniform4f(loc('lens'),2*c.h/(c.w*c.span),2/c.span,c.dist,c.perspective?1:0);
        g.uniform3fv(loc('L'),key);g.uniform4f(loc('lamps'),k,f,r,t);
        g.uniform4f(loc('surface'),face.color,face.lit,shine,wrap);
        g.uniform4f(loc('env'),env.roughness,env.fresnel,env.ambient,env.scatter);
        g.uniform4f(loc('world'),env.rake,0,env.occlusion,env.rim);
        g.uniform1f(loc('split'),face.split?W*.5:0);
        g.activeTexture(g.TEXTURE2);g.bindTexture(g.TEXTURE_2D,map);g.uniform1i(loc('shadowTex'),2);
        g.vertexAttrib3f(2,1,1,1);g.vertexAttrib3f(4,0,0,0);
      }
      const partKind=loc('material');
      for(const part of layer.parts){
        if((!face.hair&&part.name.startsWith('Hair.'))||(flags.bareOuter.has(face.id)&&/^(Suit|Outfit)[.]/.test(part.name)))continue;
        if(!casting)g.uniform1i(partKind,flags.bareOuter.has(face.id)&&part.name==='Body'?8:part.material||0);
        g.bindVertexArray(part.vao);g.drawElements(g.TRIANGLES,part.count,part.type,0);n+=part.count/3;
      }
      g.bindVertexArray(null);return n;
    };
    const next=[face.id,face.generation,face.shape,face.side,...key,face.hair,flags.bareOuter.has(face.id)].join('|');
    if(face.lit && stamp!==next){
      g.bindFramebuffer(g.FRAMEBUFFER,fbo);g.viewport(0,0,1024,1024);
      g.clear(g.DEPTH_BUFFER_BIT);draw(cast,true);stamp=next;
    }
    g.bindFramebuffer(g.FRAMEBUFFER,target);g.viewport(...(face.region||[0,0,W,H]));
    const total=draw(main,false);
    g.activeTexture(g.TEXTURE3);g.bindTexture(g.TEXTURE_2D,null);
    g.activeTexture(g.TEXTURE2);g.bindTexture(g.TEXTURE_2D,null);g.activeTexture(g.TEXTURE0);
    return total;
  }
  return {paint};
}
