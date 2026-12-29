// Test the actual published curves, not a toy strand. The pair must produce
// identical transforms to two separate single-resident runs driven by the
// same forces. Only the varied input can differ.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const [build,gm]=process.argv.slice(2);
const w=new WebAssembly.Module(fs.readFileSync(path.join(build,'ResidentDesk.wasm')));
const d=new WebAssembly.Instance(w).exports,solo=new WebAssembly.Instance(w).exports;
const gust=j=>Math.max(0,Math.min(1,j/60/.22,(1.42-j/60)/.32));
const metrics=[],name=['length','lift','volume','flare','hold','stiffness','damping','gravity','wind'];
const values=[[80,125],[20,85],[20,85],[20,85],[20,90],[20,90],[15,85],[30,130],[0,80]];
let cases=0,points=0,anchors=0;
for(const [role,code] of ['A01','A02','A03','A04','K01','K02','K03','K04'].entries()){
 const data=fs.readFileSync(path.join(gm,'residents',code+'.face'));
 const base=4+data.readUInt32LE(0),info=JSON.parse(data.toString('utf8',4,base));
 const n=info.guideCount,source=new Float32Array(data.buffer,data.byteOffset+base+info.guideOffset,30*n);
 const links=new Float32Array(data.buffer,data.byteOffset+base+info.parentOffset,2*n);
 const long=Array.from({length:n},(_,i)=>source[30*i]).includes(1);
 let core=[],ribbons=[],pins=[];
 for(let i=0;i<n;i++){
   const zone=source[30*i];if(zone===(long?1:0))core.push(i);
   if(zone===7)ribbons.push(i);
   if(links[2*i]<0)pins.push(i*108+4);if(zone===5)pins.push(i*108+100);
 }
 assert(core.length);
 const buffer=driver=>new Float32Array(driver.memory.buffer,driver.guideTexture(),n*108);
 for(const solver of [d,solo]){
   solver.pick(role);solver.restore();solver.clearGuides();
   const input=new Float32Array(solver.memory.buffer,solver.guideInput(),27);
   for(let i=0;i<n;i++){
     const k=i*30;input.set(source.subarray(k+3,k+30));
     assert.equal(solver.addGuide(source[k],source[k+1],source[k+2]),i);
     assert.equal(solver.parentGuide(i,links[2*i],links[2*i+1]),1);
   }
 }
 const raw=buffer(d),other=buffer(solo);
 const init=solver=>{solver.restore();solver.setValue(38,80);solver.setValue(39,100)};
 const state=()=>Array.from({length:40},(_,k)=>d.valueOf(k));
 const same=(x,y)=>{assert(x.every((a,i)=>a===y[i]&&Number.isFinite(a)));points+=x.length};
 const arc=()=>{
   let sum=0;
   for(const i of core)for(let k=108*i+12;k<108*(i+1);k+=12){
     let l=0;for(let c=0;c<3;c++)l+=(raw[k+c]+raw[k+c+4]-raw[k+c-12]-raw[k+c-8])**2;
     sum+=Math.sqrt(l);
   }
   return sum*1000/core.length;
 };
 const pair={id:code,main:core.length,curves:n-(info.ribbons||0),ribbons:ribbons.length,tests:{}};
 for(const [column,choices] of values.entries()){
   const key=30+column,tag=name[column];
   init(d);const saved=state(),rev=d.serial();
   const at=(b,k)=>{assert.equal(d.solveTrial(k/60,k?1:0,k?0:1,gust(k),b,key,choices[b]),n)};
   const runs=[];
   for(let j=0;j<=192;j++){
      let left;
      for(let bank=0;bank<2;bank++){
        at(bank,j);
        assert.equal(d.trialMetric(bank,2),core.length);
        const mm=d.trialMetric(bank,0),delta=d.trialMetric(bank,1);
        if(!j){runs.push({value:choices[bank],arcMm:mm,peakMm:0,peakFrame:0,maxArcDrift:0});assert(delta<1e-9)}
        const tick=runs[bank];
        if(delta>tick.peakMm){tick.peakMm=delta;tick.peakFrame=j}
        if(j===42)tick.at700ms=delta;
        tick.maxArcDrift=Math.max(tick.maxArcDrift,Math.abs(tick.arcMm-mm));
        if(j===192){tick.returnMm=delta;assert(delta<.002,code+' remaining offset at 3.20 s')}
        for(const index of pins){
            assert.equal(raw[index]**2+raw[index+1]**2+raw[index+2]**2,0);anchors++;
        }
        if(!bank&&key!==38)left=ribbons.map(i=>raw.slice(i*108,i*108+108));
        if(bank&&key!==38)ribbons.forEach((i,r)=>same(left[r],raw.subarray(i*108,i*108+108)));
        if(j%32===0)assert(Math.abs(mm-arc())<.001);
      }
   }
   // Distinguish a lightly damped tail still moving at the end of the
   // display window from a displacement that never settles.
   for(let bank=0;bank<2;bank++){
     for(let j=193;j<=252;j++)at(bank,j);
     runs[bank].laterMm=d.trialMetric(bank,1);
     assert(runs[bank].laterMm<.001,code+' remaining offset at 4.20 s');
     assert(runs[bank].maxArcDrift<.01,code+' mean arc drift');
   }
   if(key>=34)assert(Math.abs(runs[0].arcMm-runs[1].arcMm)<.01,code+' forces changed the cut');
   // Interleave A and B, then reverse both samples and compare to standalone.
   for(let bank=0;bank<2;bank++){
     init(solo);solo.setValue(key,choices[bank]);solo.setValue(39,100);
     for(let j=0;j<=42;++j){
       assert.equal(solo.solveGuides(j/60,j?1:0,!j?1:0,gust(j)),n);
       const target=1-bank;
       assert.equal(d.solveTrial(j/60,j?1:0,!j?1:0,gust(j),target,key,choices[bank]),n);
       if(j===0||j===42)same(raw,other);
     }
   }
   assert.deepEqual(state(),saved);assert.equal(d.serial(),rev);
   assert(runs[0].arcMm>0&&runs[1].arcMm>0);
   if(key===30)assert(runs[0].arcMm<runs[1].arcMm);
   if(key===35)assert(runs[0].peakMm>runs[1].peakMm);
   if(key===38)assert(runs[0].peakMm<1e-6&&runs[1].peakMm>0);
   cases++;pair.tests[tag]=runs;
 }
 for(const slot of [-1,2])assert.equal(d.solveTrial(0,0,1,1,slot,30,100),-1);
 for(const k of [29,39,40])assert.equal(d.solveTrial(0,0,1,1,0,k,80),-1);
 for(const v of [69,136])assert.equal(d.solveTrial(0,0,1,1,0,30,v),-1);
 metrics.push(pair);
 console.log(code,'main',core.length,'length',pair.tests.length.map(a=>a.arcMm.toFixed(2)).join('/'),'stiffness peak',pair.tests.stiffness.map(a=>a.peakMm.toFixed(2)).join('/'),'worst drift',Math.max(...Object.values(pair.tests).flat().map(a=>a.maxArcDrift)).toFixed(2));
}
fs.writeFileSync(path.join(build,'ab.json'),JSON.stringify({wind:80,step:1/60,metrics,cases,points,anchors},null,2)+'\n');
console.log('PASS',cases,'pairs',points,'scalar checks',anchors,'pinned samples');
