// AF keeps the authoritative recipe. A transform-feedback vertex pass
// produces a local-space position and normal delta plus a visual mask.
// Render, depth and orbit reuse the same GPU results until the next edit.
let programSource;
const programs=new WeakMap();
async function pipeline(g,rows){
 if(programs.has(g))return programs.get(g);
 const names=Object.values(rows).flatMap(x=>x[1].map(r=>r[0]));
 if(names.length!==50||new Set(names).size!==names.length)throw Error('面部参数表与着色器不匹配');
 if(!programSource)programSource=fetch('/residents/sculpt.vert').then(r=>{
    if(!r.ok)throw Error('无法载入形变着色器');return r.text()
 });
 const source=(await programSource).replace(/AF_(VALUE|BASE)\(([a-zA-Z]\w*)\)/g,(_,symbol,name)=>{
    const i=names.indexOf(name);if(i<0)throw Error('无法识别 AF 参数 '+name);
    return 'controls['+i+']'+(symbol==='BASE'?'.x':'[key]')
 });
 const shader=(kind,code)=>{
    const s=g.createShader(kind);g.shaderSource(s,code);g.compileShader(s);
    if(!g.getShaderParameter(s,g.COMPILE_STATUS))throw Error('GLSL '+g.getShaderInfoLog(s));
    return s
 };
 const p=g.createProgram();
 for(const s of [shader(g.VERTEX_SHADER,source),shader(g.FRAGMENT_SHADER,'#version 300 es\nprecision highp float;\nout vec4 c;void main(){c=vec4(0.);}')] ){
    g.attachShader(p,s);g.deleteShader(s)
 }
 g.transformFeedbackVaryings(p,['translation','normalDelta','influence','rootLayer'],g.INTERLEAVED_ATTRIBS);
 g.linkProgram(p);if(!g.getProgramParameter(p,g.LINK_STATUS))throw Error(g.getProgramInfoLog(p));
 const u={};for(const k of ['controls','sizes','mouthFrame','browFrame','heights','changed','maskOnly','maskScale','browDye','browSurface']){
    u[k]=g.getUniformLocation(p,k==='controls'?'controls[0]':k);
    if(!u[k])throw Error('缺少形变参数 '+k)
 }
 const result={p,u,names};programs.set(g,result);return result
}
export async function sculptor(field,model,values,rows,chart){
 const {actor,meta}=model,g=field.stage.g,s=meta.faceChart;
 if(!s||chart.byteLength!==s.count*16+289*81*2||s.count>actor.vertices||s.rootInk?.length!==4)throw Error('缺少 AF 构造坐标');
 const {p,u,names}=await pipeline(g,rows);
 const base={...values},pairs=new Float32Array(2*names.length);
 const source=g.createVertexArray(),rest=g.createBuffer(),result=g.createBuffer();
 const feedback=g.createTransformFeedback();
 const skin=g.createTexture();
 actor.browDye=s.rootInk;
 g.activeTexture(g.TEXTURE5);g.bindTexture(g.TEXTURE_2D,skin);
 g.texParameteri(g.TEXTURE_2D,g.TEXTURE_MIN_FILTER,g.NEAREST);
 g.texParameteri(g.TEXTURE_2D,g.TEXTURE_MAG_FILTER,g.NEAREST);
 const alignment=g.getParameter(g.UNPACK_ALIGNMENT);g.pixelStorei(g.UNPACK_ALIGNMENT,2);
 const support=new Uint16Array(chart.buffer,chart.byteOffset+16*s.count,289*81);
 g.texImage2D(g.TEXTURE_2D,0,g.R16F,289,81,0,g.RED,g.HALF_FLOAT,support);
 g.pixelStorei(g.UNPACK_ALIGNMENT,alignment);g.bindTexture(g.TEXTURE_2D,null);g.activeTexture(g.TEXTURE0);
 g.bindVertexArray(source);
 const attr=(index,width,type,step,at)=>{
    g.enableVertexAttribArray(index);g.vertexAttribPointer(index,width,type,false,step,at)
 };
 g.bindBuffer(g.ARRAY_BUFFER,actor.v);
 attr(0,3,g.FLOAT,52,0);attr(1,3,g.FLOAT,52,12);attr(4,1,g.UNSIGNED_BYTE,52,34);
 g.bindBuffer(g.ARRAY_BUFFER,rest);g.bufferData(g.ARRAY_BUFFER,chart.subarray(0,s.count*16),g.STATIC_DRAW);
 attr(2,4,g.HALF_FLOAT,16,0);attr(3,4,g.HALF_FLOAT,16,8);
 g.bindVertexArray(actor.vao);
 g.bindBuffer(g.ARRAY_BUFFER,result);
 g.bufferData(g.ARRAY_BUFFER,36*actor.vertices,g.DYNAMIC_COPY);
 attr(8,3,g.FLOAT,36,0);attr(9,3,g.FLOAT,36,12);attr(10,1,g.FLOAT,36,24);attr(11,2,g.FLOAT,36,28);
 g.bindVertexArray(null);g.bindBuffer(g.ARRAY_BUFFER,null);
 let active=false;
 function evaluate(next,mask=false,probe=null){
    let jaw=0,face=0,brow=0,lid=0;
    for(let i=0;i<names.length;++i){
       const k=names[i],old=base[k],v=next[k];
       if(!Number.isFinite(old)||!Number.isFinite(v))throw Error('缺少参数 '+k);
       pairs[2*i]=old;pairs[2*i+1]=v;
       if(old===v)continue;
       if(i<9)jaw=1;
       else if(i<29)face=1;
       else if(i<39)brow=1;
       else lid=1;
    }
    const changed=!!(jaw||face||brow||lid);
    if(mask&&!changed&&probe){
       const [name,,lo,hi]=probe,i=names.indexOf(name);
       if(i<0)return false;
       pairs[2*i+1]=Math.abs(hi-base[name])>=Math.abs(lo-base[name])?hi:lo;
       if(i<9)jaw=1;else if(i<29)face=1;else if(i<39)brow=1;else lid=1
    }
    const showing=mask&&(changed||!!probe);
    if(!changed&&!active&&!showing)return false;
    const [start,crest,end,maxHeight,tail,phase]=s.brow;
    g.useProgram(p);
    g.uniform2fv(u.controls,pairs);
    g.activeTexture(g.TEXTURE5);g.bindTexture(g.TEXTURE_2D,skin);
    g.uniform1i(u.browSurface,5);g.uniform4fv(u.browDye,s.rootInk);
    g.uniform1i(u.maskOnly,Number(!changed));
    const fine=probe?.[0];
    g.uniform1f(u.maskScale,['browFill','lashFill','shaft'].includes(fine)?22:lid||brow?1.:.62);
    g.uniform4f(u.sizes,s.width,s.length,s.neck,s.socket);
    g.uniform4f(u.mouthFrame,s.mouth,s.oral,s.reference[1],s.reference[2]);
    g.uniform4f(u.browFrame,start,phase,crest,s.ipd);
    g.uniform3f(u.heights,end-base.browHead,maxHeight-base.browPeak,tail-base.browTail);
    g.uniform4f(u.changed,jaw,face,brow,lid);
    g.bindVertexArray(source);
    g.bindTransformFeedback(g.TRANSFORM_FEEDBACK,feedback);
    g.bindBufferBase(g.TRANSFORM_FEEDBACK_BUFFER,0,result);
    g.enable(g.RASTERIZER_DISCARD);
    g.beginTransformFeedback(g.POINTS);g.drawArrays(g.POINTS,0,s.count);g.endTransformFeedback();
    g.disable(g.RASTERIZER_DISCARD);
    g.bindBufferBase(g.TRANSFORM_FEEDBACK_BUFFER,0,null);
    g.bindTransformFeedback(g.TRANSFORM_FEEDBACK,null);
    g.bindVertexArray(null);
    g.bindTexture(g.TEXTURE_2D,null);g.activeTexture(g.TEXTURE0);
    actor.showInfluence=showing;active=changed||showing;
    return changed
 }
 function read(materials=false){
    // Explicit QA only. The interactive render path never reads back data.
    const out=new Float32Array(9*s.count);
    g.bindBuffer(g.COPY_READ_BUFFER,result);g.getBufferSubData(g.COPY_READ_BUFFER,0,out);
    g.bindBuffer(g.COPY_READ_BUFFER,null);
    if(materials)return out;
    for(let i=0;i<s.count;++i)out.copyWithin(7*i,9*i,9*i+7);
    return out.subarray(0,s.count*7)
 }
 // Project the visible handles through the same eye-local control points.
 // The tiny depth lookup avoids a synchronous GPU readback during a drag.
 function marker(key,point,next){
    if(!['head','body','peak','tail','flow','follicle'].includes(key))return null;
    const [start,stop,head,apex,tail]=s.brow;
    const lo=start+.5*(next.browGap-base.browGap),hi=stop+next.tailLength-base.tailLength;
    const side=point[0]<0?-1:1;
    const v=[head+next.browHead-base.browHead,apex+next.browPeak-base.browPeak,tail+next.browTail-base.browTail];
    let u=key==='head'?0:key==='peak'?next.peakAt:key==='tail'?1:key==='body'?.39:(Math.abs(point[0])-start)/(stop-start);
    const arch=(u,a,v)=>{
       const b=1-a,l=(v[1]-v[0])/a,r=(v[2]-v[1])/b;
       const middle=l*r>0?3*l*r/((2*b+a)*r+(b+2*a)*l):0;
       const tangent=(h,m,n)=>{
           const k=(1+h)*m-h*n;
           return k*m<=0?0:m*n<0&&Math.abs(k)>3*Math.abs(m)?3*m:k
       };
       const first=u<a,t=Math.max(0,Math.min(1,first?u/a:(u-a)/b)),f=t*t*(3-2*t);
       const x=first?v[0]:v[1],y=first?v[1]:v[2];
       return x+(y-x)*f+t*(1-t)*(first?a*((1-t)*tangent(a,l,r)-t*middle):b*((1-t)*middle-t*tangent(b,r,l)))
    };
    const offset=key==='flow'||key==='follicle'?point[2]-s.reference[2]-arch(u,base.peakAt,[head,apex,tail]):0;
    const z=arch(u,next.peakAt,v)+offset*next.browWidth/base.browWidth,x=side*(lo+u*(hi-lo));
    const half=i=>{
       const n=support[i],e=(n>>10)&31,k=n&1023;
       return (n&32768?-1:1)*(e?(1+k/1024)*2**(e-15):k/16777216)
    };
    const X=Math.max(0,Math.min(288,2*(x+72))),Z=Math.max(0,Math.min(80,2*z));
    const col=Math.min(287,Math.floor(X)),row=Math.min(79,Math.floor(Z));
    const sample=j=>half(j)+(half(j+1)-half(j))*(X-col);
    const i=row*289+col;
    const y=sample(i)+(sample(i+289)-sample(i))*(Z-row)+(next.browRidge-base.browRidge)*Math.exp(-(((Math.abs(x)-30)/24)**2+((z-16)/10)**2));
    return [x,s.reference[1]+y,s.reference[2]+z]
 }
 function close(){
    g.deleteTexture(skin);g.deleteVertexArray(source);g.deleteTransformFeedback(feedback);g.deleteBuffer(rest);g.deleteBuffer(result)
 }
 // Compile the native GPU variant on load so the first interaction
 // never pays the transform-feedback pipeline creation cost.
 active=true;evaluate(base);
 return {evaluate,read,close,base,marker}
}
