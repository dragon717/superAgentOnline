// A short, local, fixed-step simulation is computed by the native Wear solver.
// Transfer sparse guide displacements to the loaded GLB only. No file edits.
export function fitting({current,focus,studio,invalidate,onState,stopRequest}){
  const panel=document.createElement('div');
  panel.id='clothPanel';panel.hidden=true;
  panel.innerHTML=`
   <div class="clothControls">
    <strong>NeDO <small>60 Hz</small></strong>
    <label>收紧 <input type="range" id="fitCloth" min="0" max="10" step=".5" value="6"><output id="fitClothText"></output></label>
    <label>风力 <input type="range" id="windCloth" min="0" max="8" step=".5" value="3"><output id="windClothText"></output></label>
    <div class="clothButtons"><button id="pauseCloth">暂停</button><button id="runCloth" hidden>重试</button></div>
   </div>
   <div class="clothReadout"><input aria-label="解算时间" id="clothFrame" type="range" min="0" max="120" value="0" step="1">
   <output id="clothTime">0.00 s</output><span id="clothResult" role="status"></span></div>`;
  document.getElementById('toolbar').after(panel);
  const $=id=>panel.querySelector('#'+id);
  const fit=$('fitCloth'),wind=$('windCloth'),frame=$('clothFrame'),pause=$('pauseCloth'),note=$('clothResult');
  const labels=()=>{$('fitClothText').textContent=Number(fit.value).toFixed(1)+'%';$('windClothText').textContent=Number(wind.value).toFixed(1)};
  labels();
  let id='',ticket=0,flight=null,raf=0,session=null,playing=false,cursor=0,origin=0,lastTime=0;
  const say=(text,tip='')=>{note.textContent=text;note.title=tip};
  const clock=n=>{cursor=n;frame.value=String(n);$('clothTime').textContent=(n/30).toFixed(2)+' s'};
  function suspend(){
    if(raf)cancelAnimationFrame(raf);
    raf=0;playing=false;pause.textContent=cursor>=120?'重播':'继续';
  }
  function clear(){
    ticket++;flight?.abort();flight=null;suspend();
    if(session){
      const {gpu,bindings,layer}=session;
      if(!gpu.isContextLost()&&studio()?.data.get(id)===layer){
        for(const b of bindings){
          gpu.bindBuffer(gpu.ARRAY_BUFFER,b.part.buffers[0]);
          gpu.bufferSubData(gpu.ARRAY_BUFFER,0,b.part.rest);
          if(b.normal){gpu.bindBuffer(gpu.ARRAY_BUFFER,b.part.buffers[1]);gpu.bufferSubData(gpu.ARRAY_BUFFER,0,b.part.restNormal)}
        }
        gpu.bindBuffer(gpu.ARRAY_BUFFER,null);
      }
      session=null;invalidate();
    }
    clock(0);pause.disabled=true;frame.disabled=true;
  }
  function reset(){
    if(!id)return;
    clear();id='';panel.hidden=true;stopRequest();onState();
  }
  function valid(){
    const row=current();
    return !!(row&&row.id===id&&row.dressed&&row.kind==='npc');
  }
  function sync(){
    if(!panel.hidden&&!valid())reset();
  }
  function parse(buffer,layer){
    const len=new DataView(buffer).getUint32(0,true);
    if(!len||len>65536||len%4)throw Error('解算数据头无效');
    const meta=JSON.parse(new TextDecoder().decode(new Uint8Array(buffer,4,len)));
    if(meta.id!==id||meta.meshBytes!==layer.fileBytes||meta.frames!==121||meta.fps!==30)
      throw Error('衣样已变化，请重载模型');
    const at=4+len,motion=new Float32Array(buffer,at+meta.mapBytes);
    if(motion.length!==meta.nodes*meta.frames*3||!meta.mainAccepted)throw Error('解算序列不完整');
    let bindings=[];
    for(const map of meta.parts){
      let part=layer.parts.find(q=>q.name===map.name);
      if(!part?.rest||part.rest.length!==3*map.count)throw Error('模型版本与裁片不符');
      let table=new Int16Array(buffer,at+map.offset,map.count*8);
      let dest=part.rest.slice(),normal=part.restNormal?new Float32Array(dest.length):null;
      bindings.push({part,table,dest,normal});
    }
    return {meta,bindings,motion,layer,gpu:studio().gl};
  }
  function normals(p,tri,n){
    n.fill(0);
    for(let k=0;k<tri.length;k+=3){
      const a=tri[k]*3,b=tri[k+1]*3,c=tri[k+2]*3;
      const x=p[b]-p[a],y=p[b+1]-p[a+1],z=p[b+2]-p[a+2];
      const X=p[c]-p[a],Y=p[c+1]-p[a+1],Z=p[c+2]-p[a+2];
      const u=y*Z-z*Y,v=z*X-x*Z,w=x*Y-y*X;
      n[a]+=u;n[a+1]+=v;n[a+2]+=w;n[b]+=u;n[b+1]+=v;n[b+2]+=w;n[c]+=u;n[c+1]+=v;n[c+2]+=w;
    }
    for(let j=0;j<n.length;j+=3){
      const f=1/Math.sqrt(n[j]*n[j]+n[j+1]*n[j+1]+n[j+2]*n[j+2]+1.e-30);
      n[j]*=f;n[j+1]*=f;n[j+2]*=f;
    }
  }
  function render(n){
    if(!session)return;
    const {gpu,bindings,layer,motion:d,meta}=session;
    if(!valid()||gpu.isContextLost()||studio().data.get(id)!==layer){reset();return}
    const offset=n*meta.nodes*3;
    for(const b of bindings){
      let {table:t,dest:p,part,normal}=b,src=part.rest;
      for(let i=0,j=0;i<t.length;i+=8,j+=3){
        const A=offset+3*t[i],B=offset+3*t[i+1],C=offset+3*t[i+2],D=offset+3*t[i+3];
        const a=t[i+4]/32000,b=t[i+5]/32000,c=t[i+6]/32000,e=t[i+7]/32000;
        p[j]=src[j]+a*d[A]+b*d[B]+c*d[C]+e*d[D];
        p[j+1]=src[j+1]+a*d[A+1]+b*d[B+1]+c*d[C+1]+e*d[D+1];
        p[j+2]=src[j+2]+a*d[A+2]+b*d[B+2]+c*d[C+2]+e*d[D+2];
      }
      gpu.bindBuffer(gpu.ARRAY_BUFFER,part.buffers[0]);gpu.bufferSubData(gpu.ARRAY_BUFFER,0,p);
      if(normal){
        normals(p,part.triangles,normal);
        gpu.bindBuffer(gpu.ARRAY_BUFFER,part.buffers[1]);gpu.bufferSubData(gpu.ARRAY_BUFFER,0,n?normal:part.restNormal);
      }
    }
    gpu.bindBuffer(gpu.ARRAY_BUFFER,null);
    let radius=0;
    for(let i=0;i<24;i++){
      const j=offset+(meta.nodes-120+i)*3;
      radius=Math.max(radius,Math.hypot(d[j],d[j+1],d[j+2]));
    }
    clock(n);invalidate();
    say('腰部让位 '+(radius*1000).toFixed(1)+' mm　·　接缝 '+meta.seamMm.toFixed(2)+' mm',
        meta.solver+'　｜　主衣片采纳 '+meta.mainAccepted+' 次修正　｜　最大代理穿入 '+meta.bodyMm.toFixed(3)+' mm');
  }
  function play(){
    if(!session)return;
    if(cursor>=120)render(0);
    playing=true;pause.textContent='暂停';
    origin=performance.now()-cursor*1000/30;lastTime=performance.now();
    function tick(now){
      if(!playing||!session)return;
      if(document.hidden||now-lastTime>800){origin+=now-lastTime}
      lastTime=now;
      const n=Math.max(0,Math.min(120,Math.floor((now-origin)*.030)));
      if(n!==cursor)render(n);
      if(n>=120){suspend();return}
      if(playing)raf=requestAnimationFrame(tick);
    }
    raf=requestAnimationFrame(tick);
  }
  async function solve(){
    clear();
    if(!valid()){reset();return}
    const seq=ticket,row=current(),controller=new AbortController();
    flight=controller;$('runCloth').hidden=true;say('正在计算 '+row.name+' 的衣样…');
    try{
      const parameters=new URLSearchParams({id,fit:(Number(fit.value)/10).toFixed(3),wind:wind.value});
      const res=await fetch('/cloth/run?'+parameters,{cache:'no-store',signal:controller.signal});
      if(!res.ok)throw Error('解算器不可用，请重算或重新启动尺度 GM');
      const buffer=await res.arrayBuffer();
      if(seq!==ticket||!valid())return;
      const limit=performance.now()+9000;
      let layer=studio().data.get(id);
      while(!layer||layer.version!==row.folder+'/'+row.glb){
        if(seq!==ticket||!valid())return;
        if(performance.now()>limit)throw Error('精模载入未完成，请重算');
        await new Promise(r=>setTimeout(r,50));layer=studio().data.get(id);
      }
      if(seq!==ticket||!valid())return;
      session=parse(buffer,layer);flight=null;pause.disabled=false;frame.disabled=false;
      render(0);play();
    }catch(e){
      if(seq===ticket&&e.name!=='AbortError'){clear();say(e.message);$('runCloth').hidden=false}
    }
  }
  function open(){
    if(!panel.hidden)return
    const r=current();if(!r?.dressed||r.kind!=='npc')return;
    id=r.id;panel.hidden=false;onState();
    focus();solve();
  }
  fit.oninput=wind.oninput=labels;fit.onchange=wind.onchange=solve;
  pause.onclick=()=>playing?suspend():play();
  frame.oninput=()=>{suspend();render(Number(frame.value));pause.textContent=cursor>=120?'重播':'继续'};
  $('runCloth').onclick=solve;
  panel.addEventListener('keydown',e=>{if(e.key==='Escape')reset();e.stopPropagation()});
  window.addEventListener('pagehide',reset);
  return {sync,reset,open,active:()=>id};
}
