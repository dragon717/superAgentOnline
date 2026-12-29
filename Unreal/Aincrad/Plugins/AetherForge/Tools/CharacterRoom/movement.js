import {Tissue,demo,duration} from './dynamics.js';
import {ExerciseStage} from './training.js';
const clamp=(a,b,c)=>Math.min(c,Math.max(b,a));
export class Movement{
 constructor(ctx,film=false){
   this.ctx=ctx;this.glass=document.createElement('canvas');
   this.glass.width=film?2880:1920;this.glass.height=film?1308:872;
   this.stage=new ExerciseStage(this.glass);
   this.solver=fetch('/Tissue.wasm').then(r=>r.arrayBuffer()).then(raw=>WebAssembly.compile(raw));
   this.yaw=56;this.map=false;this.time=0;this.rev=0;
 }
 async load(v=demo,signal){
   let q=new URLSearchParams({wear:'base',hair:0,tier:'studio'});
   for(const k of ['height-mm','span-mm','frame','hip-ratio','chest','soft'])q.set(k,v[k]);
   const rev=++this.rev,key=q.toString();
   if(this.key===key)return true;
   const [module,packet]=await Promise.all([this.solver,fetch('/exercise?'+q,{signal}).then(r=>{
     if(!r.ok)throw Error('运动人台尺寸未通过检查');return r.arrayBuffer()
   })]);
   if(rev!==this.rev)return false;
   const api=new WebAssembly.Instance(module).exports;
   this.model=new Tissue(api,packet);this.stage.bind(this.model);this.key=key;return true;
 }
 draw(t,v=demo,manual=false,film=false,slow=false){
   const c=this.ctx,m=this.model;if(!m)return;
   this.time=t;
   let sample=m.solve(t,v,manual);
   sample.lock=slow;
   let yaw=slow?90:film?63+13*clamp((t-5.36)/1.03,0,1)-32*clamp((t-7.65)/1.77,0,1):this.yaw;
   this.stage.draw(sample,yaw,this.map);
   const text=(s,x,y,size,color='#183832',bold=500,anchor='left')=>{
     c.textBaseline='middle';c.textAlign=anchor;c.font=bold+' '+size+'px "PingFang SC", sans-serif';c.fillStyle=color;c.fillText(s,x,y)
   };
   const rect=(x,y,w,h,color)=>{c.fillStyle=color;c.fillRect(x,y,w,h)};
   const badge=(x,t,color)=>{rect(x,27,7,30,color);text(t,x+21,42,30,'#193735',600)};
   const key='#08675e',gold='#985936';
   rect(0,0,1920,1080,'#f8faf8');badge(39,'外部观察',key);badge(999,'第一人称',gold);
   text(slow?'固定胸廓  ·  四分之一速':'胸廓相对运动',235,44,20,'#67827b');
   text('低头  '+Math.round(sample.camera.pitch)+'°',1197,44,20,'#67827b');
   text('成人运动人台',919,43,19,'#63817b',500,'right');
   text('双眼共用形变  ·  '+(['左眼视点','中央视点','右眼视点'][(m.eye||0)+1]),1879,43,19,'#63817b',500,'right');
   c.drawImage(this.glass,0,82,1920,872);
   rect(959,0,2,954,'#bbc9c5');rect(0,81,1920,1,'#becfca');rect(0,954,1920,1,'#becfca');
   if(slow) reference(c,m,sample);
   if(sample.alpha>.01) sectionView(c,m,sample,sample.alpha);
   const phase=slow?'回弹慢放  ×0.25':manual?'静态按压':t<1.75?'低头观察':t<5.36?'落步与回弹':t<6.25?'接触准备':t<9.25?'局部受压':t<10.8?'卸力恢复':'恢复静止';
   text(phase,40,1004,29,'#183832',600);
   text(manual?'手动调节':t.toFixed(2)+' s',40,1046,20,'#60796f');
   const data=sample.measure;
   const row=(title,value,x,col)=>{
     text(title,x,990,19,'#60796f');text(value,x,1036,31,col,600)
   };
   row('表面测点升降',data[11].toFixed(1).replace('-0.0','0.0')+' mm',335,key);
   row('表面压入',data[5].toFixed(1)+' mm',1000,gold);
   row('深层压缩估计',data[6].toFixed(1)+' mm',1330,'#375251');
   row('接触状态',data[5]>.15?'受压':'分离',1655,data[5]>.15?gold:key);
   let x=562,y=1018;rect(x,y,337,1,'#b5cbc4');rect(x,979,1,76,'#b5cbc4');
   if(!this.trace||this.traceTime>t||this.traceTime<t-.15||manual)this.trace=[];
   this.trace.push([t,data[11]]);this.traceTime=t;
   while(this.trace.length>1&&(this.trace[0][0]<t-1.6||this.trace.length>220))this.trace.shift();
   c.beginPath();for(const [time,v]of this.trace)c.lineTo(x+337-(t-time)*206,y-v*1.84);
   c.strokeStyle=key;c.lineWidth=3;c.stroke();c.beginPath();c.arc(x+337,y-data[11]*1.84,5,0,Math.PI*2);c.fillStyle=key;c.fill();
   return sample;
 }
}

// Sagittal cross section through the actual platen centre. Find the forward
// envelope by intersecting each indexed triangle with x=probe.x. The dotted
// rest line and the moved edge use the same sampling positions and mm scale.
function section(model,x,z){
 if(!model.slice){
    const indices=model.indices,p=model.input;
    const slice=[];
    for(let i=0;i<indices.length;i+=3){
       let v=indices[i]*6;
       if(Math.abs(p[v])<189&&p[v+1]>-10&&Math.abs(p[v+2]-model.z)<143)slice.push(i)
    }
    model.slice=slice
 }
 const deep=new Float32Array(157);
 const strip=(v,stride)=>{
    let y=new Float32Array(157),idx=model.indices;
    for(const i of model.slice){
       let one=0,a=0,b=0,d=0;
       for(let k=0;k<3;k++){
          const j=idx[i+k]*stride,l=idx[i+(k+1)%3]*stride;
          if((v[j]>x)===(v[l]>x))continue;
          let f=(x-v[j])/(v[l]-v[j]),yy=v[j+1]+(v[l+1]-v[j+1])*f;
          let zz=v[j+2]+(v[l+2]-v[j+2])*f-z+78;
          const tissue=stride===8?v[j+7]+(v[l+7]-v[j+7])*f:0;
          if(!one){a=zz;b=yy;d=tissue;one=1;continue}
          if(zz===a)break;
          for(let u=Math.max(0,Math.ceil(Math.min(a,zz)));u<=Math.min(156,Math.max(a,zz));u++){
            let fraction=(u-a)/(zz-a),yn=b+(yy-b)*fraction;
            if(yn>y[u]){y[u]=yn;if(stride===8)deep[u]=d+(tissue-d)*fraction}
          }
          break;
       }
    }
    return y;
 };
 return [strip(model.input,6),strip(model.output,8),deep]
}
function sectionView(ctx,model,sample,alpha){
 const [x,y,z,r]=sample.pad,[base,moved,deep]=section(model,x,z);
 ctx.save();ctx.globalAlpha=alpha;
 const X=31,Y=519,W=358,H=402;
 ctx.fillStyle='rgba(249,251,247,.971)';ctx.beginPath();ctx.roundRect(X,Y,W,H,19);ctx.fill();
 ctx.lineWidth=1;ctx.strokeStyle='#51686258';ctx.stroke();
 ctx.fillStyle='#193735';ctx.textAlign='left';ctx.font='600 21px "PingFang SC"';ctx.textBaseline='middle';
 ctx.fillText('接触截面',X+20,Y+30);
 ctx.font='500 16px "PingFang SC"';ctx.fillStyle='#617874';ctx.fillText('静止轮廓',X+W-89,Y+30);
 ctx.setLineDash([5,4]);ctx.strokeStyle='#738980';ctx.lineWidth=2;
 ctx.beginPath();ctx.moveTo(X+W-129,Y+30);ctx.lineTo(X+W-102,Y+30);ctx.stroke();ctx.setLineDash([]);
 ctx.beginPath();ctx.rect(X+15,Y+55,W-30,H-105);ctx.clip();
 const mm=1.94,xx=v=>X+192+(v-base[78])*mm,yy=k=>Y+204+(78-k)*mm;
 const path=values=>{ctx.beginPath();for(let k=0;k<157;k++)ctx.lineTo(xx(values[k]),yy(k))};
 const fill=(values,color)=>{path(values);ctx.lineTo(X,yy(156));ctx.lineTo(X,yy(0));ctx.closePath();ctx.fillStyle=color;ctx.fill()};
 const wall=base.map((v,i)=>base[78]-64-((i-78)/34)**2*1.75);
 const muscle=wall.map((v,i)=>Math.min(moved[i]-5,v+20+5*Math.exp(-(((i-88)/53)**2))-deep[i]));
 fill(moved,'#efcd9c');fill(muscle,'#c8806c');fill(wall,'#d8e3dc');
 path(moved);ctx.lineWidth=5;ctx.strokeStyle='#096c64';ctx.stroke();
 ctx.beginPath();ctx.arc(xx(y),yy(78),r*mm,0,Math.PI*2);
 ctx.fillStyle='#d7913e8a';ctx.fill();ctx.lineWidth=2.7;ctx.strokeStyle='#b06b2c';ctx.stroke();
 path(base);
 ctx.setLineDash([5,5]);ctx.lineWidth=2;ctx.strokeStyle='#37554e';ctx.stroke();ctx.setLineDash([]);
 let peak=0;for(let i=1;i<157;i++)if(base[i]-moved[i]>base[peak]-moved[peak])peak=i;
 let a=xx(moved[peak]),b=xx(base[peak]),h=yy(peak);
 if(b-a>4){
    ctx.strokeStyle='#694223';ctx.lineWidth=2;
    ctx.beginPath();ctx.moveTo(a,h);ctx.lineTo(b,h);ctx.moveTo(a,h-6);ctx.lineTo(a,h+6);ctx.moveTo(b,h-6);ctx.lineTo(b,h+6);ctx.stroke();
 }
 ctx.restore();ctx.save();ctx.globalAlpha=alpha;ctx.textBaseline='middle';ctx.textAlign='left';
 ctx.font='500 16px "PingFang SC"';
 for(let [i,[name,col]]of [['肌层示意','#b66754'],['软组织','#e8b76f'],['网格表面','#096c64']].entries()){
   ctx.fillStyle=col;ctx.fillRect(X+25+i*106,Y+H-35,13,13);ctx.fillStyle='#3d5752';ctx.fillText(name,X+45+i*106,Y+H-28)
 }
 ctx.restore();
}

// The locked camera is a true orthographic profile. Each row is the foremost
// rest point intersected by the horizontal plane, in the same mm coordinates.
function reference(c,m,sample){
 const originX=480,originY=518,zoom=872/322;
 if(!m.envelope){
   const a=m.input,idx=m.indices;
   const front=new Float32Array(271);
   for(let i=0;i<idx.length;i+=3)for(let j=0;j<3;j++){
      let v=idx[i+j]*6,w=idx[i+(j+1)%3]*6;
      let a0=a[v+2]-m.z,b0=a[w+2]-m.z;
      if(a0===b0||Math.min(a[v],a[w])<0||Math.max(a[v],a[w])>135)continue;
      let first=Math.max(-135,Math.ceil(Math.min(a0,b0))),last=Math.min(135,Math.floor(Math.max(a0,b0)));
      for(let z=first;z<=last;z++){
         let y=a[v+1]+(z-a0)*(a[w+1]-a[v+1])/(b0-a0);
         if(y>front[z+135])front[z+135]=y;
      }
   }
   m.envelope=front;
 }
 c.save();c.lineWidth=2.8;c.strokeStyle='#e0a14c';c.setLineDash([8,7]);
 c.beginPath();for(let j=0;j<m.envelope.length;j++){
   if(m.envelope[j]>5)c.lineTo(originX+(m.envelope[j]-56)*zoom,originY+(135-j)*zoom)
 }c.stroke();c.setLineDash([]);
 const x=originX+(m.output[8*m.marker+1]-56)*zoom;
 const y=originY-(m.output[8*m.marker+2]-m.z)*zoom;
 const rest=originY-(m.input[m.marker*6+2]-m.z)*zoom;
 c.strokeStyle='#835c36';c.lineWidth=1.5;
 c.beginPath();c.moveTo(x-17,rest);c.lineTo(901,rest);c.stroke();
 c.strokeStyle='#146b62';c.lineWidth=3;c.beginPath();c.moveTo(x,y);c.lineTo(842,y);c.lineTo(842,rest);c.stroke();
 c.beginPath();c.arc(x,y,7,0,2*Math.PI);c.fillStyle='#19695f';c.fill();c.strokeStyle='#fcfff9';c.lineWidth=2;c.stroke();
 c.textAlign='right';c.font='600 24px "PingFang SC"';c.fillStyle='#284641';
 c.fillText((sample.measure[11]>0?'+':'')+sample.measure[11].toFixed(1)+' mm',900,rest-84);
 c.fillStyle='#855627';c.font='500 18px "PingFang SC"';
 c.fillText('虚线为静止轮廓',909,899);c.restore();
}
