// Render the same pixels, independently, with the desktop compiler and
// the isolated Wasm instance. The raw RGBA files come from RenderLessons.
'use strict';
const fs=require('fs'),assert=require('assert').strict,path=require('path');
const [wb,dir]=process.argv.slice(2);
const mod=new WebAssembly.Module(fs.readFileSync(wb));
assert.equal(WebAssembly.Module.imports(mod).length,0);
const d=new WebAssembly.Instance(mod).exports;
const memory=new Uint8Array(d.memory.buffer);
function utf8(p){return new TextDecoder().decode(memory.subarray(p,memory.indexOf(0,p)))}
assert.equal(d.labSize(),100);assert.equal(d.labTopic(),1);
assert.equal(d.labRender(0,0,0,320),0);assert.equal(d.labRender(1,42,7,4096),0);
const trace=[];
let vectors=0,bytesOff=0,worst=0,failed=0;
for(let id=1;id<=100;id++){
 d.labSelect(id);
 assert.equal(d.labValue(),d.labSpec(id,2));
 const frame=d.labTime(),n=d.labSpec(id,2),lo=d.labSpec(id,0),hi=d.labSpec(id,1);
 let tag=utf8(d.labText(id,0,0));
 assert(tag.length>0);assert(utf8(d.labText(id,2,0)).length>0);
 d.labSet(hi+1);assert.equal(d.labValue(),hi);d.labSet(lo-1);assert.equal(d.labValue(),lo);
 d.labPress(184);assert.equal(d.labValue(),n);
 if(d.labSpec(id,6)){
    d.labPress(186);assert(d.labPaused());assert.equal(d.labTime(),frame+1);
    d.labAdvance(.1);assert.equal(d.labTime(),frame+1);d.labPress(184);
 }
 const start=performance.now();let total=0,max=0,changed=0;
 for(let side=0;side<2;side++){
    let mode=side?'ref':'live';
    const v=side?d.labSpec(id,3):n;
    const file=path.join(dir,String(id).padStart(3,'0')+'-'+mode+'.rgba');
    const src=fs.readFileSync(file),w=Math.sqrt(src.length/2);
    const start=d.labRender(id,v,frame,w);assert(start>0);
    const out=memory.subarray(start,start+src.length);
    for(let k=0;k<out.length;++k){
        const err=Math.abs(out[k]-src[k]);
        if(err){++changed;total+=err;max=Math.max(max,err)}
    }
    vectors+=out.length/4;
 }
 const elapsed=performance.now()-start;
 trace.push([id,tag,changed,total,max,elapsed.toFixed(2)].join('\t'));
 worst=Math.max(worst,max);bytesOff+=changed;
 // Edge classifications can differ by one ULP in shader-like operations.
 if(total>25)failed++;
}
console.log(trace.join('\n'));
console.log({topics:trace.length,pixels:vectors,bytesOff,worst,failed});
assert.equal(failed,0);
