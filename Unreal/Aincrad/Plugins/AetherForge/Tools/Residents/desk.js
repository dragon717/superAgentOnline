import {Field,angles,clamp,rad,takeNames,catalogue,send,project} from './field.js';
import {artwork,direction} from './concept.js';
import {exchangeFace} from './recipe.js';
import {TERMS,tabs} from './terms.js';
const $=id=>document.getElementById(id),args=new URLSearchParams(location.search);
const pressed=(e,val)=>e.setAttribute('aria-pressed',String(!!val));
function status(msg='',error=false){
 $('status').textContent=msg;$('status').dataset.error=error
}
function error(err){console.error(err);status(err.message||String(err),true)}
function offer(file,blob){
 const url=URL.createObjectURL(blob),a=document.createElement('a');
 a.href=url;a.download=file;document.body.append(a);a.click();a.remove();
 setTimeout(()=>URL.revokeObjectURL(url),60000)
}
const controls=[
 ['hold','定型强度',0,1,.01,0,'%','hold'],
 ['stiffness','弯曲刚度',.45,2,.01,1,'×','stiffness'],
 ['damping','阻尼',.45,2,.01,1,'×','damping'],
 ['wind','风力倍率',0,2,.01,1,'×','wind']
];
const defaults=Object.fromEntries(controls.map(r=>[r[0],r[5]]));
const shots={
 jaw:[33,.326,0,-.061,-.009],nose:[23,.136,0,.02,-.036],
 lips:[6,.116,0,.019,-.069],brow:[13,.108,.037,.010,.010],lash:[17,.088,.034,.012,.003]
};
const marks={jaw:['angle','border','chin','menton','pogonion'],nose:['radix','dorsum','tip','ala','column'],
 lips:['philtrum','bow','oral','corners','sulcus'],brow:['head','body','peak','tail','flow'],
 lash:['inner','outer','fissure','rim','curl'],motion:['guide','clump','wisp','flyaway']};
function textSetting(value,unit,step){
 if(unit==='%')return Math.round(value*100)+'%';
 return Number(value.toFixed(step<.01?3:2))+(unit==='mm'?' mm':unit)
}
function range(input){
 const t=(+input.value-input.min)/(input.max-input.min);
 input.style.setProperty('--value',100*t+'%')
}
function group(id,choices,change){
 const root=$(id);
 if(choices)for(let [key,name] of Object.entries(choices)){
    const btn=document.createElement('button');btn.dataset.key=key;btn.textContent=name;root.append(btn)
 }
 root.onclick=e=>{const btn=e.target.closest('button');if(btn)change(btn.dataset.key)}
}
function select(id,value){for(let el of $(id).children)pressed(el,el.dataset.key===String(value))}
async function start(){
 const db=await catalogue(),field=new Field(),canvas=$('picture'),ctx=canvas.getContext('2d',{alpha:false});
 const cards=structuredClone(db.defaults),tuning={};
 for(let [id,name] of Object.entries(db.names)){
    tuning[id]={...defaults};$('resident').add(new Option(id+'  ·  '+name,id))
 }
 let code=Object.hasOwn(cards,args.get('id'))?args.get('id'):'K03';
 let motion=args.get('mode')==='motion',piece=Object.hasOwn(tabs,args.get('part'))?args.get('part'):'jaw';
 let clip=Object.hasOwn(takeNames,args.get('clip'))?args.get('clip'):'gust',pair='style',frame=0;
 let styled=args.has('hair')?args.get('hair')==='on':!args.has('part'),compare=args.has('compare')||(!args.has('part')&&innerWidth>940);
 let gray=args.has('gray'),annotated=true,marker='',live=null,ref=null,refKey='',playing=false,clock=0;
 let yaw=0,pitch=0,span=0,focus=[],whole=false,anchor=null,dirty=false,revision=0,waiting=false,pending=null;
 let mask=args.has("mask"),handle=null,brush=null,maskDirty=false,dragging=false,selectedName=null;
 let ticks=0,previewDue=0,renderRequest=0,progress=0;
 function home(full=false){
    const [a,s,z]=angles[code],p=motion?[a,s,0,-.089,z]:full?[0,styled?.41:.32,0,styled?-.08:-.062,-.004]:shots[piece];
    [yaw,span,...focus]=p;pitch=motion?2.5:0;whole=full;
    if(!motion&&piece==='jaw'&&styled){span=.398;focus=[0,-.075,-.003]}
    if(!motion&&compare){
       if(piece==='brow'||piece==='lash')yaw=0;
       if(piece==='nose')yaw=35;
       yaw*=direction(code)
    }
    if(!motion&&(piece==='brow'||piece==='lash')&&!full){
       focus[0]+=(db.defaults[code].browGap||0)*.0003;
       if(compare&&code==='K01')focus[0]*=-1
    }
    $('fit').textContent=motion?'复位':full?'看局部':'看全脸';
    select('views',Math.abs(Math.round(yaw)));schedule()
 }
 function stop(){
    playing=false;cancelAnimationFrame(ticks);$('play').textContent=frame>=240?'重播':'播放'
 }
 function play(){
    if(!live||!live.meta.guides||!motion||dirty)return;
    if(playing){stop();return}
    if(frame>=240)frame=0;
    playing=true;clock=performance.now()-frame*1000/60;
    $('play').textContent='暂停';
    const next=now=>{
       if(!playing)return;
       frame=clamp(Math.round((now-clock)*.06),0,240);paint();
       if(frame<240)ticks=requestAnimationFrame(next);else stop()
    };
    ticks=requestAnimationFrame(next)
 }
 function schedule(){
    if(renderRequest)return;
    renderRequest=1;
    const expose=()=>{renderRequest=0;paint()};
    if(document.hidden)queueMicrotask(expose);else requestAnimationFrame(expose)
 }
 function line(s,x,y,color='#173b36',align='left',size=13,weight=590){
    ctx.textAlign=align;ctx.fillStyle=color;ctx.font=weight+' '+size+'px -apple-system,"PingFang SC",sans-serif';ctx.textBaseline='middle';ctx.fillText(s,x,y)
 }
 function annotate(m,vp,w,h){
    const point=m.meta.marks[marker];
    if(!point||Math.abs(yaw%360)>110&&Math.abs(yaw%360)<250)return;
    let v=[...point];
    if(Math.sin(vp.yaw)<0||vp.focus[0]<0)v[0]*=-1;
    const attached=m.sculpt?.marker(marker,v,cards[code]);
    let [x,y]=project(vp,m.actor,attached||v,w,h);
    if(!attached&&anchor?.brush){x+=anchor.dx;y+=anchor.dy}
    if(x<2||y<2||x>w-2||y>h-3)return;
    const name=TERMS[marker][0],len=name.length*13+23;
    const left=x>w*.50,dx=left?-1:1,tx=clamp(x+dx*clamp(w*.21,56,158),len/2+9,w-len/2-10);
    const above=piece==='brow'||(piece==='lash'&&['upLash','curl','fan','bundle','shaft','rim'].includes(marker));
    const ty=clamp(y+(above||piece!=='lash'&&y<h*.47?-1:1)*Math.min(h*.158,98),87,h-88);
    if(brush){
       handle={x,y,tx,ty,len};
       ctx.beginPath();ctx.arc(x,y,9,0,Math.PI*2);ctx.fillStyle='#effff8c4';ctx.fill()
    }
    ctx.lineWidth=1.4;ctx.strokeStyle='#156b5f';ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(x+(tx-x)*.62,ty);ctx.lineTo(tx,ty);ctx.stroke();
    ctx.fillStyle='#06645b';ctx.beginPath();ctx.roundRect(tx-len*.5,ty-13,len,26,13);ctx.fill();
    line(name,tx,ty,'#fff','center',12.5);
    ctx.beginPath();ctx.arc(x,y,3.6,0,Math.PI*2);ctx.fillStyle='#087465';ctx.fill();ctx.lineWidth=1.5;ctx.strokeStyle='#fff';ctx.stroke()
 }
 function paint(){
    if(!live||motion!==!!live.meta.guides||live.meta.code!==code)return;
    handle=null;
    if(!motion&&live.sculpt&&maskDirty){
       const moved=live.sculpt.evaluate(cards[code],mask,brush?.row);
       $('scene').dataset.engine=moved?'glsl':'af';maskDirty=false
    }
    let actors=[live.actor],labels=['程序化'],stats=[];
    if(motion){
       const t=tuning[code],tune=[t.stiffness,t.damping,t.wind,t.hold];
       // Bound cold seeks to short slices. Pointer and keyboard events,
       // including changes of direction, can interrupt a long solve.
       const result=live.pose(pair,clip,frame,tune,(playing||document.hidden)?Infinity:performance.now()+10);
       if(!result){
          $('time').textContent=(frame/60).toFixed(2)+' s';
          if(!progress)progress=setTimeout(()=>{progress=0;schedule()},0);
          return
       }
       actors=result.actors;stats=result.stats;
       const l=t.hold?'定型 '+Math.round(100*t.hold)+'%':'自然发';
       labels=pair==='style'?[l,'强定型']:pair==='fixed'?['刚性跟随',l]:[l];
       $('speed').textContent=stats[0].speed.toFixed(1)+' m/s';
       $('time').textContent=(frame/60).toFixed(2)+' s';$('frame').value=frame;range($('frame'))
    }else if(compare&&ref){labels.push(ref.name)}
    const w=canvas.clientWidth,h=canvas.clientHeight,half=w/labels.length;
    if(w<20||h<20)return;
    const scale=Math.min(2,devicePixelRatio||1,Math.max(1,2300/w));
    if(canvas.width!==Math.round(w*scale)||canvas.height!==Math.round(h*scale)){
       canvas.width=Math.round(w*scale);canvas.height=Math.round(h*scale)
    }
    ctx.setTransform(scale,0,0,scale,0,0);
    const adjusted=Math.max(span,span*h/half*(motion?.81:.735));
    const camera={yaw:rad(yaw),elevation:rad(pitch),span:adjusted,focus,gray};
    const pair=compare&&!motion&&!!ref;
    field.draw(ctx,actors,camera,0,0,pair?half:w,h,scale);
    if(pair){
       const tag=ref.draw(ctx,camera,live.actor,half,0,half,h);
       labels[1]=ref.name+' · '+tag
    }
    const compact=half<300;
    for(let [i,label] of labels.entries()){
       const x=half*i+(compact?12:22),y=w<738?70:86;
       const s=pair==='fixed'?stats[i-1]:stats[i];
       ctx.fillStyle=i?'#916037':'#096d5c';ctx.fillRect(x,y-6,3,12);
       line(label,x+10,y,i?'#69492e':'#194d44','left',compact?12:13);
       if(s)line((compact?'':'发梢最大位移  ')+s.peak.toFixed(1)+' mm',x+8,y+22,'#405b54','left',11,500)
    }
    if(!motion&&annotated)annotate(live,camera,half,h);
    if(!compact&&w>700)line(String(Math.round(yaw))+'°',24,h-38,'#37524b','left',12,500);
    if(!motion&&live.actor.showInfluence){
       const y=h-78;
       ctx.save();ctx.fillStyle='#f6faf8ee';ctx.beginPath();ctx.roundRect(15,y-15,141,30,15);ctx.fill();
       line('轻',27,y,'#275248','left',11);
       line('重',145,y,'#775333','right',11);
       const strip=ctx.createLinearGradient(45,0,127,0);strip.addColorStop(0,'#19b6a7');strip.addColorStop(1,'#f87939');
       ctx.fillStyle=strip;ctx.fillRect(45,y-3,82,6);ctx.restore()
    }
    $('scene').dataset.frame=motion?String(frame):'';
    $('scene').dataset.shown=code+'-'+(motion?'hair':styled?'full':'head')
 }
 function update(id,force=true,selected=null){
    if(!motion){
       const rows=db.rows[piece][1];
       const row=rows.find(r=>r[0]===selected)||rows.find(r=>r[7]===id);
       selectedName=row?.[0];brush=row?{row,input:$('af-'+row[0])}:null;
       maskDirty=true
    }
    marker=id;const [cn,en,note]=TERMS[id];
    $('term').textContent=cn;$('english').textContent=en;$('meaning').textContent=note;
    document.querySelectorAll('.parameter').forEach(e=>e.classList.toggle('active',e.dataset.term===id&&(!selectedName||e.dataset.param===selectedName)));
    for(const b of $('more').children)pressed(b,b.dataset.key===id);
    if(!motion&&force){annotated=true;pressed($('annotate'),true)}
    schedule()
 }
 function setup(){
    const section=motion?'motion':piece;
    $('resident').value=code;
    $('brushBar').hidden=motion;$('lesson').hidden=true;
    pressed($('mask'),mask);pressed($('explain'),false);
    $('exchange').hidden=motion;
    $('note').textContent=motion?'双击滑杆恢复单项':'双击滑杆复位';
    $('playback').hidden=!motion;$('form').hidden=motion;
    $('haircut').hidden=$('annotate').hidden=motion;
    select('mode',motion?'motion':'shape');select('shade',gray?'gray':'color');select('scenes',clip);
    select('groups',piece);select('motionViews',pair);select('haircut',styled?'styled':'bare');
    pressed($('compare'),compare);pressed($('annotate'),annotated);
    $('zone').textContent={jaw:'下颌轮廓',nose:'鼻部结构',lips:'嘴唇与口角',brow:'眉形与毛流',lash:'眼睑与睫毛'}[piece];
    $('compare').textContent=compare?'收起原图':'对照原图';
    const rows=motion?controls:db.rows[piece][1],values=motion?tuning[code]:cards[code],seed=motion?defaults:db.defaults[code];
    $('controls').replaceChildren();$('more').replaceChildren();
    for(const [name,caption,lo,hi,step,_,unit,tag] of rows){
       const row=document.createElement('div');row.className='parameter';row.dataset.term=tag;row.dataset.param=name;
       const btn=document.createElement('button'),input=document.createElement('input'),out=document.createElement('output');
       btn.textContent=caption;btn.title='查看'+TERMS[tag][0]+'的含义';
       Object.assign(input,{type:'range',min:lo,max:hi,step:'any',value:values[name],id:'af-'+name});
       input.setAttribute('aria-label',caption);out.setAttribute('for',input.id);
       const show=()=>{
          input.value=values[name];range(input);
          out.textContent=textSetting(values[name],unit,step);input.setAttribute('aria-valuetext',out.textContent);
          row.classList.toggle('changed',values[name]!==seed[name])
       };
       const adjust=v=>{
          update(tag,false,name);values[name]=v;show();
          if(motion){if(playing)stop();schedule()}else requestShape(true)
       };
       input.oninput=()=>adjust(clamp(+((Math.round(+input.value/step))*step).toFixed(4),lo,hi));
       input.onchange=()=>{if(!motion)requestShape()};
       input.ondblclick=()=>{adjust(seed[name]);if(!motion)requestShape()};
       input.onkeydown=e=>{
         if(!['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.key))return;
         e.preventDefault();adjust(clamp(+(values[name]+(['ArrowRight','ArrowUp'].includes(e.key)?step:-step)).toFixed(4),lo,hi));
         if(!motion)requestShape()
       };
       btn.onclick=()=>update(tag,true,name);input.onfocus=()=>update(tag,false,name);
       row.append(btn,input,out);$('controls').append(row);show()
    }
    for(const key of marks[section]){
       const b=document.createElement('button');b.textContent=TERMS[key][0];b.dataset.key=key;
       b.onclick=()=>update(key);$('more').append(b)
    }
    update(marks[section][0],false);
    const uri=new URL(location.href);uri.search='';uri.searchParams.set('id',code);
    if(motion){uri.searchParams.set('mode','motion');uri.searchParams.set('clip',clip)}
    else{uri.searchParams.set('part',piece);if(compare)uri.searchParams.set('compare','1');uri.searchParams.set('hair',styled?'on':'off')}
    if(gray)uri.searchParams.set('gray','1');history.replaceState(null,'',uri)
 }

 function requestShape(preview=false){
    stop();dirty=true;revision++;clearTimeout(previewDue);
    if(preview&&live?.sculpt&&!motion&&live.meta.code===code){
       pending=null;dragging=true;status();maskDirty=true;
       $('scene').dataset.ready='false';schedule();return
    }
    dragging=false;
    // One evaluation in flight and one coalesced request. The last released
    // value always produces a final studio mesh, even after a fast scrub.
    pending=null;
    const token=revision;
    previewDue=setTimeout(()=>{
       if(token!==revision)return;
       pending={token,tier:preview&&!motion&&!styled?'preview':'studio'};
       pump()
    },preview?(styled?450:76):0)
 }
 async function pump(){
    if(waiting||!pending)return;
    const {token,tier}=pending;pending=null;waiting=true;
    const kind=motion?'hair':styled?'full':'head',id=code,useRef=compare&&!motion,key=id+kind;
    $('scene').dataset.ready='false';
    const delay=setTimeout(()=>{if(token!==revision)return;status(kind==='hair'?'正在绑定发束…':kind==='full'?'正在生成发型和衣装…':'正在生成精模…')},380);
    let next=null,mate=null;
    try{
       const needed=useRef&&refKey!==key;
       const options={code:id,kind,tier,clips:db.clips,values:{...cards[id]},rows:db.rows};
       next=await field.model(options);
       if(token!==revision)return;
       if(needed)mate=await artwork(id,kind,db.art[id]);
       if(token!==revision)return;
       live?.dispose();live=next;next=null;
       if(!useRef||needed){ref?.dispose();ref=mate;mate=null;refKey=useRef?key:''}
       if(motion){$('guides').textContent=live.meta.guides;$('branches').textContent=live.meta.branches}
       dirty=false;maskDirty=true;paint();status();
       $('scene').dataset.ready='true';$('scene').dataset.tier=tier
    }catch(e){if(token===revision)error(e)}
    finally{
        clearTimeout(delay);waiting=false;next?.dispose();mate?.dispose();
        if(pending)pump()
    }
 }
 const sync=()=>{stop();frame=0;setup();home();requestShape()};
 function setCode(id){code=id;sync()}
 $('resident').onchange=e=>setCode(e.currentTarget.value);
 group('mode',null,k=>{if(motion===(k==='motion'))return;motion=k==='motion';sync()});
 group('groups',tabs,k=>{piece=k;setup();home()});
 group('scenes',takeNames,k=>{clip=k;stop();frame=0;setup();schedule()});
 group('motionViews',null,k=>{pair=k;select('motionViews',pair);schedule()});
 group('shade',null,k=>{gray=k==='gray';select('shade',k);schedule()});
 group('haircut',null,k=>{if(styled===(k==='styled'))return;styled=!styled;sync()});
 group('views',null,k=>{yaw=(compare&&!motion?direction(code):1)*+k;pitch=0;select('views',k);schedule()});
 $('compare').onclick=()=>{compare=!compare;setup();requestShape()};
 $('annotate').onclick=()=>{annotated=!annotated;pressed($('annotate'),annotated);schedule()};
 $('fit').onclick=()=>home(!motion&&!whole);
 $('mask').onclick=()=>{mask=!mask;pressed($('mask'),mask);maskDirty=true;schedule()};
 $('explain').onclick=()=>{
    $('lesson').hidden=!$('lesson').hidden;pressed($('explain'),!$('lesson').hidden)
 };
 $('play').onclick=play;
 $('frame').oninput=e=>{frame=+e.target.value;stop();range(e.target);schedule()};
 $('reset').onclick=()=>{
    if(motion){stop();tuning[code]={...defaults};setup();schedule();return}
    for(let [name] of db.rows[piece][1])cards[code][name]=db.defaults[code][name];
    setup();requestShape()
 };
 function pointHit(e){
    if(!handle||!brush||!annotated||motion)return false;
    const r=canvas.getBoundingClientRect(),x=e.clientX-r.left,y=e.clientY-r.top;
    return Math.hypot(handle.x-x,handle.y-y)<17||
       (Math.abs(x-handle.tx)<handle.len/2+3&&Math.abs(y-handle.ty)<16)
 }
 canvas.onpointerdown=e=>{
    if(e.button!==0||!e.isPrimary)return;
    const edit=pointHit(e)?brush:null;
    canvas.setPointerCapture(e.pointerId);
    anchor={x:e.clientX,y:e.clientY,yaw,pitch,brush:edit,dx:0,dy:0,
        value:edit?Number(edit.input.value):0,point:handle}
 };
 canvas.onpointermove=e=>{
    if(!anchor){canvas.dataset.tool=pointHit(e)?'point':'orbit';return}
    if(!e.isPrimary)return;
    const dx=e.clientX-anchor.x,dy=e.clientY-anchor.y;
    if(anchor.brush){
       const {input,row}=anchor.brush,[name,,lo,hi,step]=row;
       const upright=['browHead','browPeak','browTail','canthalTilt','lidOpen','tipRise','upperLip','cornerLift','curl','bow'];
       const down=['chinDrop','column','alarBase','lowerLip','stomionDrop','lashLower'];
       const vertical=upright.includes(name)||down.includes(name);
       const upward=upright.includes(name);
       const reverse=anchor.point.x<canvas.clientWidth*(compare?.25:.5);
       const side=['gonion','alarSpan','browGap','tailLength','oralSpan','chinSpan','neckWidth','fissureSpan','fan','peakAt'].includes(name)&&reverse?-1:1;
       const gain=(hi-lo)/Math.max(156,canvas.clientHeight*.37);
       let value=clamp(anchor.value+(vertical?(upward?-dy:dy):dx*side)*gain,lo,hi);
       value=clamp(Number((Math.round(value/step)*step).toFixed(4)),lo,hi);
       if(value===+input.value)return;
       input.value=value;
       const t=(value-anchor.value)/Math.max(hi-lo,.001);
       anchor.dx=vertical?0:t*side*canvas.clientHeight*.06;
       anchor.dy=vertical?t*(upward?-1:1)*canvas.clientHeight*.06:0;
       input.dispatchEvent(new Event('input'));return
    }
    yaw=(anchor.yaw+dx*.38)%360;pitch=clamp(anchor.pitch+dy*.29,-56,55);
    select('views','');schedule()
 };
 canvas.onlostpointercapture=canvas.onpointerup=canvas.onpointercancel=()=>{
    if(anchor?.brush&&dragging)anchor.brush.input.dispatchEvent(new Event('change'));
    anchor=null
 };
 canvas.ondblclick=()=>home();
 canvas.addEventListener('wheel',e=>{
    e.preventDefault();span=clamp(span*Math.exp(clamp(e.deltaY,-135,135)*.0024),.04,.93);schedule()
 },{passive:false});
 exchangeFace($('exchange'),
   ()=>({version:1,code,values:cards[code]}),
   ()=>Object.values(db.rows).flatMap(a=>a[1].map(r=>[r[0],r[2],r[3]])),
   data=>{cards[code]=data;setCode(code)}
 );
 $('save').onclick=()=>{
    const recipe={version:1,code,values:cards[code],hair:tuning[code]};
    offer(code+'-AF.json',new Blob([JSON.stringify(recipe,null,2)+'\n'],{type:'application/json'}))
 };
 $('load').onclick=()=>$('import').click();
 function validate(obj,rows){
    if(!obj||Array.isArray(obj)||typeof obj!=='object')throw Error('缺少配方参数');
    const fields=new Map(rows.map(r=>[r[0],r]));
    for(const [key,v] of Object.entries(obj)){
       const r=fields.get(key);
       if(!r||!Number.isFinite(v)||v<r[2]||v>r[3])throw Error('请检查参数 '+key)
    }
 }
 $('import').onchange=async e=>{
    const input=e.target,file=input.files[0];if(!file)return;
    try{
       if(file.size>65536)throw Error('配方文件过大');
       const data=JSON.parse(await file.text());
       if(!data||data.version!==1||typeof data.code!=='string'||!Object.hasOwn(cards,data.code))throw Error('无法识别这份居民配方');
       validate(data.values,Object.values(db.rows).flatMap(a=>a[1]));validate(data.hair??{},controls);
       cards[data.code]={...db.defaults[data.code],...data.values};tuning[data.code]={...defaults,...data.hair};
       setCode(data.code)
    }catch(e){error(e)}finally{input.value=''}
 };
 $('export').onclick=async()=>{
    const btn=$('export'),id=code;btn.disabled=true;status('正在生成全身静态模型…');
    try{
       const r=await send(id,'glb',cards[id]);offer(id+'-AF.glb',await r.blob());status()
    }catch(e){error(e)}finally{btn.disabled=false}
 };
 new ResizeObserver(schedule).observe($('scene'));
 document.addEventListener('visibilitychange',()=>{if(document.hidden)stop()});
 sync()
}
if(args.has('film')){
 document.body.classList.add('film');
 import('./review.js').then(m=>m.review(args)).catch(error)
}else start().catch(error)
