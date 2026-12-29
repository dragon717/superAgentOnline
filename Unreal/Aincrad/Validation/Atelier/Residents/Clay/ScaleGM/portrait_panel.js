// This file is bundled with portrait_render.js and the native controller.
// The ranges, presets, channel names and muscle weights are owned by C++.
const module64='__SHARED_WASM__';
function loadDriver(){
  const bytes=Uint8Array.from(atob(module64),a=>a.charCodeAt(0));
  const native=new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports;
  const utf8=new TextDecoder();
  function string(pointer){
    const data=new Uint8Array(native.memory.buffer);
    return utf8.decode(data.subarray(pointer,data.indexOf(0,pointer)));
  }
  return {native,string};
}
function portraitMesh(g,layer,raw,d){
 const infoSize=new DataView(raw).getUint32(0,true);
 if(infoSize>64000||infoSize%4)throw Error('人像数据头损坏');
 const info=JSON.parse(new TextDecoder().decode(new Uint8Array(raw,4,infoSize)));
 if(layer.fileBytes!==info.size||layer.parts.length!==info.parts.length)throw Error('模型已更新，请重新导出人像分件');
 if(info.afFrame?.length!==15||!info.afFrame.every(Number.isFinite))throw Error('请更新 AF 面部坐标');
 const at=4+infoSize;
 if(info.rootInk?.length!==4||!Number.isInteger(info.browSurface))throw Error('请更新 AF 眉弓曲面');
 const support=new Uint16Array(raw,at+info.browSurface,289*81);
 const parts=[],bindings=[];
 for(const record of info.parts){
  const p=layer.parts.find(v=>v.name===record.name);
  if(!p||p.points!==record.count||record.count<1)throw Error('人像拓扑已变化 · '+record.name);
  const color=new Uint8Array(raw,at+record.rgb,p.points*3);
  const tangent=record.tangent==null?null:new Int8Array(raw,at+record.tangent,p.points*3);
  const input=record.data==null?null:new Float32Array(raw,at+record.data,p.points*5);
  parts.push({p,record,color,tangent});
  if(input){
    const head=record.part===0;
    const rest=head?new Float32Array(raw,at+record.start,p.points*3):p.baseFace;
    const normal=head?new Float32Array(raw,at+record.normals,p.points*3):null;
    if(!rest||!p.baseFace||input.length!==5*p.points)throw Error('缺少初始表面 · '+p.name);
    if(!Number.isInteger(record.chart))throw Error('缺少 AF 绑定 · '+record.name);
    const chart=new Uint16Array(raw,at+record.chart,8*p.points);
    bindings.push({p,record,input,rest,normal,chart,q:rest.slice(),n:normal?.slice(),coat:head?new Float32Array(2*p.points):null});
  }
 }
 const added=[];
 const locks=groomMesh(g,d,raw,at,info,parts);
 const put=(buffer,data)=>{g.bindBuffer(g.ARRAY_BUFFER,buffer);g.bufferSubData(g.ARRAY_BUFFER,0,data)};
 for(const {p,record,color,tangent,strands} of parts){
   p.material=record.material;g.bindVertexArray(p.vao);
   for(const [slot,bytes,kind] of [[3,color,g.UNSIGNED_BYTE],[4,tangent,g.BYTE],[5,strands,g.UNSIGNED_SHORT],[7,p.baseFace,g.FLOAT]]){
     if(!bytes)continue;
     const buf=g.createBuffer();added.push([p,buf,slot]);g.bindBuffer(g.ARRAY_BUFFER,buf);
     g.bufferData(g.ARRAY_BUFFER,bytes,g.STATIC_DRAW);g.enableVertexAttribArray(slot);
     g.vertexAttribPointer(slot,slot===5?2:3,kind,slot!==5&&slot!==7,0,0);
   }
 }
 for(const u of bindings)if(u.coat){
    g.bindVertexArray(u.p.vao);
    const buffer=g.createBuffer();added.push([u.p,buffer,8]);u.ink=buffer;
    g.bindBuffer(g.ARRAY_BUFFER,buffer);g.bufferData(g.ARRAY_BUFFER,u.coat.byteLength,g.DYNAMIC_DRAW);
    g.enableVertexAttribArray(8);g.vertexAttribPointer(8,2,g.FLOAT,false,0,0);
 }
 g.bindVertexArray(null);g.bindBuffer(g.ARRAY_BUFFER,null);
 function restore(){
   if(g.isContextLost())return;
   locks.dispose();
   for(const u of bindings){
     put(u.p.buffers[0],u.p.baseFace);
     if(u.normal)put(u.p.buffers[1],u.p.baseN);
   }
   for(const [part,b,slot] of added){
     g.bindVertexArray(part.vao);g.disableVertexAttribArray(slot);
     g.bindBuffer(g.ARRAY_BUFFER,part.buffers[0]);
     g.vertexAttribPointer(slot,3,g.FLOAT,false,0,0);g.deleteBuffer(b);
   }
   g.bindVertexArray(null);g.bindBuffer(g.ARRAY_BUFFER,null);
 }
 function move(driver){
   const arr=new Float32Array(driver.memory.buffer,driver.bufferIn(),40000*5);
   const output=new Float32Array(driver.memory.buffer,driver.bufferOut(),40000*3);
   const active=driver.afActive(),compute=active||driver.controlled();
   new Float32Array(driver.memory.buffer,driver.afFrame(),15).set(info.afFrame);
   new Float32Array(driver.memory.buffer,driver.afDye(),4).set(info.rootInk);
   new Uint16Array(driver.memory.buffer,driver.afSurface(),support.length).set(support);
   const coat=new Float32Array(driver.memory.buffer,driver.afCoverage(),80000);
   const chart=new Uint16Array(driver.memory.buffer,driver.afChart(),40000*8);
   for(const u of bindings){
     const {p,record,input,rest,normal,q,n}=u;
     // Evaluate the complete AF head in fixed-size work buffers. Vertex
     // order is unchanged, so the entire face shares one normal pass.
     const block=arr.length/5;
     for(let first=0;first<p.points;first+=block){
       const n=Math.min(block,p.points-first);
       arr.set(input.subarray(5*first,5*(first+n)));
       if(active||u.coat)chart.set(u.chart.subarray(8*first,8*(first+n)));
       if(driver.deform(n,record.part,info.eye,info.lip,info.width,...record.centre)!==n)throw Error('表情通道不完整');
       if(u.coat)u.coat.set(coat.subarray(0,2*n),2*first);
       for(let j=0;j<n*3;j++)q[3*first+j]=rest[3*first+j]+output[j]
     }
     if(u.coat)put(u.ink,u.coat);
     put(p.buffers[0],q);
     if(!n)continue;
     const tri=p.faceTriangles;
     n.fill(0);
     for(let i=0;i<tri.length;i+=3){
       const a=tri[i]*3,b=tri[i+1]*3,c=tri[i+2]*3;
       const x=q[b]-q[a],y=q[b+1]-q[a+1],z=q[b+2]-q[a+2];
       const X=q[c]-q[a],Y=q[c+1]-q[a+1],Z=q[c+2]-q[a+2];
       const A=y*Z-z*Y,B=z*X-x*Z,C=x*Y-y*X;
       n[a]+=A;n[a+1]+=B;n[a+2]+=C;n[b]+=A;n[b+1]+=B;n[b+2]+=C;n[c]+=A;n[c+1]+=B;n[c+2]+=C;
     }
     for(let i=0;i<n.length;i+=3){
       const l=Math.sqrt(n[i]*n[i]+n[i+1]*n[i+1]+n[i+2]*n[i+2]);
       if(l<1e-18||!compute||(!active&&input[(i/3)*5+2]<info.lip-52)){n[i]=normal[i];n[i+1]=normal[i+1];n[i+2]=normal[i+2]}
       else{n[i]/=l;n[i+1]/=l;n[i+2]/=l}
     }
     put(p.buffers[1],n);
   }
   g.bindBuffer(g.ARRAY_BUFFER,null);
 }
 return {info,move,restore,locks};
}

export function installPortrait(host){
 const $=id=>document.getElementById(id);
 const {native:d,string}=loadDriver();
 const root=$('portraitBox'),button=$('portraitToggle'),role=$('faceRole');
 const title=$('faceIdentity'),presets=$('facePresets');
 const actions=$('faceChannels'),groups=$('faceGroups'),compare=$('faceSplit');
 const people=Array.from({length:8},(_,i)=>({id:(i<4?'A':'K')+'0'+(1+i%4),name:string(d.nameOf(i))}));
 let chosen='',pending=null,revision=0,shape=0,adapter=null,pass=null,gpu=null,currentLayer=null;
 let openState=false,tab=0,started=new Set(),savedHair=true,ruler=null;
 const C=host.camera,params=new URLSearchParams(location.search);
 const looks=new Map();
 function appearanceOf(id){
   if(!looks.has(id))looks.set(id,{...freshLook(),on:params.get('lookPreset')==='natural'});
   return looks.get(id);
 }
 function setMakeup(ids,on){
   for(const id of ids)appearanceOf(id).on=on;
   if(chosen&&ids.includes(chosen)){
     overlay.select(appearanceOf(chosen));update(false)
   }
   host.invalidate()
 }
 const overlay=appearanceControls($('appearance'),()=>{
    if(!chosen)return;
    host.previewMaterial();update(false);
 },true);
 let tick=0,previous=null,clock=0,held=false,gust=false;
 let firstStyle=Number(params.get('style')),demo=params.get('gust')==='1',initialView=params.get('view');
 let gustFrame=0;
 const lastFrame=192;
 const parked=new Map();
 const hairPanel=document.createElement('div');hairPanel.id='hairPanel';actions.before(hairPanel);
 const expression=presets.previousElementSibling;
 const styles=document.createElement('div'),switches=document.createElement('div'),effects=document.createElement('div');
 styles.id='hairStyles';switches.id='hairMotion';effects.id='hairEffects';
 hairPanel.append(styles,switches,effects);
 const el=(tag,owner,value,cls='')=>{const q=document.createElement(tag);q.className=cls;if(value!=null)q.textContent=value;owner.append(q);return q};
 function btn(parent,name,fn){
    const b=el('button',parent,name);b.type='button';b.addEventListener('click',fn);return b;
 }
 function status(msg){$('faceReadout').textContent=msg}
 const now=()=>host.rows().find(r=>r.id===chosen);
 const lab=compareLocks({d,string,el,btn,parent:hairPanel,params,onChange:editTrial,onSwitch:switchTrial});
 hairPanel.prepend($('hairAB'));
 let firstTrial=lab.requested,originalMotion=null;
 let initialFrame=/^\d{1,3}$/.test(params.get('frame')||'')?Math.min(lastFrame,Number(params.get('frame'))):null;
 let trialWind=/^\d{1,3}$/.test(params.get('wind')||'')?Math.min(100,Number(params.get('wind'))):null;
 const exitPair=btn(root,'返回发束对照',()=>populate(lab.pair?.key>=35?7:6));
 exitPair.id='returnPair';groups.before(exitPair);
 const splitLine=compare.closest('label');
 function bindTrial(){
   adapter?.locks.compare(lab.pair);
   if(lab.pair){
     if(originalMotion===null)originalMotion={show:d.valueOf(22),motion:d.valueOf(39)};
     d.setValue(22,100);
   }
 }
 function restoreMotion(){
   if(originalMotion){
     d.setValue(39,originalMotion.motion);d.setValue(22,originalMotion.show);
     originalMotion=null;
   }
 }
 function editTrial(changedField=false){
   bindTrial();
   if(changedField && lab.pair?.key>=34 && !d.valueOf(39))d.setValue(39,100);
   recomb(gust);update(false);
   if(lab.pair)lab.refresh(d.trialMetric(0,2));
 }
 function switchTrial(active,keep=-1,fromURL=false){
   if(active){
     lab.enable(fromURL);compare.checked=false;bindTrial();
     if(!fromURL&&lab.pair.key>=34&&!d.valueOf(39))d.setValue(39,100);
   }else{
     const picked=lab.pair;
     if(!picked)return;
     lab.disable();adapter?.locks.compare(null);
     if(keep===-1)restoreMotion();
     else{
       const motion=d.valueOf(39);d.setValue(picked.key,picked.values[keep]);
       d.setValue(39,motion);originalMotion=null;
     }
   }
   document.body.classList.toggle('hairCompare',active);
   editTrial();
   if(openState&&adapter)setView(direction);
 }
 const visible=()=>openState;
 // Fixed 60 Hz integration independent of the presentation rate. On a
 // hidden page we discard elapsed wall time instead of simulating a backlog.
 function stop(){
   if(tick)cancelAnimationFrame(tick);
   tick=0;previous=null;
 }
 function playing(){return adapter && (openState||ruler) && !held && !document.hidden && d.activeHair() && d.valueOf(39)}
 const timeline=el('label',hairPanel,null,'hairTime');
 const seek=el('input',timeline);seek.type='range';seek.min=0;seek.max=lastFrame;seek.step=1;
 seek.id='hairTime';seek.setAttribute('aria-label','试风时间');
 const counter=el('output',timeline);
 function readTime(){
   timeline.hidden=!gust;seek.value=gustFrame;
   counter.value=(gustFrame/60).toFixed(2)+' s';
   seek.setAttribute('aria-valuetext',counter.value);
   if(ruler){rulerTime.value=gustFrame;rulerNumber.value=counter.value}
 }
 function advance(target,restart=false){
   if(!adapter)return;
   if(restart||target<gustFrame){
     clock=0;gustFrame=0;adapter.locks.sample(0,0,true,0,target===0);
   }
   while(gustFrame<target){
     clock=(++gustFrame)/60;
     const gain=Math.max(0,Math.min(1,clock/.22,(1.42-clock)/.32));
     adapter.locks.sample(clock,1,false,gain,gustFrame===target);
   }
   readTime();
 }
 seek.oninput=()=>{
   stop();held=true;advance(Number(seek.value));shape++;update(false);
 };
 function run(ms){
   tick=0;
   if(!playing()){previous=null;return}
   if(previous===null)previous=ms;
   const frames=Math.min(8,Math.floor((ms-previous)*.06));
   if(frames>=2){
     previous+=frames*1000/60;
     if(ms-previous>150)previous=ms;
     if(gust){
       advance(Math.min(lastFrame,gustFrame+frames));
     }else{
       clock+=frames/60;adapter.locks.sample(clock,frames,false);
     }
     shape++;host.invalidate();
     if(gust&&gustFrame===lastFrame){held=true;refresh()}
   }
   if(playing())tick=requestAnimationFrame(run);
 }
 function schedule(){
   if(!playing()){stop();return}
   if(!tick)tick=requestAnimationFrame(run);
 }
 document.addEventListener('visibilitychange',schedule);
 function recomb(replay=false){
   stop();
   if(replay && gust && d.activeHair() && d.valueOf(39)){
     advance(gustFrame,true);
   }else{
     clock=0;gust=false;gustFrame=0;
     if(adapter && (d.activeHair()||lab.pair))adapter.locks.sample(0,0,true);
   }
   shape++;schedule();
 }
 function setMotion(on){
   d.setValue(22,100);d.setValue(39,on?100:0);held=false;recomb();update(false);
 }
 const controls=[btn(switches,'静态造型',()=>setMotion(false)),btn(switches,'动态解算',()=>setMotion(true))];
 for(let j=0;j<4;j++)btn(styles,j===0?'复原':string(d.hairName(j)),()=>{
    const sameTime=held&&gust&&j>0;
    d.hairStyle(j);held=sameTime;recomb(sameTime);update(false)
 });
 const breeze=btn(effects,'试一阵风',()=>{
    d.setValue(22,100);d.setValue(39,100);
    stop();gust=true;held=false;clock=0;
    advance(0,true);
    shape++;update(false);schedule()
 });
 const freeze=btn(effects,'暂停',()=>{
    if(!d.activeHair()||!d.valueOf(39)){
      d.setValue(22,100);d.setValue(39,100);held=false;recomb();
    }else if(held&&gust&&gustFrame===lastFrame){
       held=false;advance(0,true);shape++;
    }else held=!held;
    schedule();update(false);
 });
 const frameAll=btn(effects,'看全发',()=>{full=!full;setView(direction);refresh()});
 let full=false,direction='iso';
 function setView(type='iso'){
    if(!openState)return;
    direction=type;
    const config=adapter?.info;
    const row=now();if(!row)return;
    C.yaw={front:0,iso:.465,side:Math.PI*.5,rear:Math.PI,top:0}[type]??.465;
    C.el=type==='top'?1.558:type==='iso'?.047:0;
    C.perspective=false;
    const pt=config?.origin||[0,(row.heightMm-row.headMm*.5)*.001,-.08];
    const large=chosen==='A02',hair=Boolean(d.valueOf(22));
    const long=full&&hair;
    const span=long?({A03:.86,K04:1.01,A04:.68,A02:.58}[chosen]||.49):hair?(large?.451:chosen.startsWith('K')?.416:.373):.325;
    const frame=lab.pair?lab.layout(C.w,C.h)[0]:C;
    const width=frame.w/Math.max(1,frame.h);
    C.span=span*(lab.pair?1.17:1.)*Math.max(1,(lab.pair?.92:.99)/width);
    C.fit=C.span;
    const drop=long?({A03:.20,K04:.27,A04:.113,A02:.035}[chosen]??.023):hair&&large?.012:chosen.startsWith('K')?.0:.008;
    C.center=[large&&hair?.029:0,pt[1]-drop,pt[2]+(large?.115:.066)];
    host.setView(type);host.invalidate();
 }
 let forming=false,area=0;
 const fields=$('afFields'),areas=$('afAreas');
 function showArea(n){
    area=n;fields.replaceChildren();
    [...areas.children].forEach((b,i)=>b.setAttribute('aria-pressed',String(i===n)));
    for(let i=d.afStart(n);i<d.afStart(n+1);++i){
      const label=el('label',fields,null,'faceLine');
      const key=string(d.afKey(i));label.title=key;
      el('span',label,string(d.afName(i)));
      const inp=el('input',label);inp.type='range';inp.dataset.key=key;inp.dataset.index=i;
      inp.min=d.afSpec(i,0);inp.max=d.afSpec(i,1);inp.step='any';
      el('output',label,'');
      const change=v=>{if(d.afSet(i,v))update();else syncForm()};
      inp.oninput=()=>{const s=d.afSpec(i,2);change(+inp.min+Math.round((Number(inp.value)-inp.min)/s)*s)};
      inp.onkeydown=e=>{
        const dir={ArrowLeft:-1,ArrowDown:-1,ArrowRight:1,ArrowUp:1}[e.key];
        if(dir){e.preventDefault();change(d.afValue(i)+dir*d.afSpec(i,2))}
      };
      inp.ondblclick=()=>change(d.afSpec(i,3));
    }
    $('afHint').textContent=['咬肌到颏下的转折适合从斜面观察。','正面看鼻翼宽度，侧面看鼻背和鼻尖。','看唇峰和口角，再试微笑或噘嘴。','眉头、眉峰和眉尾沿眉弓变化。密度按现有毛干覆盖率预览。','先看睑裂和外眦，再调卷翘角度。密度按现有毛干覆盖率预览。'][area];
    syncForm();
 }
 function syncForm(){
    if(!forming)return;
    for(const inp of fields.querySelectorAll('input')){
      const i=Number(inp.dataset.index),u=string(d.afUnit(i)),v=d.afValue(i);
      const text=Number((v/(u==='%'?10:1000)).toFixed(3))+' '+u;
      inp.value=v;inp.setAttribute('aria-valuetext',text);inp.nextElementSibling.value=text;
      inp.closest('label').classList.toggle('modified',v!==d.afSpec(i,3));
    }
    $('afUndo').disabled=!fields.querySelector('.modified');$('afRestore').disabled=!d.afActive();
 }
 function setForm(on){
    if(on&&lab.pair)switchTrial(false);
    forming=on;
    $('faceSculpt').setAttribute('aria-pressed',String(on));$('faceMotion').setAttribute('aria-pressed',String(!on));
    groups.hidden=actions.hidden=on;$('afForm').hidden=!on;
    if(on){showArea(area);if(full){full=false;setView(direction)}}
    refresh();
 }
 for(const [i,label] of ['颌颈','鼻','唇','眉','眼睫'].entries())btn(areas,label,()=>showArea(i));
 const faceRows=Array.from({length:d.afCount()},(_,i)=>[string(d.afKey(i)),d.afSpec(i,0)/1000,d.afSpec(i,1)/1000]);
 exchangeFace($('afExchangeBtn'),
   ()=>({version:1,code:chosen,values:Object.fromEntries(faceRows.map(([name],i)=>[name,d.afValue(i)/1000]))}),
   ()=>faceRows,
   data=>{faceRows.forEach(([name],i)=>d.afSet(i,Math.round(data[name]*1000)));update()}
 );
 $('faceSculpt').onclick=()=>setForm(true);$('faceMotion').onclick=()=>setForm(false);
 $('afUndo').onclick=()=>{d.afReset(area);update()};$('afRestore').onclick=()=>{d.afReset(-1);update()};
 function refresh(){
    syncForm();
    const group=groups.querySelectorAll('button');
    const hairOnly=tab>=6;
    const dynamic=Boolean(d.valueOf(39));
    hairPanel.hidden=forming||!hairOnly;presets.hidden=expression.hidden=forming||hairOnly;
    splitLine.hidden=!!lab.pair;exitPair.hidden=!lab.pair||hairOnly;
    if(lab.pair&&adapter)lab.refresh(d.trialMetric(0,2));
    styles.querySelectorAll('button').forEach((b,i)=>b.setAttribute('aria-pressed',String(i===d.styleName())));
    controls.forEach((b,i)=>b.setAttribute('aria-pressed',String(i===Number(dynamic))));
    breeze.textContent=gust?'重新试风':'试一阵风';
    readTime();
    freeze.textContent=!d.activeHair()||!dynamic?'播放':held?(gust&&gustFrame===lastFrame?'重播':'继续'):'暂停';
    frameAll.textContent=full?'回到脸部':'看全发';
    if(ruler){
      rulerPause.textContent=freeze.textContent;
      rulerInfo.textContent=adapter?chosen+' '+(now()?.name||'')+' · 静态标尺':'读取发束…';
      rulerTime.disabled=rulerPause.disabled=!adapter;
    }
    frameAll.setAttribute('aria-pressed',String(full));
    group.forEach((b,i)=>b.setAttribute('aria-pressed',String(i===tab)));
    for(const control of actions.querySelectorAll('input')){
      const i=Number(control.dataset.key),q=d.valueOf(i);
      control.closest('label').hidden=i===lab.pair?.key;
      if(control.type==='checkbox')control.checked=!!q;
      else{control.value=String(q);control.nextElementSibling.value=q+'%'}
    }
    const look=!d.valueOf(20)?0:d.valueOf(21)?2:1;
    presets.querySelectorAll('button').forEach((b,i)=>b.setAttribute('aria-pressed',String(i===d.poseName())));
    $('showHair').checked=!!d.valueOf(22);
    if(!d.valueOf(20)){compare.checked=false;compare.disabled=true}else compare.disabled=false;
    splitLine.hidden=!!lab.pair||compare.disabled;
    const item=now();
    title.textContent=(item?.bodyType||'居民')+'  /  '+(d.poseName()>=0?string(d.moodName(d.poseName())):d.controlled()?'自调':'原始神态');
    if(adapter){
      const motion=!d.valueOf(22)?'头发隐藏':!dynamic?'静态造型':held?'已定格':gust?'阵风与回落':'实时解算';
      status(hairOnly&&!forming?motion+'　·　'+(adapter.info.guideCount-(adapter.info.ribbons||0))+' 条发束'+(adapter.info.ribbons?'＋'+adapter.info.ribbons+' 条发带':''):chosen+'　'+item.name+'　·　'+['灰模','材质','材质 · 肖像灯'][look]);
    }
 }
 function update(positions=true){
    if(positions){shape++;if(adapter)adapter.move(d)}
    refresh();host.invalidate()
 }
 function populate(id){
    tab=id;actions.replaceChildren();
    for(let i=id*5;i<id*5+5;i++){
      if(i===20||i===22)continue; // The shared preview and hair controls own these two values.
      const box=el('label',actions,null,'faceLine');
      const title=el('span',box,string(d.channelName(i)));
      if(d.spec(i,4))el('small',title,'AU '+d.spec(i,4));
      const inp=el('input',box);inp.dataset.key=i;inp.type=d.spec(i,3)?'checkbox':'range';
      if(inp.type==='range'){
        inp.min=d.spec(i,0);inp.max=d.spec(i,1);inp.step=1;el('output',box,'');
      }else box.classList.add('faceSwitch');
      inp.oninput=()=>{
        if(i===22&&!inp.checked&&lab.pair)switchTrial(false);
        d.setValue(i,inp.type==='checkbox'?(inp.checked?100:0):Number(inp.value));
        if(i>=30 || i===22){
          if(i===39)held=false;
          recomb((held||lab.pair)&&gust&&i>=30&&i<39)
        }
        update(i<20);
      };
    }
    refresh();
 }
 function unload(){
    if(chosen&&!ruler)parked.set(chosen,{held,gust,gustFrame,full});
    restoreMotion();
    stop();clock=0;gust=false;
    revision++;pending?.abort();pending=null;
    if(adapter&&host.studio().data.get(chosen)===currentLayer)adapter.restore();
    adapter=null;currentLayer=null;
 }
 async function choose(id){
    const i=people.findIndex(r=>r.id===id);
    if(i<0)return;
    const keepTrial=lab.pair&&adapter?{held,gust,gustFrame,moving:d.valueOf(39)}:null;
    unload();chosen=id;role.value=id;d.pick(i);
    overlay.select(appearanceOf(id));
    const saved=parked.get(id);
    held=!!saved?.held;gust=!!saved?.gust;gustFrame=saved?.gustFrame||0;
    if(!started.has(id)){d.changeFinish(2);started.add(id)}
    d.setValue(20,host.colored()?100:0);
    if(firstStyle>=1&&firstStyle<=3 && Number.isInteger(firstStyle)){d.hairStyle(firstStyle);firstStyle=0}
    full=saved?.full??(!forming&&tab>=6&&['A03','A04','K04'].includes(id));
    if(firstTrial){switchTrial(true,-1,true);firstTrial=false}
    else if(lab.pair)bindTrial();
    if(keepTrial){
       held=keepTrial.held;gust=keepTrial.gust;gustFrame=keepTrial.gustFrame;
       d.setValue(39,keepTrial.moving);
    }
    if(!ruler)host.pick(id);
    else{originalMotion={show:d.valueOf(22),motion:d.valueOf(39)};d.setValue(22,100);held=true;gust=false;gustFrame=0}
    host.load();refresh();setView('iso');
    const seq=revision;
    status('正在读取 '+people[i].name+' 的材质与表情');
    const request=new AbortController();pending=request;
    try{
      const res=await fetch('residents/'+id+'.face',{signal:request.signal,cache:'no-store'});
      if(!res.ok)throw Error('未找到 '+id+' 的表情数据');
      const raw=await res.arrayBuffer();
      const time=performance.now(),actor=now();
      if(seq!==revision||!actor)return;
      let mesh=host.studio().data.get(id);
      while(!mesh||mesh.version!==actor.folder+'/'+actor.glb){
         if(seq!==revision)return;
         if(performance.now()-time>15000)throw Error('请重载精模');
         await new Promise(done=>setTimeout(done,35));mesh=host.studio().data.get(id)
      }
      if(seq!==revision)return;
      const gl=host.studio().gl;
      if(gl!==gpu){pass=makeLight(gl);gpu=gl}
      currentLayer=mesh;adapter=portraitMesh(gl,mesh,raw,d);pending=null;
      bindTrial();recomb(gust);
      update();setView(['front','side','top','rear'].includes(initialView)?initialView:'iso');initialView=null;
      if(trialWind!==null){
        d.setValue(38,trialWind);trialWind=null;recomb();update(false);
      }
      if(ruler && initialFrame===null){breeze.click();return}
      if(initialFrame!==null){
        d.setValue(22,100);d.setValue(39,100);stop();held=true;gust=true;demo=false;
        advance(initialFrame,true);initialFrame=null;shape++;update(false);
      }else if(demo){demo=false;breeze.click()}
      else if(lab.pair&&lab.pair.key>=34&&!held&&!d.valueOf(39))breeze.click()
    }catch(e){
      if(seq!==revision||e.name==='AbortError')return;
      if(ruler)endRuler();
      status(e.message);host.warn(e.message,6000);console.error(e);
    }
 }
 // The measurement room uses the same VAOs and deformation palette as
 // the portrait view. The index, landmark positions, ruler and other actors
 // never consume the displaced vertices.
 const rulerButton=btn($('options'),'毛发试风',()=>ruler?endRuler():startRuler());
 rulerButton.id='rulerWind';button.after(rulerButton);
 rulerButton.setAttribute('aria-pressed','false');
 const transport=el('div',$('toolbar').parentElement,null,'rulerTransport');transport.hidden=true;
 $('toolbar').after(transport);
 const rulerInfo=el('span',transport);
 const rulerPause=btn(transport,'暂停',()=>freeze.click());rulerPause.id='rulerPause';
 const rulerTime=el('input',transport);
 rulerTime.type='range';rulerTime.min=0;rulerTime.max=lastFrame;rulerTime.step=1;
 rulerTime.id='rulerTime';rulerTime.setAttribute('aria-label','标尺试风时间');
 rulerTime.oninput=()=>{seek.value=rulerTime.value;seek.oninput()};
 const rulerNumber=el('output',transport);
 const rulerEdit=btn(transport,'调发型',()=>{const id=chosen;endRuler();setForm(false);populate(6);open(id)});
 rulerEdit.id='rulerEdit';
 const quit=btn(transport,'×',()=>endRuler());quit.setAttribute('aria-label','退出毛发试风');
 for(const ev of ['pointerdown','pointermove','pointerup','click','keydown','wheel'])transport.addEventListener(ev,e=>e.stopPropagation());
 function syncRoom(){
    const active=host.rows().find(x=>x.id===host.selected());
    if(ruler&&active?.id!==chosen)endRuler();
    rulerButton.hidden=openState||active?.kind!=='npc';
 }
 function startRuler(){
    if(ruler||openState)return;
    const row=host.rows().find(x=>x.id===host.selected());
    if(row?.kind!=='npc')return;
    host.closeCloth();
    ruler={hair:$('showHair').checked};
    rulerButton.textContent='退出试风';rulerButton.setAttribute('aria-pressed','true');
    transport.hidden=false;
    choose(row.id);
    if(row.topMm*.001/C.span<.42)$('focus').click();
 }
 function endRuler(preserveVisibility=false){
    if(!ruler)return;
    const display=ruler.hair;
    unload();ruler=null;chosen='';
    if(!preserveVisibility)$('showHair').checked=display;
    rulerButton.textContent='毛发试风';rulerButton.setAttribute('aria-pressed','false');transport.hidden=true;
    host.load();host.invalidate();
 }
 function drawRuler(target,cam,row,flags,near,far){
    const cos=Math.cos(row.rot),sin=Math.sin(row.rot);
    const local=([x,y,z])=>[x*cos-z*sin,y,z*cos+x*sin];
    const c={...cam,center:local(cam.center.map((v,i)=>v-row.pos[i])),right:local(cam.right),up:local(cam.up),back:local(cam.back)};
    return draw(target,c,flags,near,far);
 }
 function liveRuler(){
    return ruler&&adapter?{id:chosen,paint:drawRuler}:null;
 }
 $('showHair').addEventListener('change',()=>endRuler(true));
 window.addEventListener('keydown',e=>{
    if(ruler&&e.key==='Escape'){endRuler();e.preventDefault();e.stopImmediatePropagation()}
 },true);
 function open(id){
    endRuler();
    if(openState)return;
    const target=people.find(x=>x.id===id)||people[0];
    host.closeCloth();savedHair=$('showHair').checked;
    openState=true;
    document.body.classList.add('portraitMode');
    button.setAttribute('aria-pressed','true');button.textContent='返回尺度';
    root.hidden=false;
    syncRoom();host.resize();choose(target.id);
 }
 function close(){
    if(ruler){endRuler();return}
    if(!openState)return;
    unload();lab.disable();document.body.classList.remove('hairCompare');openState=false;
    document.body.classList.remove('portraitMode');button.setAttribute('aria-pressed','false');button.textContent='人像工作台';
    root.hidden=true;chosen='';$('showHair').checked=savedHair;host.resize();host.restore();syncRoom();
 }
 function background(grid,ink){
    const {w,h}=C;
    grid.clearRect(0,0,w,h);ink.clearRect(0,0,w,h);
    const gradient=grid.createRadialGradient(w*.42,h*.36,0,w*.42,h*.38,Math.max(w,h)*.72);
    gradient.addColorStop(0,'#65716f');gradient.addColorStop(.68,'#344443');gradient.addColorStop(1,'#1e2a2c');
    grid.fillStyle=gradient;grid.fillRect(0,0,w,h);
    $('mode').textContent=C.perspective?'透视':'正交';
    $('camera').textContent=$('mode').textContent;
    $('ticks').textContent=compare.checked?'灰模  /  成色':chosen+'  ·  '+(now()?.name||'');
    $('axis').textContent='';$('mag').textContent=Math.round(100*C.fit/C.span)+'%';
    if(lab.pair&&adapter){lab.draw(ink,w,h);return}
    if(compare.checked){
       ink.font='600 12px "PingFang SC",sans-serif';ink.fillStyle='#f4f2eb';ink.textAlign='center';
       ink.fillText('灰模',w*.25,h-15);ink.fillText(d.valueOf(21)?'上色与布光':'上色',w*.75,h-15)
    }
 }
 function draw(target,cam,flags,near,far){
    if(!adapter||!currentLayer)return 0;
    const lamps=new Float64Array(d.memory.buffer,d.lamps(),9);
    const state={look:overlay.value(),info:adapter.info,id:chosen,generation:revision,shape,origin:adapter.info.origin,lamps,comb:adapter.locks.texture,moveLocks:d.activeHair(),
                 color:d.valueOf(20)*.01,lit:d.valueOf(21)*.01,hair:d.valueOf(22),split:compare.checked};
    if(ruler)state.split=false;
    if(!lab.pair)return pass.paint(target,cam,currentLayer,state,flags,near,far);
    // The single depth target was cleared by Studio.draw. Both halves use
    // identical sized viewports, each with its own deformed shadow.
    const w=gpu.drawingBufferWidth,h=gpu.drawingBufferHeight;
    const regions=lab.layout(w,h);
    let drawn=0;
    for(let side=0;side<2;side++){
      const r=regions[side];
      const face={...state,side,region:[r.x,h-r.y-r.h,r.w,r.h],split:false,moveLocks:1,
                  comb:side?adapter.locks.other:adapter.locks.texture};
      drawn+=pass.paint(target,{...cam,w:r.w,h:r.h},currentLayer,face,flags,near,far);
    }
    gpu.viewport(0,0,w,h);return drawn;
 }
 people.forEach(r=>{const o=el('option',role,r.id+'　'+r.name);o.value=r.id});
 role.onchange=()=>choose(role.value);
 $('facePrev').onclick=()=>choose(people[(d.activeRole()+7)%8].id);
 $('faceNext').onclick=()=>choose(people[(d.activeRole()+1)%8].id);
 for(let i=0;i<d.moodCount();i++)btn(presets,string(d.moodName(i)),()=>{d.changeMood(i);update()});
 for(let j=0;j<d.groupCount();j++)btn(groups,string(d.groupName(j)),()=>populate(j));
 populate(lab.requested||params.get('hair')==='1'?6:0);
 if(params.has('sculpt')&&!lab.requested&&!params.has('hair')){
    area=Math.max(0,['jaw','nose','lips','brow','lashes'].indexOf(params.get('sculpt')));setForm(true);
 }
 $('faceReset').onclick=()=>{if(lab.pair)switchTrial(false);d.restore();looks.set(chosen,freshLook());overlay.select(looks.get(chosen));host.refreshModes();d.setValue(20,host.colored()?100:0);compare.checked=false;held=false;recomb();update()};
 $('faceClose').onclick=close;button.onclick=()=>openState?close():open(host.selected());
 compare.onchange=()=>host.invalidate();
 root.addEventListener('keydown',e=>e.stopPropagation());
 $('mesh').addEventListener('webglcontextlost',()=>{stop();gpu=null;pass=null;adapter=null;currentLayer=null});
 const world=el('div',document.querySelector('aside'),null,'roomLight');
 window.FieldLight.mount(world,host.invalidate);
 syncRoom();
 if(params.get('trial')==='1'&&!params.has('portrait')&&!lab.requested&&params.get('cloth')!=='1')startRuler();
 return {appearanceOf,setMakeup,visible,open,close,setView,background,draw,syncRoom,liveRuler,endRuler,
   setColor:on=>{if(chosen){d.setValue(20,on?100:0);update(false)}},id:()=>chosen,hair:on=>{if(!on&&lab.pair)switchTrial(false);d.setValue(22,on?100:0);recomb();update(false)}};
}
