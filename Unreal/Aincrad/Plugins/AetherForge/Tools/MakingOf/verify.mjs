// Numerical audit of the data behind the moving performance, independent
// of the renderer. Sample every sole vertex from the exported courier.
import {readFileSync} from 'node:fs';
import {join} from 'node:path';
import assert from 'node:assert/strict';
import {duration,shot,fps} from './timeline.js';
const root=process.argv[2];
const meta=JSON.parse(readFileSync(join(root,'shot.json')));
let boot=[[],[]];
for(let group of ['base','portrait','actor']){
 const packet=readFileSync(join(root,group+'.mesh'));
 let n=packet.readUInt32LE(4),m=packet.readUInt32LE(8);
 assert.equal(n,meta[group].vertices);
 assert.equal(m/3,meta[group].triangles);
 assert.equal(packet.length,16+80*n+4*m);
 if(group!=='actor')continue;
 for(let i=0;i<n;i++){
    const j=16+80*i;
    if(packet[j+27]!==44)continue;
    const x=packet.readFloatLE(j),y=packet.readFloatLE(j+4),z=packet.readFloatLE(j+8);
    boot[x<0?0:1].push([y-.019,z-.07407])
 }
}
assert(boot.every(b=>b.length>50));
let gap=Infinity,stanceGap=0,checks=0,rail=Infinity;
for(let frame=0;frame<fps*duration;frame++){
 let t=frame/fps,S=shot(t),g=S.g;
 assert([S.span,S.ax,S.lens,S.hem,S.tail,...S.cam,...g.A,...g.B].every(Number.isFinite));
 if(t>43.96)rail=Math.min(rail,2.066-Math.abs(S.cam[0]*S.lens*S.span+S.focus[0]));
 if(t<32.15)continue;
 for(let j=0;j<2;j++){
    const [a,b,r,u]=j?g.B:g.A;
    const heel=.85849-g.lower-.40853*Math.cos(a)-.37589*Math.cos(b);
    const h=Math.min(...boot[j].map(([y,z])=>heel+y*Math.sin(r)+z*Math.cos(r)));
    gap=Math.min(gap,h);
    if(g.moving===1&&u<.603-.22*g.run){stanceGap=Math.max(stanceGap,Math.abs(h));checks++}
 }
}
console.log(JSON.stringify({frames:duration*fps,bootPoints:boot[0].length+boot[1].length,checks,minSoleMm:gap*1000,maxSupportErrorMm:stanceGap*1000,minRailMm:rail*1000}));
assert(gap>-.0003&&stanceGap<.0003&&checks>1350&&rail>0);
assert(meta.trunk.every(v=>v.length>10)&&meta.guides.length>=90);
assert(meta.simulation.frames===121&&meta.simulation.nodes===1540&&meta.simulation.layerSamples>0);
