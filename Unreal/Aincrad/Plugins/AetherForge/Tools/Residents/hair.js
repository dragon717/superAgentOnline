// The WebAssembly solver and the standalone checks consume identical rest
// geometry, frame descriptors and absolute knot transforms. Never move a camera
// separately per lock or integrate twice when the comparison is shown.
let compiled;
export function shaderSolver(){
 if(!compiled)compiled=fetch('/residents/Groom.wasm').then(r=>{
    if(!r.ok)throw Error('毛发求解器尚未就绪');return r.arrayBuffer()
 }).then(WebAssembly.compile).catch(e=>{compiled=null;throw e});
 return compiled
}
export class HairMotion{
 constructor(module,stage,actor,meta,input,clips){
   this.g=stage.g;this.actor=actor;this.clips=clips;this.meta=meta;
   const e=this.e=new WebAssembly.Instance(module,{}).exports;
   if(input.byteLength>e.groomCapacity())throw Error('发束数据超出求解器容量');
   new Uint8Array(e.memory.buffer,e.groomInput(),input.byteLength).set(ArrayBuffer.isView(input)?new Uint8Array(input.buffer,input.byteOffset,input.byteLength):new Uint8Array(input));
   const n=this.n=e.groomBind(input.byteLength);
   if(n!==meta.guides||n<=0||meta.knots!==9)throw Error('发束和碰撞体不匹配');
   this.knots=new Float32Array(e.memory.buffer,e.groomOutput(),n*9*8);
   const g=this.g;
   const tex=this.texture=g.createTexture();
   g.activeTexture(g.TEXTURE4);g.bindTexture(g.TEXTURE_2D,tex);
   g.texStorage2D(g.TEXTURE_2D,1,g.RGBA32F,18,n);
   for(let property of [g.TEXTURE_MIN_FILTER,g.TEXTURE_MAG_FILTER])g.texParameteri(g.TEXTURE_2D,property,g.NEAREST);
   this.start=new Float64Array(n*3);this.history=[];this.shown=-1;this.frame=-1;this.name='';this.key='';
   this.live={angle:0,texture:tex,elastic:true,pivot:meta.pivot};
   this.fixed={...this.live,elastic:false}
 }
 reset(){this.e.groomReset();this.frame=this.shown=-1}
 evaluate(name,index,settings,until=Infinity){
   const frames=this.clips[name],goal=Math.max(0,Math.min(Math.round(index),frames.length-1));
   const key=settings.join(',');
   if(key!==this.key||name!==this.name){
      this.reset();this.name=name;this.key=key;
      const [stiffness,damping,wind,hold=0]=settings;
      if((this.e.groomStyle?this.e.groomStyle(hold)!==1:hold!==0)||
         this.e.groomTune(stiffness,damping,wind)!==1)throw Error('解算参数超出范围')
   }
   // Keep exactly one take per solver. A backward seek is a texture upload,
   // not a new simulation. Changing parameters invalidates all valid slots.
   // Reuse allocated arrays to avoid a large allocation on every slider tick.
   while(this.frame<goal){
     const frame=frames[++this.frame];
     if(!this.e.groomStep(...frame))throw Error('解算未完成，请复位');
     const slot=this.history[this.frame]??=new Float32Array(this.knots.length);
     slot.set(this.knots);
     if(this.frame===0)this.offset(true,slot);
     if(this.frame<goal&&performance.now()>until)return null
   }
   const now=frames[goal],g=this.g;
   if(this.shown!==goal){
      this.shown=goal;
      g.activeTexture(g.TEXTURE4);g.bindTexture(g.TEXTURE_2D,this.texture);
      g.texSubImage2D(g.TEXTURE_2D,0,0,0,18,this.n,g.RGBA,g.FLOAT,this.history[goal])
   }
   this.live.angle=this.fixed.angle=now[1];
   return {...this.offset(false,this.history[goal]),speed:Math.hypot(...now.slice(4))*settings[2],angle:now[1]}
 }
 offset(initial,data){
   // Use the settled first frame, including the shoulder contact, as rest.
   // Displacement of the most mobile *guide tip* in head space. Do not
   // fold rigid yaw into it or imply that every strand moves this far.
   let peak=0,maxIndex=-1;
   for(let i=0;i<this.n;i++){
      let j=(i*9+8)*8;
      const [x,y,z]=this.meta.tips[i],a=data[j],b=data[j+1],c=data[j+2],w=data[j+3];
      let p=2*(b*z-c*y),q=2*(c*x-a*z),r=2*(a*y-b*x);
      let dx=w*p+b*r-c*q+data[j+4],dy=w*q+c*p-a*r+data[j+5],dz=w*r+a*q-b*p+data[j+6];
      if(initial){this.start.set([dx,dy,dz],3*i);continue}
      dx-=this.start[i*3];dy-=this.start[i*3+1];dz-=this.start[i*3+2];
      let d=dx*dx+dy*dy+dz*dz;
      if(d>peak){peak=d;maxIndex=i}
   }
   return {peak:Math.sqrt(peak)*1000,tip:maxIndex}
 }
 dispose(){
    this.history.length=0;this.g.deleteTexture(this.texture);
    this.actor.groom=null;this.texture=null;
 }
}
