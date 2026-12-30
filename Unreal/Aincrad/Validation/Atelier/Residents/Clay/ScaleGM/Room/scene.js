// A compact, read-only GLB path for the studio's indexed, world-space surfaces.
// Orthographic and perspective share the same camera basis and metric layout.
import {stride} from './stride.js';
import {lookGLSL,setAppearance} from './portrait.js';
export const vadd=(a,b)=>a.map((x,k)=>x+b[k]), sub=(a,b)=>a.map((x,k)=>x-b[k]), mul=(a,k)=>a.map(x=>x*k);
export const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
export function turn(v,a) {const co=Math.cos(a),si=Math.sin(a);return [v[0]*co+v[2]*si,v[1],v[2]*co-v[0]*si]}
export function basis(c) {
 const sy=Math.sin(c.yaw),cy=Math.cos(c.yaw),se=Math.sin(c.el),ce=Math.cos(c.el);
 const right=[-cy,0,-sy],up=[-sy*se,ce,cy*se],back=[sy*ce,se,-cy*ce];
 return {right,up,back};
}
export function project(v,c) {
 const d=sub(v,c.center),z=c.dist-dot(d,c.back),scale=(c.h/c.span)*(c.perspective?c.dist/Math.max(z,.001):1);
 return [c.w*.5+dot(d,c.right)*scale,c.h*.5-dot(d,c.up)*scale,z];
}
const vert=`#version 300 es
layout(location=0) in vec3 P;
layout(location=1) in vec3 N;
layout(location=2) in vec3 K;
layout(location=6) in vec3 dye;
layout(location=7) in vec4 bones;
layout(location=8) in vec4 weights;
uniform highp sampler2D joints;
uniform bool walking;
mat4 bone(int k){
 return mat4(texelFetch(joints,ivec2(0,k),0),texelFetch(joints,ivec2(1,k),0),
             texelFetch(joints,ivec2(2,k),0),texelFetch(joints,ivec2(3,k),0));
}
uniform vec3 R,U,B,origin,base;
uniform vec2 turn;
uniform vec4 lens,clip;
uniform float tint;
uniform bool colored,neutral;
out vec3 n;
out vec3 color,localPoint;
vec3 spin(vec3 v){return vec3(v.x*turn.x+v.z*turn.y,v.y,v.z*turn.x-v.x*turn.y);}
void main(){
 localPoint=P;
 vec3 v=P,axis=N;
 if(walking){
   mat4 skin=bone(int(bones.x))*weights.x;
   for(int i=1;i<4;i++)if(weights[i]>0.)skin+=bone(int(bones[i]))*weights[i];
   v=(skin*vec4(P,1.)).xyz;
   axis=normalize(mat3(skin)*N);
 }
 vec3 p=spin(v)+base-origin;
 vec3 normal=spin(axis);
 n=vec3(dot(R,normal),dot(U,normal),dot(B,normal));
 color=neutral?vec3(.59):colored?pow(max(dye,vec3(.001)),vec3(2.2)):K*tint;
 float z=lens.z-dot(p,B);
 float w=mix(1.,z,lens.w);
 float k=mix(1.,lens.z,lens.w);
 gl_Position=vec4(dot(p,R)*lens.x*k,dot(p,U)*lens.y*k,
    mix((z-clip.x)*clip.z-1.,clip.w*z-clip.z*clip.x*clip.y,lens.w),w);
}`;
const frag=`#version 300 es
precision highp float;
in vec3 n;
in vec3 color,localPoint;
uniform vec3 eyeCentre;
uniform int surfaceKind;
${lookGLSL}
uniform vec4 finishLight,skyLight;
uniform vec2 depthLight;
out vec4 pix;
void main(){
 vec3 v=normalize(n);
 if(v.z<-.08)v=-v;
 float mainLight=max(0.,dot(v,normalize(vec3(-.63,.86-.72*(skyLight.x-.18),.58))));
 float rim=pow(1.-clamp(v.z,0.,1.),2.9);
 float sky=clamp(v.y*.46+.5,0.,1.);
 float edge=pow(max(0.,dot(v,normalize(vec3(.68,.52,-.31)))),3.);
 float spec=pow(max(0.,dot(v,normalize(vec3(-.38,.46,.92)))),mix(52.,5.,finishLight.x))*finishLight.y;
 vec3 lum=vec3(.118,.14,.15)+vec3(.107,.137,.165)*sky
        +vec3(.685,.646,.592)*mainLight+vec3(.24,.28,.31)*edge;
 lum*=1.+.23*(1.-skyLight.z)*(1.-mainLight);
 lum+=vec3(.055,.031,.018)*(finishLight.w-1.)*(1.-mainLight);
 vec3 baseColour=color;
 float gloss=0.;
 if(surfaceKind>0){
    vec3 q=localPoint-eyeCentre;
    baseColour=applyLook(color,vec3(q.x,-q.z,q.y)*1000.,surfaceKind,gloss);
 }
 if(surfaceKind==-1)baseColour*=1.-.44*bodyFuzz(vec3(localPoint.x,-localPoint.z,localPoint.y)*1000.);
 vec3 result=lum*baseColour+.046*spec+.044*rim*skyLight.w+gloss*(.13*spec+.014);
 result=mix(result,vec3(.64,.74,.77),min(.38,.042*depthLight.y*depthLight.x));
 pix=vec4(pow(max(result,vec3(.005)),vec3(.454545)),1.);
}`;
const quad=`#version 300 es
out vec2 uv;
void main(){uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(uv*2.-1.,0.,1.);}`;
const finish=`#version 300 es
precision highp float;
precision highp sampler2D;
uniform sampler2D beauty;
uniform sampler2D depthMap;
uniform vec2 cell;
uniform vec4 limits;
uniform vec2 surfaceAO;
in vec2 uv;
out vec4 color;
float linearD(vec2 p){
 float z=texture(depthMap,p).r;
 return mix(mix(limits.x,limits.y,z),limits.x*limits.y/(limits.y-z*(limits.y-limits.x)),limits.w);
}
void main(){
 vec4 inputColor=texture(beauty,uv);if(inputColor.a<.5){color=vec4(0.);return;}
 float d=linearD(uv); float occ=0.;float line=0.;
 for(int i=0;i<16;i++){
   float x=float(i);
   vec2 dir=vec2(cos(x*2.39996),sin(x*2.39996));
   vec2 ofs=dir*cell*(1.3+x*x*.057);
   float left=d-linearD(uv-ofs),right=d-linearD(uv+ofs);
   float q=(left+right)*.5/limits.z;
   if(q>.0)occ+=smoothstep(.00045,.011,q)*(1.-smoothstep(.018,.086,q));
   if(i<5)line+=smoothstep(.0006,.0095,max(left,right)/limits.z);
 }
 color=vec4(inputColor.rgb*clamp(1.-.041*occ*surfaceAO.x-.045*line*surfaceAO.y,.42,1.),1.);
}`;
export class Studio {
 constructor(canvas){
  const gl=this.gl=canvas.getContext('webgl2',{alpha:true,antialias:false,preserveDrawingBuffer:true,premultipliedAlpha:false});
  if(!gl)throw Error('需要支持 WebGL 2 的浏览器，请用本机 Safari 打开。');
  const compile=(type,text)=>{
   let s=gl.createShader(type);gl.shaderSource(s,text);gl.compileShader(s);
   if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(s));return s
  };
  const make=(v,f)=>{
   const a=gl.createProgram();gl.attachShader(a,compile(gl.VERTEX_SHADER,v));gl.attachShader(a,compile(gl.FRAGMENT_SHADER,f));gl.linkProgram(a);
   if(!gl.getProgramParameter(a,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(a));return a
  };
  this.program=make(vert,frag);this.finish=make(quad,finish);
  this.fbo=gl.createFramebuffer();this.data=new Map();this.tex=[];
 }
 resize(w,h) {
  const g=this.gl;
  g.bindFramebuffer(g.FRAMEBUFFER,this.fbo);
  for(let t of this.tex)g.deleteTexture(t);
  this.tex=[];
  for(let depth of [false,true]){
   let t=g.createTexture();this.tex.push(t);g.bindTexture(g.TEXTURE_2D,t);
   for(let pname of [g.TEXTURE_MIN_FILTER,g.TEXTURE_MAG_FILTER])g.texParameteri(g.TEXTURE_2D,pname,g.NEAREST);
   for(let pname of [g.TEXTURE_WRAP_S,g.TEXTURE_WRAP_T])g.texParameteri(g.TEXTURE_2D,pname,g.CLAMP_TO_EDGE);
   g.texImage2D(g.TEXTURE_2D,0,depth?g.DEPTH_COMPONENT24:g.RGBA8,w,h,0,depth?g.DEPTH_COMPONENT:g.RGBA,depth?g.UNSIGNED_INT:g.UNSIGNED_BYTE,null);
   g.framebufferTexture2D(g.FRAMEBUFFER,depth?g.DEPTH_ATTACHMENT:g.COLOR_ATTACHMENT0,g.TEXTURE_2D,t,0);
  }
  if(g.checkFramebufferStatus(g.FRAMEBUFFER)!==g.FRAMEBUFFER_COMPLETE)throw Error('图形缓冲区不可用');
  g.bindFramebuffer(g.FRAMEBUFFER,null);
 }
 remove(id){
  const gl=this.gl,blocks=this.data.get(id);
  if(!blocks)return;
  for(let part of blocks.parts){gl.deleteVertexArray(part.vao);part.buffers.forEach(b=>gl.deleteBuffer(b))}
  blocks.gait?.dispose();
  this.data.delete(id);
 }
 upload(id,buf,version,meta){
  const gl=this.gl,dv=new DataView(buf);
  if(dv.getUint32(0,true)!==0x46546c67||dv.getUint32(4,true)!==2||dv.getUint32(8,true)!==buf.byteLength)throw Error(id+' GLB 头不完整');
  const n=dv.getUint32(12,true),d=JSON.parse(new TextDecoder().decode(new Uint8Array(buf,20,n))),offset=28+n;
  const preview=meta.rigGlb&&version===meta.folder+'/'+meta.rigGlb;
  if(!preview&&d.nodes.some(k=>k.scale||k.matrix||k.rotation||k.translation))throw Error(id+' 须先把节点变换写入顶点');
  const array=i=>{
   let a=d.accessors[i],v=d.bufferViews[a.bufferView],cols={SCALAR:1,VEC3:3,VEC4:4,MAT4:16}[a.type];
   let Cls=({5126:Float32Array,5125:Uint32Array,5123:Uint16Array})[a.componentType];
   if(!Cls||!cols||v.byteStride)throw Error('未支持的顶点格式 '+id);
   return new Cls(buf,offset+(v.byteOffset||0)+(a.byteOffset||0),a.count*cols);
  };
  let floor=Infinity,ceiling=-Infinity,crown=-Infinity,tipL=Infinity,tipR=-Infinity;
  let withers=Infinity;const marker=meta.shoulderPointMm;
  for(const mesh of d.meshes)for(const prim of mesh.primitives){
    if(mesh.name?.startsWith('Outfit.'))continue;
    const pts=array(prim.attributes.POSITION),head=mesh.name==='Head'||(meta.kind==='monster'&&mesh.name==='Hide');
    const body=meta.kind==='hero'?mesh.name==='Hands':meta.kind==='monster'?['Nail','Finger'].includes(mesh.name):mesh.name==='Body';
    // The boar's measurement is a point on the continuous pelt, not a named
    // vertex. Intersect that vertical measuring line with its exported faces.
    if(meta.kind==='wildlife'&&marker){
      const index=array(prim.indices);
      for(let j=0;j<index.length;j+=3){
        let a=3*index[j],b=3*index[j+1],c=3*index[j+2];
        const x=marker[0]/1000,z=marker[2]/1000;
        const px=pts[a],pz=pts[a+2],ux=pts[b]-px,uz=pts[b+2]-pz,vx=pts[c]-px,vz=pts[c+2]-pz;
        const D=ux*vz-vx*uz;if(Math.abs(D)<1e-13)continue;
        const u=((x-px)*vz-(z-pz)*vx)/D,v=((z-pz)*ux-(x-px)*uz)/D;
        if(u>=-1e-5&&v>=-1e-5&&u+v<=1.00001){
          const yy=1000*(pts[a+1]*(1-u-v)+pts[b+1]*u+pts[c+1]*v);
          withers=Math.min(withers,Math.abs(yy-marker[1]));
        }
      }
    }
    for(let k=0;k<pts.length;k+=3){
       const x=pts[k]*1000,y=pts[k+1]*1000,z=pts[k+2]*1000;
       floor=Math.min(floor,y);ceiling=Math.max(ceiling,y);
       if(head)crown=Math.max(crown,y);
       if(body){tipL=Math.min(tipL,x);tipR=Math.max(tipR,x)}
       if(marker&&Math.abs(x-marker[0])<10&&Math.abs(z-marker[2])<10){
          withers=Math.min(withers,Math.hypot(x-marker[0],y-marker[1],z-marker[2]));
       }
    }
  }
  const measures=[floor-meta.boundsMm.min[1],ceiling-meta.topMm,ceiling-floor-meta.topMm];
  if(meta.pose==='T')measures.push(crown-floor-meta.heightMm);
  if(meta.pose==='T'&&meta.spanMm)measures.push(tipR-tipL-meta.spanMm);
  if(marker)measures.push(withers);
  let deviation=Math.max(...measures.map(Math.abs));
  const previous=this.data.get(id);
  if(previous)deviation=Math.max(deviation,Math.abs(floor-previous.floor),Math.abs(ceiling-previous.ceiling),
      ...(meta.pose==='T'?[Math.abs(crown-previous.crown),Math.abs(tipR-previous.tipR),Math.abs(tipL-previous.tipL)]:[]));
  if(!Number.isFinite(deviation)||deviation>5)throw Error(id+' 的关键点偏差 '+deviation.toFixed(2)+' mm，超出 5 mm，保留原模型');
  const gait=preview?stride(gl,d,array):null;
  this.remove(id);
  const parts=[];let tri=0;
  for(let mesh of d.meshes)for(let p of mesh.primitives){
   if(p.mode!=null&&p.mode!==4)throw Error('需要三角网格 '+id);
   const attr=p.attributes,vao=gl.createVertexArray(),buffers=[];
   gl.bindVertexArray(vao);
   const send=(target,bytes)=>{
    const b=gl.createBuffer();buffers.push(b);gl.bindBuffer(target,b);gl.bufferData(target,bytes,gl.STATIC_DRAW);
   }
   for(let [i,key] of ['POSITION','NORMAL','COLOR_0'].entries()){
    if(attr[key]==null)continue;
    const a=array(attr[key]);send(gl.ARRAY_BUFFER,a);gl.enableVertexAttribArray(i);
    gl.vertexAttribPointer(i,d.accessors[attr[key]].type==='VEC4'?4:3,gl.FLOAT,false,0,0);
   }
   if(gait)for(const [slot,key,type] of [[7,'JOINTS_0',gl.UNSIGNED_SHORT],[8,'WEIGHTS_0',gl.FLOAT]]){
     send(gl.ARRAY_BUFFER,array(attr[key]));
     gl.enableVertexAttribArray(slot);
     gl.vertexAttribPointer(slot,4,type,false,0,0);
   }
   const arrayIx=array(p.indices);send(gl.ELEMENT_ARRAY_BUFFER,arrayIx);tri+=arrayIx.length/3;
   let l=d.materials?.[p.material]?.pbrMetallicRoughness?.baseColorFactor?.[0]??.64;
   // Only the focused resident's dynamic surfaces need a CPU rest copy.
   const moving=meta.kind==='npc'&&version===meta.folder+'/'+meta.glb&&/^(Body$|Suit[.]|Outfit[.])/.test(mesh.name);
   const bend=moving&&/[.](Hem|Cape|Overlap|Apron|Blouse|Tunic)$/.test(mesh.name);
   const rest=moving?array(attr.POSITION).slice():null;
   const restNormal=bend?array(attr.NORMAL).slice():null;
   const triangles=bend?arrayIx.slice():null;
   const isFace=meta.kind==='npc'&&version===meta.folder+'/'+meta.glb&&mesh.name.startsWith('Head');
   const baseFace=isFace?array(attr.POSITION).slice():null;
   const baseN=mesh.name==='Head'&&isFace?array(attr.NORMAL).slice():null;
   const faceTriangles=baseN?arrayIx.slice():null;
   parts.push({name:mesh.name||'',vao,buffers,rest,restNormal,triangles,points:d.accessors[attr.POSITION].count,baseFace,baseN,faceTriangles,count:arrayIx.length,tint:l,type:arrayIx instanceof Uint16Array?gl.UNSIGNED_SHORT:gl.UNSIGNED_INT});
   gl.bindVertexArray(null);
  }
  this.data.set(id,{parts,tri,version,gait,fileBytes:buf.byteLength,deviation,floor,ceiling,crown,tipR,tipL});
 }
 // High detail uses the same vertex colours as the portrait pass. The
 // overview is independently decimated: use the part mean, never index the
 // full mesh by a low-detail vertex number. Slot 6 survives portrait cleanup.
 colorize(id,layer,raw,full){
   if(this.data.get(id)!==layer||layer.colored)return;
   const gl=this.gl,n=new DataView(raw).getUint32(0,true);
   if(!n||n>65536||n%4)throw Error('材质数据头无效');
   const meta=JSON.parse(new TextDecoder().decode(new Uint8Array(raw,4,n)));
   if(meta.code!==id||(full&&meta.size!==layer.fileBytes))throw Error('材质与模型版本不一致');
   layer.appearance={origin:meta.origin,eye:meta.eye,lip:meta.lip,width:meta.width};
   const records=new Map(meta.parts.map(r=>[r.name,r]));
   const bound=layer.parts.map(p=>{
     const r=records.get(p.name);
     if(!r||r.count<1||(full&&r.count!==p.points))throw Error('材质缺少分件 '+p.name);
     p.material=r.material;return [p,new Uint8Array(raw,4+n+r.rgb,3*r.count)];
   });
   for(const [part,bytes] of bound){
     if(full){
       const buffer=gl.createBuffer();
       part.buffers.push(buffer);gl.bindVertexArray(part.vao);
       gl.bindBuffer(gl.ARRAY_BUFFER,buffer);gl.bufferData(gl.ARRAY_BUFFER,bytes,gl.STATIC_DRAW);
       gl.enableVertexAttribArray(6);gl.vertexAttribPointer(6,3,gl.UNSIGNED_BYTE,true,0,0);
     }else{
       const mean=new Float32Array(3);
       for(let k=0;k<bytes.length;k+=3){
         mean[0]+=bytes[k];mean[1]+=bytes[k+1];mean[2]+=bytes[k+2];
       }
       part.meanDye=mean.map(v=>v/(bytes.length*85));
     }
   }
   gl.bindVertexArray(null);gl.bindBuffer(gl.ARRAY_BUFFER,null);
   layer.colored=true;
 }
 draw(c,rows,flags){
  const gl=this.gl,p=this.program,W=gl.drawingBufferWidth,H=gl.drawingBufferHeight;
  gl.viewport(0,0,W,H);gl.bindFramebuffer(gl.FRAMEBUFFER,this.fbo);
  gl.clearColor(0,0,0,0);gl.enable(gl.DEPTH_TEST);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
  gl.useProgram(p);
  const loc=k=>gl.getUniformLocation(p,k);
  gl.uniform1i(loc('joints'),5);
  gl.uniform3fv(loc('origin'),c.center);
  for (let [u,v] of [['R',c.right],['U',c.up],['B',c.back]])gl.uniform3fv(loc(u),v);
  let near=c.perspective?Math.max(.0075,c.span/1800):.01,far=c.dist+500,cs=2/(far-near);
  gl.uniform4f(loc('clip'),near,far,cs,(far+near)/(far-near));
  gl.uniform4f(loc('lens'),2*c.h/(c.span*c.w),2/c.span,c.dist,c.perspective?1:0);
  gl.vertexAttrib3f(2,1.,1.,1.);
  const env=window.FieldLight.values();
  gl.uniform4f(loc('finishLight'),env.roughness,env.fresnel,env.ambient,env.scatter);
  gl.uniform4f(loc('skyLight'),env.rake,0,env.occlusion,env.rim);
  gl.uniform2f(loc('depthLight'),Math.max(0.,Math.log2(Math.max(1,c.span/4))),env.air);
  let triangles=0;
  if(flags.portrait)triangles=flags.portrait.draw(this.fbo,c,flags,near,far);
  else for(let row of rows){
    const layer=this.data.get(row.id);if(!layer)continue;
    if(this.hairTrial?.id===row.id){
      triangles+=this.hairTrial.paint(this.fbo,c,row,flags,near,far);
      gl.useProgram(p);gl.vertexAttrib3f(2,1.,1.,1.);
      continue;
    }
    const gait=flags.walk?.id===row.id&&layer.gait;
    gl.uniform1i(loc('walking'),!!gait);
    if(gait)gait.draw(flags.walk.time);
    const dyed=!!(flags.colored&&layer.colored&&row.kind==='npc');
    gl.uniform1i(loc('neutral'),!flags.colored&&(row.kind==='hero'||row.kind==='monster'));

    const a=layer.appearance;
    if(a){
      setAppearance(gl,p,flags.lookFor?.(row.id),a.eye,a.lip,a.width);
      gl.uniform3fv(loc('eyeCentre'),a.origin);
    }
    gl.uniform3fv(loc('base'),row.pos);
    gl.uniform2f(loc('turn'),Math.cos(row.rot),Math.sin(row.rot));
    for(let part of layer.parts){
      if((flags.bareOuter.has(row.id)&&/^(Suit|Outfit)[.]/.test(part.name))||(!flags.hair&&part.name.startsWith('Hair.'))||(flags.body&&(part.name.startsWith('Ruins.')||part.name.startsWith('Spines.'))))continue;
      const body=part.name==='Body';
      gl.uniform1i(loc('surfaceKind'),dyed?(body?(flags.bareOuter.has(row.id)?-1:0):part.material||0):0);
      gl.uniform1i(loc('colored'),dyed&&!(flags.bareOuter.has(row.id)&&part.name==='Body'));
      if(dyed&&part.meanDye)gl.vertexAttrib3fv(6,part.meanDye);
      gl.bindVertexArray(part.vao);gl.uniform1f(loc('tint'),part.tint);gl.drawElements(gl.TRIANGLES,part.count,part.type,0);triangles+=part.count/3;
    }
  }
  gl.bindVertexArray(null);gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.disable(gl.DEPTH_TEST);
  gl.useProgram(this.finish);
  let get=k=>gl.getUniformLocation(this.finish,k);
  gl.uniform4f(get('limits'),near,far,c.span,c.perspective?1:0);
  gl.uniform2f(get('surfaceAO'),env.ambient,env.contact/.65);
  gl.uniform2f(get('cell'),1/W,1/H);
  for(let i=0;i<2;i++){
    gl.activeTexture(gl.TEXTURE0+i);gl.bindTexture(gl.TEXTURE_2D,this.tex[i]);
    gl.uniform1i(get(i?'depthMap':'beauty'),i);
  }
  gl.drawArrays(gl.TRIANGLES,0,3);
  return triangles;
 }
}
