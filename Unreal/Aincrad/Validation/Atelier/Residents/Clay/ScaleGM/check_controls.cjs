const fs=require('fs'),assert=require('assert');
const dir=process.argv[2],solver=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(dir+'/ResidentDesk.wasm'))).exports;
const v=fs.readFileSync(dir+'/native.txt','utf8').trim().split(/\s+/).map(Number);
assert.equal(solver.channelCount(),40);assert.equal(solver.guideKnots(),9);
// Check the catalog default as well as both distinct UI reset paths.
assert.equal(solver.valueOf(34),0);assert(solver.valueOf(35)>0);
solver.hairStyle(1);assert.equal(solver.valueOf(34),94);
solver.hairStyle(0);assert.equal(solver.valueOf(34),0);
solver.hairStyle(2);solver.restore();assert.equal(solver.valueOf(34),0);
let p=0,worst=0;
function eq(value){
  const other=v[p++];
  worst=Math.max(worst,Math.abs(value-other));
  assert(Math.abs(value-other)<1e-7, p+' '+value+' '+other);
}
for(let i=0;i<8;i++){
 solver.pick(i);
 for(let j=0;j<solver.channelCount();j++){solver.setValue(j,(i*37+j*59)%270-48);eq(solver.valueOf(j))}
 for(let j=0;j<7;j++){solver.changeMood(j);for(let k=0;k<20;k++)eq(solver.valueOf(k))}
 solver.changeMood(1);solver.changeFinish(2);
 let input=new Float32Array(solver.memory.buffer,solver.bufferIn(),14*5);
 for(let j=0;j<14;j++)input.set([j*4-26,15,17-j*7,1,-5],5*j);
 solver.deform(14,0,30,-59,21,0,0,0);
 for(const n of new Float32Array(solver.memory.buffer,solver.bufferOut(),42))eq(n);
 for(const n of new Float64Array(solver.memory.buffer,solver.lamps(),9))eq(n);
 solver.restore();solver.clearGuides();
 const buf=new Float32Array(solver.memory.buffer,solver.guideInput(),27);
 for(let k=0;k<8;k++){
   for(let m=0;m<9;m++)buf.set([(k%2?1:-1)*(21+(i+1)*m),-39-k*17-2.5*m,87-(18+k*4+i)*m],m*3);
   eq(solver.addGuide(k,.42+.071*k,.037*k));
 }
 const matrices=new Float32Array(solver.memory.buffer,solver.guideTexture(),8*9*12);
 for(let style=0;style<4;style++){
   solver.hairStyle(style);solver.setValue(30,71+i*9);
   for(let j=30;j<40;j++)eq(solver.valueOf(j));
   for(let tick=0;tick<5;tick++){
     if(tick===3)solver.setValue(39,0);
     if(tick===4)solver.setValue(39,100);
     eq(solver.solveGuides(tick*.15,tick?9:0,tick===0?1:0,tick*.25));
     for(const n of matrices)eq(n);
   }
 }
 solver.restore();solver.setValue(38,80);solver.setValue(39,100);
 for(let k=30;k<39;k++)for(let step=0;step<4;step++)for(let bank=0;bank<2;bank++){
   const level=solver.spec(k,bank);
   eq(solver.solveTrial(step*.15,step?9:0,step===0?1:0,step/3,bank,k,level));
   for(let j=0;j<3;j++)eq(solver.trialMetric(bank,j));
   for(const n of matrices)eq(n);
 }
}
assert(p===v.length);console.log('PASS native and WASM matched '+p+' values, worst absolute delta '+worst);
