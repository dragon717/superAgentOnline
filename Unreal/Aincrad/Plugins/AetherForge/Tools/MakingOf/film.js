import {duration,shot,s,stride,TAU} from './timeline.js';
import {Bridge} from './bridge.js';
import {overlay,sourceMap} from './type.js';
const canvas=document.getElementById('picture'),ctx=canvas.getContext('2d',{alpha:false});
const scene=document.createElement('canvas'),W=1920,H=1080;
const args=new URLSearchParams(location.search);
const scale=Number(args.get('ss')||1);
scene.width=W*scale;scene.height=H*scale;
ctx.imageSmoothingEnabled=true;ctx.imageSmoothingQuality='high';
const gl=scene.getContext('webgl2',{alpha:false,antialias:true,preserveDrawingBuffer:true,powerPreference:'high-performance'});
const load=async (k,mode='text')=>{let r=await fetch(k);if(!r.ok)throw Error(k);return r[mode]()};
const cross=([a,b,c],[x,y,z])=>[b*z-c*y,c*x-a*z,a*y-b*x];
const unit=a=>a.map(v=>v/Math.max(Math.hypot(...a),1e-7));
const basis=(x,y,z)=>[x[0],y[0],z[0],x[1],y[1],z[1],x[2],y[2],z[2]];
const shader=(type,src)=>{let p=gl.createShader(type);gl.shaderSource(p,src);gl.compileShader(p);if(!gl.getShaderParameter(p,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(p));return p};
export function program(v,f){
 const a=gl.createProgram();
 gl.attachShader(a,shader(gl.VERTEX_SHADER,v));gl.attachShader(a,shader(gl.FRAGMENT_SHADER,f));gl.linkProgram(a);
 if(!gl.getProgramParameter(a,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(a));
 const uniforms={};
 for(let i=0;i<gl.getProgramParameter(a,gl.ACTIVE_UNIFORMS);i++){
    const item=gl.getActiveUniform(a,i),k=item.name;
    uniforms[k]=[gl.getUniformLocation(a,k),item.type]
 }
 return vals=>{
    gl.useProgram(a);
    for(let k in uniforms){
       const [l,type]=uniforms[k],v=vals[k];if(v===undefined)continue;
       if(type===gl.FLOAT)gl.uniform1f(l,v);
       else if(type===gl.FLOAT_VEC2)gl.uniform2fv(l,v);
       else if(type===gl.FLOAT_VEC3)gl.uniform3fv(l,v);
       else if(type===gl.FLOAT_VEC4)gl.uniform4fv(l,v);
       else if(type===gl.FLOAT_MAT3)gl.uniformMatrix3fv(l,false,v);
       else gl.uniform1i(l,v)
    }
 }
}
function texture(slot,repeat=false,smooth=false){
 let t=gl.createTexture();gl.activeTexture(gl.TEXTURE0+slot);gl.bindTexture(gl.TEXTURE_2D,t);
 for(let k of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])gl.texParameteri(gl.TEXTURE_2D,k,repeat?gl.REPEAT:gl.CLAMP_TO_EDGE);
 for(let k of [gl.TEXTURE_MIN_FILTER,gl.TEXTURE_MAG_FILTER])gl.texParameteri(gl.TEXTURE_2D,k,smooth?gl.LINEAR:gl.NEAREST);
 return t
}
const quad='#version 300 es\nout vec2 vert;void main(){vert=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);gl_Position=vec4(vert,.999999,1.);}';
function upload(raw,name){
 const [mark,n,m,b]=new Uint32Array(raw,0,4);
 if(mark!==0x31474d41||b!==80||raw.byteLength!==16+b*n+m*4)throw Error('Invalid '+name);
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);
 const buf=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,buf);
 gl.bufferData(gl.ARRAY_BUFFER,new Uint8Array(raw,16,b*n),gl.STATIC_DRAW);
 for(let [k,d,f,norm,off]of [[0,3,gl.FLOAT,0,0],[1,3,gl.FLOAT,0,12],[2,4,gl.UNSIGNED_BYTE,1,24],[3,2,gl.FLOAT,0,28],[4,3,gl.FLOAT,0,36],[5,4,gl.UNSIGNED_SHORT,0,48],[6,4,gl.SHORT,0,56],[7,4,gl.UNSIGNED_BYTE,1,64],[8,3,gl.FLOAT,0,68]]){
  gl.enableVertexAttribArray(k);
  if(k===5)gl.vertexAttribIPointer(k,d,f,b,off);else gl.vertexAttribPointer(k,d,f,!!norm,b,off)
 }
 gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,gl.createBuffer());
 gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,new Uint32Array(raw,16+b*n,m),gl.STATIC_DRAW);
 gl.bindVertexArray(null);
 return {vao,n,m,buf}
}
async function start(){
 const [v,f,night,d,wind,base,actor,portrait]=await Promise.all([
    load('actor.vert.glsl'),load('actor.frag.glsl'),load('sky.frag.glsl'),load('shot.json','json'),
    ...['wind.f32','base.mesh','actor.mesh','portrait.mesh'].map(k=>load(k,'arrayBuffer'))
 ]);
 const cast=[upload(base,'base'),upload(actor,'actor'),upload(portrait,'portrait')];
 const person=program(v,f),sky=program(quad,night),bridge=new Bridge(gl,program);
 texture(0);
 gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA32F,1540,121,0,gl.RGBA,gl.FLOAT,new Float32Array(wind));
 texture(1,true,true);
 let r=157189,random=()=>{r^=r<<13;r^=r>>>17;r^=r<<5;return r>>>24};
 let dots=new Uint8Array(256*256*4);for(let i=0;i<dots.length;i++)dots[i]=random();
 gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA8,256,256,0,gl.RGBA,gl.UNSIGNED_BYTE,dots);
 texture(2,true,true);
 gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,sourceMap(d));
 gl.generateMipmap(gl.TEXTURE_2D);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
 const shadow=texture(3),size=2048;
 gl.texImage2D(gl.TEXTURE_2D,0,gl.DEPTH_COMPONENT24,size,size,0,gl.DEPTH_COMPONENT,gl.UNSIGNED_INT,null);
 const fbo=gl.createFramebuffer();gl.bindFramebuffer(gl.FRAMEBUFFER,fbo);
 gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_2D,shadow,0);
 gl.drawBuffers([gl.NONE]);gl.readBuffer(gl.NONE);
 if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE)throw Error('shadow');
 const draw=t=>{
  const S=shot(t),g=S.g;
  const {focus,cam,right,up,key,span,lens,ax,ay}=S;
  const eye=focus.map((v,i)=>v+cam[i]*span*lens);
  const lightX=unit(cross([0,0,1],key)),lightY=unit(cross(key,lightX));
  const vals={...S,...g,view:basis(right,up,cam),lightView:basis(lightX,lightY,key),
    lampFocus:span<.91?focus:[0,0,.84],eye,look:focus,
    lens:[span,lens,span<.91?Math.min(6.,1.34/span):.914,1.],pivot:[2*ax-1,1-2*ay],
    shoot:S.tail,fold:S.hem,windFrame:S.moment,mood:(s(28.7,30.4,t)-s(30.47,31.13,t))*.76+.49*s(50,52,t),
    simulation:0,depthMap:3,randMap:1,wallMap:2,motion:g.moving,legL:g.A,legR:g.B,turn:g.twist,cycle:TAU*g.phase,drop:g.lower};
  const active=t<2.34?[1]:t<8.91?[0]:t<11.1?[0,1]:(t>=11.27&&t<14.78||t>=24.53&&t<30.52)?[2]:[1];
  const render=pass=>{
     for(let index of active){
        let a=cast[index];vals.layer=index?1:0;vals.pass=pass;
        person(vals);gl.bindVertexArray(a.vao);gl.drawElements(gl.TRIANGLES,a.m,gl.UNSIGNED_INT,0)
     }
     gl.bindVertexArray(null)
  };
  gl.clearDepth(1);gl.enable(gl.DEPTH_TEST);gl.depthMask(true);gl.disable(gl.BLEND);gl.depthFunc(gl.LESS);
  gl.activeTexture(gl.TEXTURE3);gl.bindTexture(gl.TEXTURE_2D,null);
  gl.bindFramebuffer(gl.FRAMEBUFFER,fbo);gl.viewport(0,0,size,size);gl.clear(gl.DEPTH_BUFFER_BIT);
  render(1);
  gl.activeTexture(gl.TEXTURE3);gl.bindTexture(gl.TEXTURE_2D,shadow);
  gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.viewport(0,0,scene.width,scene.height);
  gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);gl.disable(gl.DEPTH_TEST);
  sky(vals);gl.drawArrays(gl.TRIANGLES,0,3);gl.enable(gl.DEPTH_TEST);
  if(t>41.61)bridge.draw(vals,true);
  if(span>1.43&&eye[2]>.02&&t>2.4){
    gl.enable(gl.BLEND);gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);
    render(2);gl.disable(gl.BLEND)
  }
  gl.clear(gl.DEPTH_BUFFER_BIT);
  if(t>41.61)bridge.draw(vals,false);
  if(t>34.46&&t<37.96){
    const old={...vals};
    let spacing=.347*(s(34.46,35.02,t)-s(37.47,37.96,t));
    for(let dir of [-1,1]){
       let q=stride(t+dir*.192);
       Object.assign(vals,q,{drop:q.lower,cycle:TAU*q.phase,legL:q.A,legR:q.B,turn:q.twist,
           pivot:[old.pivot[0]+spacing*dir,old.pivot[1]]});
       render(3)
    }
    gl.clear(gl.DEPTH_BUFFER_BIT);Object.assign(vals,old)
  }
  if(t<1.80)ctx.drawImage(scene,0,0,W,H);
  if(t<1.80||t>=2.34)render(0);
  const error=gl.getError();if(error)throw Error('WebGL '+error+' at '+t);
  if(t>=1.80)ctx.drawImage(scene,0,0,W,H);overlay(ctx,S,d,scene)
 };
 window.characterFrame=draw;window.characterDuration=duration;document.querySelector('#status').textContent='';
 let zero=+(args.get('time')||0);draw(zero);window.characterReady=true;
 if(args.has('play')){
    const start=performance.now();
    let play=()=>{let el=zero+(performance.now()-start)/1e3;draw(Math.min(54.99,el));if(el<duration)requestAnimationFrame(play)};
    requestAnimationFrame(play)
 }
}
start().catch(e=>{console.error(e);document.querySelector('#status').textContent=String(e);window.problems?.push(String(e))})
