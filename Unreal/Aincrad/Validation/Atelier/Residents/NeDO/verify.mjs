// Replay the exact same samples and compare every float emitted by both builds.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {performance} from 'node:perf_hooks';

const [folder,...roles] = process.argv.slice(2);
const matrix = roles[0]==='--matrix' ? roles.splice(0,2)[1] : null;
if(matrix!==null)assert(matrix && path.resolve(matrix)!==path.resolve(folder));
if(!folder) throw new Error('Usage: node verify.mjs CACHE [A02 K03 ...]');
const bytes = fs.readFileSync(path.join(folder,'tools/Groom.wasm'));
const mod = new WebAssembly.Module(bytes);
assert.deepEqual(WebAssembly.Module.imports(mod),[]);
const e = new WebAssembly.Instance(mod,{}).exports;
const tested = roles.length ? roles : fs.readdirSync(folder).filter(code => /^[AK]0[1-4]$/.test(code));
assert(tested.length>0);
for (const code of tested) {
    const read = name => fs.readFileSync(path.join(folder,code,name));
    const m = JSON.parse(read('manifest.json'));
    const binding=read('bind.bin');
    assert(binding.length<=e.groomCapacity());
    const input=new Uint8Array(e.memory.buffer,e.groomInput(),binding.length);
    input.set(binding);
    const bind=()=>assert.equal(e.groomBind(binding.length),m.guides);
    assert.equal(e.groomBind(binding.length-1),0);
    input[0]^=0x80;
    assert.equal(e.groomBind(binding.length),0);
    assert.equal(e.groomStep(0,0,1,0,0,0,0),0);
    input.set(binding);
    bind();
    const stride=m.guides*m.knots*32;
    const view=Buffer.from(e.memory.buffer,e.groomOutput(),stride);
    assert.equal(e.groomTune(.12,1,1),0);
    assert.equal(e.groomTune(1,2.02,1),0);
    assert.equal(e.groomTune(1,1,NaN),0);
    assert.equal(e.groomStyle(-.001),0);
    assert.equal(e.groomStyle(1.01),0);
    const samples=[];
    let frames=0;
    for(const clip of m.clips) {
        e.groomReset();
        assert.equal(e.groomSteps(),0);
        const motion=read(clip.name+'.input'), native=read(clip.file);
        assert.equal(native.length,clip.count*stride);
        assert.equal(motion.length,clip.count*28);
        for(let i=0;i<clip.count;i++){
            const args=new Float32Array(motion.buffer,motion.byteOffset+i*28,7);
            const start=performance.now();
            assert.equal(e.groomStep(...args),1);
            const elapsed=performance.now()-start;
            if(i>0)samples.push(elapsed);
            assert.equal(e.groomSteps(),i*2);
            const expected=native.subarray(i*stride,(i+1)*stride);
            if (!view.equals(expected)) {
                const j=view.findIndex((x,k)=>x!==expected[k]);
                throw new Error([code,clip.name,i,'byte',j,view.readFloatLE(j&~3),expected.readFloatLE(j&~3)].join(' '));
            }
            if(i===95){
                assert.equal(e.groomStep(...args),1);
                assert.equal(e.groomStep(NaN,0,1,0,0,0,0),0);
                assert.equal(e.groomStep(args[0]+.1,0,.3,0,0,0,0),0);
                assert.equal(e.groomSteps(),i*2);
                assert(view.equals(expected));
            }
        }
        frames+=clip.count;
        // A long break and backward seek both re-anchor, without borrowed velocity.
        for(const time of [10,0]){
            assert.equal(e.groomStep(time,0,1,0,0,0,0),1);
            assert.equal(e.groomSteps(),0);
            assert(view.equals(native.subarray(0,stride)));
        }
    }
    // A reset keeps material parameters. A bind starts in untreated hair.
    const steady=()=>{
        e.groomReset();
        for(let i=0;i<=12;++i)assert.equal(e.groomStep(i/60,0,1,0,5,-1,0),1);
        return Buffer.from(view);
    };
    const free=steady();
    assert(e.groomStyle(1));
    const held=steady();
    assert(!held.equals(free));
    assert(held.equals(steady()));
    assert(e.groomStyle(.5));
    const half=steady();
    assert(!half.equals(free)&&!half.equals(held));
    assert(e.groomTune(1,1,0));
    const calm=steady();
    assert(e.groomTune(1,1,1));
    e.groomReset();
    for(let i=0;i<=12;++i)assert(e.groomStep(i/60,0,1,0,0,0,0));
    assert(calm.equals(view));
    bind();
    assert(steady().equals(free));
    if(matrix)exercise(code,m,e,view);
    samples.sort((a,b)=>a-b);
    const ms=p=>+samples[Math.floor(p*samples.length)].toFixed(4);
    console.log(JSON.stringify({code,frames,bytes:stride*frames,p50ms:ms(.5),p95ms:ms(.95),p99ms:ms(.99)}));
}

// Optional additional captures, using WebAssembly as it runs in the editor.
// Each clip is deliberately independent so it can be replayed on its own.
function exercise(code,manifest,api,view){
    const dir=path.join(matrix,code);
    fs.mkdirSync(dir,{recursive:true});
    const clips=[];
    const shoot=(name,options,hold,frames)=>{
        assert(api.groomTune(...options));assert(api.groomStyle(hold));
        api.groomReset();
        const file=name+'.f32',fd=fs.openSync(path.join(dir,file),'w');
        try{
            for(const {time,angle,wind} of frames){
                assert(api.groomStep(time,angle,Math.cos(angle),Math.sin(angle),...wind));
                assert.equal(fs.writeSync(fd,view),view.length);
            }
        }finally{fs.closeSync(fd)}
        clips.push({name,file,count:frames.length,frames,options,hold});
    };
    for(const {name,frames} of manifest.clips){
        for(const k of [.45,2])for(const d of [.45,2])shoot(name+'-'+k+'-'+d,[k,d,2],0,frames);
        shoot(name+'-firm',[1,1,1],1,frames);
    }
    const at=name=>manifest.clips.find(c=>c.name===name)?.frames;
    const gust=at('gust'),stop=at('stop');
    if(gust&&stop){
        const combined=stop.map((f,i)=>({...f,wind:gust[i].wind}));
        shoot('soft',[.45,.45,2],0,combined);
        shoot('hard',[2,2,2],0,combined);
        const ramp=t=>.5-.5*Math.cos(Math.PI*Math.min(1,Math.max(0,t)));
        shoot('reverse',[1,1,1],0,stop.map(({time},i)=>({time,angle:0,
            wind:i<14||i>=130?[0,0,0]:i<63?[8,0,.3]:[-8,0,-.25]})));
        shoot('flick',[.5,.6,1.25],0,stop.map(({time},i)=>({time,
            angle:1.1*ramp((time-.2)/.3)-2.2*ramp((time-.5)/.48)+1.1*ramp((time-1.2)/.55),
            wind:i<16||i>=132?[0,0,0]:[0,5,-.5]})));
    }
    fs.writeFileSync(path.join(dir,'manifest.json'),JSON.stringify({...manifest,clips}));
}
