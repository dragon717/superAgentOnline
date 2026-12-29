// Sample real guide data from the eight published residents. Values are mm.
// A single gust increases to full force in 220 ms, then drops to zero by 1.42 s.
const fs=require('node:fs'),assert=require('node:assert/strict');
const [dir,gm]=process.argv.slice(2);
const d=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(dir+'/ResidentDesk.wasm'))).exports;
const input=new Float32Array(d.memory.buffer,d.guideInput(),d.guideKnots()*3);
const pct=(v,f)=>v.slice().sort((a,b)=>a-b)[Math.floor((v.length-1)*f)];
const range=v=>[pct(v,.5),pct(v,.95),Math.max(...v)].map(x=>+x.toFixed(3));
const gust=t=>Math.max(0,Math.min(1,t/.22,(1.42-t)/.32));
let result=[];
for(const [role,id] of ['A01','A02','A03','A04','K01','K02','K03','K04'].entries()){
 const raw=fs.readFileSync(gm+'/residents/'+id+'.face');
 const off=raw.readUInt32LE(0)+4,info=JSON.parse(raw.toString('utf8',4,off));
 const n=info.guideCount;
 assert.equal(info.generator,'AetherForge');assert.equal(info.version,2);
 const links=new Float32Array(raw.buffer,raw.byteOffset+off+info.parentOffset,n*2);
 const values=new Float32Array(raw.buffer,raw.byteOffset+off+info.guideOffset,n*30);
 d.pick(role);d.restore();d.clearGuides();
 const sections=[],ties=[];
 for(let i=0;i<n;i++){
   const m=i*30;input.set(values.subarray(m+3,m+30));
   const zone=values[m];
   assert.equal(d.addGuide(zone,values[m+1],values[m+2]),i);
   assert.equal(d.parentGuide(i,links[2*i],links[2*i+1]),1);
   if(zone===7)ties.push(i);else if(zone!==5&&zone!==3)sections.push(i);
 }
 const T=new Float32Array(d.memory.buffer,d.guideTexture(),108*n);
 const r={id,curves:n-ties.length,ribbons:ties.length,sweeps:info.sweepCount,cut:[],presets:[]};
 const ribbons=[];
 const distances=(base,offset=8)=>sections.map(i=>{
    const k=108*i+12*offset+4;
    return Math.hypot(T[k]-base[k],T[k+1]-base[k+1],T[k+2]-base[k+2])*1000;
 });
 function verify(){
   for(let i=0;i<n;i++){
     const a=108*i;
     if(links[2*i]>=0){
        const at=links[2*i]*108,t=8*links[2*i+1],j=Math.min(7,Math.floor(t)),w=t-j;
        const carried=slot=>{
           const [x,y,z]=[0,1,2].map(c=>T[a+c]-T[slot+c]);
           const [i,j,k,s]=T.subarray(slot+8,slot+12);
           const u=2*(j*z-k*y),v=2*(k*x-i*z),b=2*(i*y-j*x);
           return [s*u+j*b-k*v,s*v+k*u-i*b,s*b+i*v-j*u].map((r,c)=>r+T[slot+4+c]);
        };
        const p=carried(at+12*j),q=carried(at+12*j+12);
        const err=Math.hypot(...p.map((v,c)=>v+(q[c]-v)*w-T[a+4+c]));
        assert(err<.000001,id+' child '+i+' detached '+err);
        continue
     }
     for(const k of values[i*30]===5?[a,a+96]:[a]){
       assert.equal(T[k+4]**2+T[k+5]**2+T[k+6]**2,0);
       assert.equal(T[k+11],1);
     }
   }
   for(let a=0;a<T.length;a+=12){
     const q=T[a+8]**2+T[a+9]**2+T[a+10]**2+T[a+11]**2;
     assert(Math.abs(q-1)<1e-5 && Number.isFinite(T[a+4]+T[a+5]+T[a+6]));
   }
 }
 function length(i){
   let previous,arc=0;
   for(let j=0;j<9;j++){
     const k=108*i+12*j;
     const point=[0,1,2].map(c=>1000*(T[k+c]+T[k+c+4]));
     if(previous)arc+=Math.hypot(...point.map((x,c)=>x-previous[c]));
     previous=point;
   }
   return arc;
 }
 for(const cut of [70,100,135]){
   d.setValue(30,cut);assert.equal(d.solveGuides(0,0,1,0),n);verify();
   for(const k of ties)assert(Math.hypot(...T.subarray(k*108+100,k*108+103))<1.e-7,id+' ribbon length linked to cut');
   const arc=sections.map(length);r.cut.push(+(arc.reduce((x,y)=>x+y,0)/arc.length).toFixed(2));
 }
 assert(r.cut[0]<r.cut[1]&&r.cut[1]<r.cut[2],id+' length');
 d.setValue(30,100);d.setValue(38,80);
 for(let style=1;style<=3;style++){
    d.hairStyle(style);assert.equal(d.valueOf(30),100);assert.equal(d.valueOf(38),80);
    d.solveGuides(0,0,1,0);const zero=T.slice();
    let peak=sections.map(()=>0),motion=[],tieMax=0;
    for(let j=1;j<=192;j++){
      const t=j/60,begin=performance.now();
      d.solveGuides(t,1,0,gust(t));motion.push(performance.now()-begin);
      const q=distances(zero);
      for(const i of ties){let k=108*i+100;tieMax=Math.max(tieMax,Math.hypot(...[0,1,2].map(j=>1000*(T[k+j]-zero[k+j]))))}
      peak=peak.map((x,k)=>Math.max(x,q[k]));
      if(j%8===0)verify();
    }
    const settle=distances(zero);ribbons.push(tieMax);
    assert(Math.max(...settle)<.001,id+' failed to settle');
    assert(Math.max(...peak)<350,id+' escaped');
    r.presets.push({peak:range(peak),settle:range(settle),stepMs:range(motion)});
 }
 if(ties.length){
   console.log(id,'ribbon mm',ribbons.map(x=>x.toFixed(3)).join('/'));
   assert(ties.length===2 && ribbons[0]>5 && Math.max(...ribbons)-Math.min(...ribbons)<1.e-4,id+' ribbon response');
   r.ribbonPeakMm=ribbons[0];
 }
 d.hairStyle(0);d.solveGuides(0,0,1,0);verify();
 assert(!d.activeHair());
 for(let i=0;i<T.length;i+=12)assert.equal(T[i+4]**2+T[i+5]**2+T[i+6]**2,0);
 assert(r.presets[0].peak[1]<r.presets[1].peak[1]&&r.presets[1].peak[1]<r.presets[2].peak[1]);
 console.log(id,n,r.cut.join('/'),r.presets.map(x=>x.peak[1]).join('/'),'settled worst',Math.max(...r.presets.map(x=>x.settle[2])));
 result.push(r);
}
fs.writeFileSync(dir+'/hair_metrics.json',JSON.stringify(result,null,2)+'\n');
