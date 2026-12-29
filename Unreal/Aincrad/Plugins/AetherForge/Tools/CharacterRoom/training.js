// The depth pass, both observers and both tracked eyes use the same position buffer.
const vert=`#version 300 es
precision highp float;
layout(location=0) in vec3 pos;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 rest;
layout(location=3) in vec2 strain;
uniform vec3 eye,axisX,axisY,axisZ,restOrigin,travel;
uniform vec4 pad,projection;
uniform highp int kind;
uniform bool shadowPass,first;
uniform float width;
out vec3 point,N,bind,shadePt;
out vec2 stress;
vec3 lightSpace(vec3 x){
 vec3 q=x-restOrigin;
 return vec3(dot(q,vec3(.83,-.558,0.)),dot(q,vec3(-.367,-.546,.754)),dot(q,vec3(-.421,-.625,-.658)))*vec3(.00153,.00153,.001);
}
void main(){
 N=normal;bind=rest;stress=strain;
 point=pos;
 if(kind==1){point=pad.xyz+pos*pad.w;bind=pos;}
 if(kind==2){point=pad.xyz+pos;bind=pos;}
 if(kind==0){
    float h=rest.z-restOrigin.z;
    float r=abs(rest.x)/width;
    // Small counter-swing of the arms, while the thoracic patch keeps its
    // original transform. The tethered foot remains on the stage.
    float k=smoothstep(162.,512.,r);
    point.y+=sign(rest.x)*travel.z*1.01*k;
    point+=travel*(smoothstep(20.,740.,point.z)-1.);
 }
 shadePt=lightSpace(point);
 vec3 a=point-eye;
 vec3 v=vec3(dot(a,axisX),dot(a,axisY),dot(a,axisZ));
 float f=projection.z,w=projection.w;
 gl_Position=shadowPass?vec4(shadePt,1.):first?
 vec4(v.xy*projection.xy,(v.z*(w+f)-2.*w*f)/(w-f),v.z):
 vec4(v.xy*projection.xy,2.*(v.z-f)/(w-f)-1.,1.);
}`;
const frag=`#version 300 es
precision highp float;
precision highp sampler2D;
uniform sampler2D depthMap;
uniform vec3 eye,restOrigin,view;
uniform vec4 pad;
uniform highp int kind;
uniform float width,height,stressView,visibility;
uniform bool first;
in vec3 point,N,bind,shadePt;
in vec2 stress;
out vec4 px;
float line(float d,float w){
 return 1.-smoothstep(w,w+max(.3,.88*fwidth(d)),abs(d));
}
float shade(float direct){
 vec3 coord=shadePt*.5+.5;
 if(any(lessThan(coord,vec3(0)))||any(greaterThan(coord,vec3(1))))return 1.;
 float v=0.; vec2 off=vec2(.81,.59);
 float bias=.00045+.00053*(1.-max(direct,0.));
 for(int i=0;i<18;i++){
   off=mat2(-.737369,.67549,-.67549,-.737369)*off;
   vec2 r=off*sqrt((.36+float(i))/18.)*.0041;
   float z=texture(depthMap,coord.xy+r).r;
   v+=smoothstep(bias,bias+.00092,coord.z-z);
 }
 return 1.-v/18.;
}
void main(){
 vec3 n=normalize(N),v=first?normalize(eye-point):view;
 if(dot(v,n)<-.05)n=-n;
 vec3 light=normalize(vec3(.421,.625,.658));
 float cosine=dot(n,light),diffuse=clamp((cosine+.31)/1.31,0.,1.);
 float shadow=shade(cosine);
 vec3 c=vec3(.02,.155,.159);
 float gloss=.026;
 float occlusion=1.;
 if(kind==0){
   float z=bind.z-restOrigin.z;
   float lateral=abs(bind.x)/width;
   float front=bind.y;
   float y=height-bind.z;
   // Training shell. Shoulder piping, flat-lock seams and material bands
   // live in bind space, so their displacements can be inspected directly.
   float arm=smoothstep(142.,195.,lateral);
   float sidePanel=lateral-(83.+.00089*(z+117.)*(z+117.));
   float yoke=lateral-71.+(z-118.)*.52;
   float seamD=sidePanel;
   float thread=sin(bind.z*1.66+bind.x*.79);
   float join=line(seamD,1.29)*(1.-smoothstep(49.,89.,z))*smoothstep(16.,54.,front);
   vec3 cloth=vec3(.017,.081,.089);
   c=mix(cloth,vec3(.008,.057,.072),smoothstep(-2.,2.,seamD));
   c=mix(c,vec3(.077,.233,.194),join*.84);
   c=mix(c,vec3(.014,.073,.087),arm);
   float raglan=lateral-54.-.78*(156.-z);
   float ridge=max(line(raglan,1.08),line(raglan-3.45,.64))*
        smoothstep(35.,86.,z)*(1.-smoothstep(148.,169.,z))*smoothstep(8.,40.,front);
   c=mix(c,vec3(.114,.243,.235),ridge*(.76+.21*thread));
   float collar=height-247.-.0013*lateral*lateral;
   c=mix(c,vec3(.009,.047,.06),smoothstep(collar-2.,collar+2.,bind.z)*(1.-arm));
   c=mix(c,vec3(.125,.316,.288),line(bind.z-collar,1.)*(1.-arm));
   float absX=abs(bind.x);
   float cuff=smoothstep(.742,.746,absX/(height*.5));
   c=mix(c,vec3(.006,.038,.052),cuff);
   c=mix(c,vec3(.388,.397,.39),smoothstep(.791,.795,absX/(height*.5)));
   c=mix(c,vec3(.022,.032,.044),1.-smoothstep(-248.,-245.,z));
   // Smooth derivatives on both sides of the zip. Avoid discontinuous
   // branches of fwidth() on glancing skin at the shoulder.
   float garment=(1.-arm)*smoothstep(10.,42.,front)*smoothstep(-249.,-243.,z);
   float zip=line(absX,3.6)*garment;
   c=mix(c,vec3(.005,.021,.024),zip);
   float teeth=(line(absX-1.08,.45)+.25*line(absX-4.9,.47))*(.7+.27*thread)*garment;
   c=mix(c,vec3(.131,.219,.199),teeth);
   float pull=length(vec2(bind.x/3.1,(z-114.)/8.3));
   c=mix(c,vec3(.601,.471,.255),garment*(1.-smoothstep(.91,1.1,pull)));
   float yarn=length(vec2(lateral-47.,z-46.)/3.89);
   float stud=1.-smoothstep(.88,1.19,yarn);
   float mark=0.;
   c=mix(c,vec3(.656,.73,.555),garment*max(stud,mark));
   float weave=dot(bind,vec3(1.31,.46,.73))*1.4;
   float fw=fwidth(weave);
   c*=1.+.088*(1.-smoothstep(.32,1.74,fw))*sin(weave*2.37)*sin(bind.z*2.07+bind.y);
   float creases=sin(z*.29+sin(lateral*.045+z*.063)*1.3+front*.119);
   c*=1.+.105*creases*(exp(-pow(abs(z+195.)/46.,2.))+exp(-pow(abs(lateral-395.)/38.,2.)));
   gloss=.021+join*.021+teeth*.111;
   if(bind.z<110.){
     c=mix(vec3(.051,.063,.074),vec3(.338,.411,.394),line(bind.y-172.,2.1));
     float lace=abs(fract((bind.y+4.)/14.)-.5);
     if(bind.y>57.&&bind.y<153.&&abs(abs(bind.x)-98.)<28.)c+=.26*(1.-smoothstep(.08,.23,lace));
     if(bind.z<16.)c=vec3(.408,.44,.43);
   }
   if(pad.w>0.){
     float gap=max(0.,length(point-pad.xyz)-pad.w);
     occlusion-=.61*exp(-gap/10.);
   }
   float press=1.-smoothstep(.2,14.,stress.x);
   c*=1.-.23*(1.-press);
   if(stressView>.5){
     c=mix(c,vec3(.89,.33,.091),smoothstep(.04,15.,stress.x));
   }
 }else if(kind==1){
   occlusion*=.52+.48*smoothstep(-.78,-.25,bind.y);
   c=mix(vec3(.77,.387,.125),vec3(.114,.06,.026),smoothstep(.42,.45,bind.y));
   c=mix(c,vec3(.92,.765,.54),line(bind.y-.28,.024));gloss=.086;
 }else{
   c=mix(vec3(.114,.134,.132),vec3(.415,.468,.436),smoothstep(62.,65.,bind.y));gloss=.22;
 }
 float rim=pow(1.-clamp(dot(v,n),0.,1.),3.);
 float side=max(dot(n,normalize(vec3(-.77,.36,.3))),0.);
 float edge=max(dot(n,normalize(vec3(-.68,-.68,.438))),0.);
 vec3 illum=vec3(.203,.233,.285)+vec3(.233,.264,.299)*side+vec3(.079,.116,.157)*max(n.z,0.);
 illum+=vec3(1.18,1.076,.918)*diffuse*(.18+.82*shadow);
 illum+=vec3(1.,.81,.536)*edge*(.25+rim*1.4);
 vec3 lit=c*illum;
 float spec=pow(max(0.,dot(n,normalize(v+light))),kind==0?31.:52.);
 lit+=vec3(.21,.125,.074)*edge*edge*rim;
 lit+=gloss*spec*vec3(.953,.99,.89)*shadow;
 lit+=vec3(.071,.094,.105)*rim*(.21+.81*edge);
 px=vec4(pow(clamp(lit*occlusion,0.,1.),vec3(.454545)),visibility);
}`;
const backdrop=`#version 300 es
precision highp float;
uniform vec3 eye,axisX,axisY,axisZ,travel;
uniform vec4 projection;
uniform bool first;
in vec2 st;
out vec4 px;
void main(){
 vec3 color=mix(vec3(.935,.916,.889),vec3(.734,.715,.692),.28*dot(st,st)+.14*(1.-st.y));
 vec2 windowUV=vec2(st.x-.37*st.y,st.y+.39*st.x);
 float sunlight=.5+.5*sin(windowUV.x*4.9+.41);
 color+=.048*sunlight;
 color-=.063*(exp(-pow(abs(windowUV.x+.86)*8.,2.))+exp(-pow(abs(windowUV.y-.54)*10.,2.)));
 if(first){
    vec3 ray=normalize(axisZ+axisX*st.x/projection.x+axisY*st.y/projection.y);
    vec2 ground=eye.xy-ray.xy*(eye.z/max(.015,-ray.z));
    vec2 uv=ground/320.;
    vec2 lines=abs(fract(uv-.5)-.5)/max(fwidth(uv),vec2(.001));
    float ink=(1.-smoothstep(.32,1.32,min(lines.x,lines.y)))*smoothstep(0.,.43,-ray.z);
    color=mix(vec3(.715,.712,.699),vec3(.838,.821,.797),smoothstep(.035,.65,-ray.z))+.061*ink;
    float sun=smoothstep(.19,1.17,sin(.91*uv.x+.4*uv.y+.87));
    float fade=smoothstep(.13,.37,-ray.z);
    color+=vec3(.11,.091,.061)*sun*fade;
    color-=.05*fade*exp(-pow(abs(.84*uv.x+.32*uv.y-.87)*6.,2.));
    color=mix(vec3(.872,.863,.844),color,smoothstep(.03,.26,-ray.z));
    color*=1.-.142*exp(-dot(uv,uv)*.361);
 }
 px=vec4(color,1.);
}`;
const pass=`#version 300 es
out vec2 st;
void main(){st=vec2((gl_VertexID<<1)&2,gl_VertexID&2)*2.-1.;gl_Position=vec4(st,0.,1.);}`;
const scale=(a,k)=>a.map(x=>x*k);
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const unit=a=>scale(a,1/Math.hypot(...a));
function tool(sphere){
 let points=[],triangles=[];
 const slices=72,rows=sphere?44:5;
 for(let j=0;j<=rows;j++){
    let v=(j/rows-.5)*Math.PI,fr=sphere?Math.cos(v):[16,17,17,15,15,15][j],z=sphere?Math.sin(v):[37,42,59,62,130,1040][j];
    for(let i=0;i<=slices;i++){
       let a=2*Math.PI*i/slices,c=Math.cos(a),s=Math.sin(a);
       points.push(c*fr,z,s*fr,sphere?c*fr:c,sphere?z:0,sphere?s*fr:s);
       if(j&&i){let id=j*(slices+1)+i,below=id-slices-1;triangles.push(below-1,id-1,id,id,below,below-1)}
    }
 }
 return [new Float32Array(points),new Uint32Array(triangles)]
}
export class ExerciseStage{
 constructor(canvas){
   this.canvas=canvas;
   const gl=this.gl=canvas.getContext('webgl2',{alpha:false,antialias:true,preserveDrawingBuffer:true});
   if(!gl)throw Error('动态预览需要 WebGL 2');
   const make=(v,f)=>{
     let p=gl.createProgram();
     for(let [type,text] of [[gl.VERTEX_SHADER,v],[gl.FRAGMENT_SHADER,f]]){
       const s=gl.createShader(type);gl.shaderSource(s,text);gl.compileShader(s);
       if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(s));
       gl.attachShader(p,s);gl.deleteShader(s);
     }
     gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));
     const loc={};
     for(let k of ['eye','axisX','axisY','axisZ','travel','restOrigin','pad','projection','visibility','first','shadowPass','kind','depthMap','width','height','stressView','view'])loc[k]=gl.getUniformLocation(p,k);
     return {p,loc};
   };
   this.material=make(vert,frag);this.silhouette=make(vert,'#version 300 es\nprecision highp float;void main(){}');
   this.floor=make(pass,backdrop);
   this.sphere=this.upload(...tool(true));this.stem=this.upload(...tool(false));
   this.fbo=gl.createFramebuffer();gl.bindFramebuffer(gl.FRAMEBUFFER,this.fbo);
   this.depth=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,this.depth);
   gl.texImage2D(gl.TEXTURE_2D,0,gl.DEPTH_COMPONENT24,2048,2048,0,gl.DEPTH_COMPONENT,gl.UNSIGNED_INT,null);
   for(let v of [gl.TEXTURE_MIN_FILTER,gl.TEXTURE_MAG_FILTER])gl.texParameteri(gl.TEXTURE_2D,v,gl.NEAREST);
   for(let v of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])gl.texParameteri(gl.TEXTURE_2D,v,gl.CLAMP_TO_EDGE);
   gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_2D,this.depth,0);
   gl.drawBuffers([gl.NONE]);gl.readBuffer(gl.NONE);
   if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE)throw Error('动态预览无法创建深度图');
   gl.bindTexture(gl.TEXTURE_2D,null);gl.bindFramebuffer(gl.FRAMEBUFFER,null)
 }
 upload(v,i,rest=null){
   const gl=this.gl,vao=gl.createVertexArray(),points=gl.createBuffer(),indices=gl.createBuffer();
   gl.bindVertexArray(vao);gl.bindBuffer(gl.ARRAY_BUFFER,points);
   gl.bufferData(gl.ARRAY_BUFFER,v,rest?gl.DYNAMIC_DRAW:gl.STATIC_DRAW);
   for(let k=0;k<2;k++){gl.enableVertexAttribArray(k);gl.vertexAttribPointer(k,3,gl.FLOAT,false,rest?32:24,k*12)}
   let coords=null;
   if(rest){
     gl.enableVertexAttribArray(3);gl.vertexAttribPointer(3,2,gl.FLOAT,false,32,24);
     coords=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,coords);gl.bufferData(gl.ARRAY_BUFFER,rest,gl.STATIC_DRAW);
     gl.enableVertexAttribArray(2);gl.vertexAttribPointer(2,3,gl.FLOAT,false,24,12)
   }
   gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,indices);gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,i,gl.STATIC_DRAW);
   gl.bindVertexArray(null);return {vao,points,indices,coords,count:i.length}
 }
 bind(model){
   const gl=this.gl;
   if(this.body){
     gl.deleteVertexArray(this.body.vao);
     for(let k of ['points','indices','coords'])gl.deleteBuffer(this.body[k]);
   }
   this.model=model;this.body=this.upload(model.output,model.indices,model.input);
 }
 draw(data,yaw=58,stressView=false){
   const gl=this.gl,m=this.model,w=this.canvas.width/2,h=this.canvas.height;
   gl.bindBuffer(gl.ARRAY_BUFFER,this.body.points);gl.bufferSubData(gl.ARRAY_BUFFER,0,m.output);
   const draw=(mesh,kind,l)=>{
     gl.uniform1i(l.kind,kind);gl.bindVertexArray(mesh.vao);gl.drawElements(gl.TRIANGLES,mesh.count,gl.UNSIGNED_INT,0);
   }
   const uniforms=({p,loc:l},cam,shadow=false)=>{
     gl.useProgram(p);gl.uniform1i(l.first,Number(!!cam));gl.uniform1i(l.shadowPass,Number(shadow));
     gl.uniform3f(l.restOrigin,0,0,m.z);gl.uniform1f(l.height,m.h);gl.uniform1f(l.width,m.frame);
     gl.uniform3fv(l.travel,data.root.slice(0,3));gl.uniform4fv(l.pad,data.pad);
     gl.uniform1f(l.stressView,Number(stressView));gl.uniform1f(l.visibility,1);
     if(!shadow){
       gl.bindTexture(gl.TEXTURE_2D,this.depth);gl.uniform1i(l.depthMap,0);
       if(cam){
         gl.uniform3fv(l.eye,cam.pos);gl.uniform3fv(l.axisX,cam.right);gl.uniform3fv(l.axisY,cam.up);
         gl.uniform3fv(l.axisZ,cam.forward);gl.uniform4f(l.projection,h/w/cam.tan,1/cam.tan,cam.near,8000);
       }else{
         const a=yaw*Math.PI/180,view=unit([Math.sin(a),Math.cos(a),data.lock?0:.143]),right=unit([-view[1],view[0],0]),up=cross(view,right);
         const extent=data.lock?322:476;
         gl.uniform3fv(l.eye,data.lock?[1550,56,m.z]:[view[0]*1550-data.root[0],view[1]*1550+36-data.root[1],m.z+view[2]*1550-46-data.root[2]]);
         gl.uniform3fv(l.view,view);gl.uniform3fv(l.axisX,right);gl.uniform3fv(l.axisY,up);gl.uniform3fv(l.axisZ,scale(view,-1));
         gl.uniform4f(l.projection,2*h/w/extent,2/extent,1,3500);
       }
     }
     return l;
   };
   const bodyPass=l=>{
     draw(this.body,0,l);
     if(data.alpha>0){gl.uniform1f(l.visibility,data.alpha);draw(this.sphere,1,l);draw(this.stem,2,l)}
   };
   gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,null);
   gl.bindFramebuffer(gl.FRAMEBUFFER,this.fbo);gl.viewport(0,0,2048,2048);gl.enable(gl.DEPTH_TEST);gl.clear(gl.DEPTH_BUFFER_BIT);
   bodyPass(uniforms(this.silhouette,null,true));
   gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.clear(gl.DEPTH_BUFFER_BIT);
   gl.enable(gl.SCISSOR_TEST);
   for(let j=0;j<2;j++){
     let cam=j?data.camera:null;
     gl.viewport(j*w,0,w,h);gl.scissor(j*w,0,w,h);
     gl.disable(gl.DEPTH_TEST);gl.bindVertexArray(null);uniforms(this.floor,cam);
     gl.drawArrays(gl.TRIANGLES,0,3);gl.enable(gl.DEPTH_TEST);
     gl.enable(gl.BLEND);gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);
     bodyPass(uniforms(this.material,cam));gl.disable(gl.BLEND);
   }
   gl.disable(gl.SCISSOR_TEST);gl.bindVertexArray(null);
 }
}
