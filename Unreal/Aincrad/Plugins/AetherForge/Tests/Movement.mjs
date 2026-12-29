// Run with node --experimental-default-type=module Movement.mjs URL TMPDIR.
// Tests load the same freestanding module and the same buffers as the viewport.
import {Tissue,demo,cameraAt} from '../Tools/CharacterRoom/dynamics.js';
import {writeFileSync,mkdirSync} from 'node:fs';
import assert from 'node:assert/strict';
const base=process.argv[2]??'http://127.0.0.1:46186/';
const scratch=process.argv[3];
const raw=async s=>{let r=await fetch(new URL(s,base));assert.equal(r.status,200);return r.arrayBuffer()};
const module=await WebAssembly.compile(await raw('Tissue.wasm'));
const add=(p,d,t)=>p.map((v,i)=>v+t*d[i]);
const delta=(p,q)=>p.map((v,i)=>v-q[i]);
const dot=(p,q)=>p.reduce((a,v,i)=>a+v*q[i],0);
const length2=v=>dot(v,v);
function edge(p,a,b){
 const v=delta(b,a);
 return length2(delta(p,add(a,v,Math.max(0,Math.min(1,dot(delta(p,a),v)/Math.max(1.e-9,length2(v)))))))
}
function distance2(p,a,b,c){
 const d=delta(p,a),x=delta(b,a),y=delta(c,a);
 const xx=dot(x,x),yy=dot(y,y),xy=dot(x,y),dx=dot(d,x),dy=dot(d,y);
 const determinant=xx*yy-xy*xy;
 if(determinant>1.e-10){
   const u=(dx*yy-dy*xy)/determinant,w=(dy*xx-dx*xy)/determinant;
   if(u>=0&&w>=0&&u+w<=1)return Math.max(0,length2(d)-u*dx-w*dy)
 }
 return Math.min(edge(p,a,b),edge(p,b,c),edge(p,c,a))
}
const variants=[demo,{...demo,'height-mm':1490,'span-mm':1510,'hip-ratio':.565,soft:.6,chest:.55,frame:.87,'press-mm':25},
 {...demo,'height-mm':1850,'span-mm':1900,'hip-ratio':.48,frame:1.16,soft:1.45,chest:1.35,'press-mm':25,compliance:1.5,damping:.22,support:0}];
for(let [id,v] of variants.entries()){
 let q=new URLSearchParams({wear:'base',hair:0});
 for(let k of ['height-mm','span-mm','frame','hip-ratio','chest','soft'])q.set(k,v[k]);
 const m=new Tissue(new WebAssembly.Instance(module).exports,await raw('/exercise?'+q));
 let min=Infinity,max=-Infinity,gap=Infinity,penetration=0,depth=0,deep=0,vol=0,final=0;
 const data=m.output,idx=m.indices;
 const pt=i=>[data[8*i],data[8*i+1],data[8*i+2]];
 let surfaceMin=Infinity,surfaceMax=-Infinity;
 function intrusion(pad){
    let [x,y,z,r]=pad,worst=0;
    for(let i=0;i<idx.length;i+=3){
        const ia=8*idx[i],ib=8*idx[i+1],ic=8*idx[i+2];
        if(Math.min(data[ia],data[ib],data[ic])>x+r||Math.max(data[ia],data[ib],data[ic])<x-r||
           Math.min(data[ia+2],data[ib+2],data[ic+2])>z+r||Math.max(data[ia+2],data[ib+2],data[ic+2])<z-r||
           Math.max(data[ia+1],data[ib+1],data[ic+1])<y-r)continue;
        worst=Math.max(worst,r-Math.sqrt(distance2(pad.slice(0,3),pt(idx[i]),pt(idx[i+1]),pt(idx[i+2]))));
    }
    return worst;
 }
 m.solve(0,v);const neutral=data.slice();
 const stop=id?180:720;
 if(scratch){mkdirSync(scratch,{recursive:true});writeFileSync(scratch+'/'+id+'-triangles.bin',Buffer.from(idx.buffer,idx.byteOffset,idx.byteLength))}
 for(let frame=0;frame<=stop;frame++){
    let t=frame*12/stop;
    const info=m.solve(t,v),s=info.measure;
    surfaceMin=Math.min(surfaceMin,s[11]);surfaceMax=Math.max(surfaceMax,s[11]);
    let ztop=-Infinity;
    for(let i=2;i<data.length;i+=8)ztop=Math.max(ztop,data[i]);
    min=Math.min(min,s[2]);max=Math.max(max,s[2]);vol=Math.max(vol,s[8]);depth=Math.max(depth,s[5]);deep=Math.max(deep,s[6]);
    if(scratch&&[0,34,35,36,106,121,131,139,180].includes(frame*180/stop)){
       writeFileSync(scratch+'/'+id+'-pose-'+frame+'.bin',Buffer.from(data.buffer,data.byteOffset,data.byteLength))
    }
    // Both eyes have the same measured height. A sphere circumscribing the
    // full near rectangle must stay above every vertex of the garment.
    for(let eye of [-1,1])for(let pitch of [40,62,81,90]){
        const c=cameraAt(t,{...v,'ipd-mm':74,'pitch-deg':pitch},m.h,eye,true);
        let radius=c.near*Math.hypot(1,c.tan,c.tan*960/872);
        gap=Math.min(gap,c.pos[2]-ztop-radius);
    }
    if(info.alpha>0)penetration=Math.max(penetration,intrusion(info.pad));
    if(frame===stop)for(let i=0;i<data.length;i+=8)for(let j=0;j<3;j++)final=Math.max(final,Math.abs(data[i+j]-neutral[i+j]));
 }
 let manualError=0,manualCount=0;
 for(let i=-12;i<=12;i++)for(let mm of [1,12,25]){
    m.manualX=i*1.24/12;
    const probe=m.solve(0,{...v,'press-mm':mm},true);
    penetration=Math.max(penetration,intrusion(probe.pad));
    manualError=Math.max(manualError,Math.abs(probe.measure[5]-mm));
    manualCount++;
 }
 let baseline=m.solve(2.31,v).measure;
 m.solve(10,v);assert.deepEqual(m.solve(2.31,v).measure,baseline);
 let high=m.solve(2.31,{...v,support:1}).measure;
 let low=m.solve(2.31,{...v,support:0}).measure;
 let test={id,frames:stop+1,min,max,surfaceMin,surfaceMax,gap,penetration,manualCount,manualError,depth,deep,vol,final,high:high[2],low:low[2]};
 console.log(JSON.stringify(test));
 assert(gap>0&&penetration<.05&&manualError<.12&&vol<.25&&final<.05&&min<0&&max>0&&deep>0&&deep<depth);
}
