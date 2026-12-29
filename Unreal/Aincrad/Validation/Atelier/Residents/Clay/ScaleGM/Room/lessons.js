// The scale room and standalone viewer both mount this same native session.
// Its 14 MiB of scratch storage is not instantiated until the panel opens.
function mountRenderingLessons(){
 const module64='__RENDER_MODULE__',explain=__NOTES__;
 const $=id=>document.getElementById('lr'+id);
 const modal=document.getElementById('renderRoom'),launcher=document.getElementById('openLab');
 const small=matchMedia('(max-width:790px)'),quiet=matchMedia('(prefers-reduced-motion:reduce)');
 const params=new URLSearchParams(location.search),only=document.body.hasAttribute('data-lessons');
 const canvas=$('Canvas'),ctx=canvas.getContext('2d',{alpha:false});
 let d,info=[],section=0,dual=false,lastTime=null,timer=0,notice=0,active=false;
 const pad=x=>String(x).padStart(3,'0');
 const units=v=>String(v).replace(/(\d) %$/,'$1%').trim();
 const spec=()=>info[d.labTopic()-1];
 const amount=v=>units((v/spec().scale)+' '+spec().unit);
 const ways=['软件渲染','GPU 对照 · CPU 参考','并行计算 · CPU 参考','近似算法','四帧重建 · 通用算法','时序模型'];
 const show=message=>{
   clearTimeout(notice);$('Notice').textContent=message;$('Notice').hidden=false;
   notice=setTimeout(()=>$('Notice').hidden=true,2800);
 };
 const action=(owner,text,fn)=>{
   const b=document.createElement('button');b.type='button';b.textContent=text;
   b.onclick=fn;owner.append(b);return b;
 };
 function list(){
   const nav=$('List'),popup=$('Select'),q=$('Find').value.toLowerCase().trim();
   nav.replaceChildren();popup.replaceChildren();
   const id=d.labTopic();
   let current=null;
   for(const t of info){
     if(q?!(t.name+' '+t.en+' '+t.alias+' '+pad(t.id)).toLowerCase().includes(q):t.group!==section)continue;
     const b=action(nav,'',()=>select(t.id));
     const n=document.createElement('span');n.textContent=pad(t.id);
     b.dataset.topic=t.id;b.append(n,document.createTextNode(t.name));b.title=t.en;
     b.setAttribute('aria-current',String(t.id===id));
     if(t.id===id)current=b;
     popup.add(new Option(pad(t.id)+'　'+t.name,t.id,false,t.id===id));
   }
   if(!nav.childElementCount){nav.textContent='没有匹配项';popup.add(new Option('没有匹配项',''))}
   if(!current&&popup.options.length>0&&popup.options[0].value){
      popup.add(new Option('选择结果','',true,true),0);
   }
   popup.disabled=!popup.options[0]?.value&&popup.options.length===1;
   [...$('Tabs').children].forEach((b,k)=>b.setAttribute('aria-pressed',String(k===section)));
   if(!small.matches&&current&&modal.open){
     const offset=current.getBoundingClientRect().top-nav.getBoundingClientRect().top;
     if(offset<0||offset+current.offsetHeight>nav.clientHeight)nav.scrollTop+=offset-nav.clientHeight*.45;
   }
 }
 function init(){
   const bytes=Uint8Array.from(atob(module64),c=>c.charCodeAt(0));
   d=new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports;
   const memory=new Uint8Array(d.memory.buffer),decode=new TextDecoder();
   const name=(id,k,language=0)=>{
     const off=d.labText(id,k,language);return decode.decode(memory.subarray(off,memory.indexOf(0,off)));
   };
   for(let id=1;id<=d.labSize();++id){
      const [min,max,initial,base,scale,method,moves]=[0,1,2,3,4,5,6].map(k=>d.labSpec(id,k));
      const group=Math.floor((id-1)/20);
      info.push({id,name:name(id,0),en:name(id,0,2),alias:explain[id-1][0],knob:name(id,1),hint:name(id,2),unit:name(id,3),
                 min,max,initial,base,scale,method,moves,group});
      if((id-1)%20===0){
         const tab=action($('Tabs'),name(id,4),()=>{section=group;$('Find').value='';select(id)});
         tab.title=pad(id)+' – '+pad(id+19);tab.dataset.section=group;
      }
   }
 }
 function cancel(){if(timer)cancelAnimationFrame(timer);timer=0;lastTime=null}
 function step(ms){
   timer=0;if(!modal.open||document.hidden||!spec().moves||d.labPaused())return;
   const frame=d.labTime();
   if(lastTime!==null)d.labAdvance((ms-lastTime)/1000);
   lastTime=ms;
   if(frame!==d.labTime())paint();
   timer=requestAnimationFrame(step);
 }
 function schedule(){
   cancel();
   const play=spec().moves&&!d.labPaused();
   $('Play').textContent=play?'暂停':'播放';
   if(play&&modal.open&&!document.hidden)timer=requestAnimationFrame(step);
 }
 function renderOne(value,time,w0,x,y){
   const start=performance.now(),ptr=d.labRender(d.labTopic(),value,time,w0);
   if(!ptr)throw Error('实验参数不在可用范围');
   const elapsed=performance.now()-start;
   const frame=new ImageData(new Uint8ClampedArray(d.memory.buffer,ptr,w0*w0*2),w0,w0/2);
   ctx.putImageData(frame,x,y);
   return elapsed;
 }
 function paint(){
   if(!modal.open)return;
   const t=spec(),frame=d.labTime(),v=d.labValue();
   const heavy=[3,27,32,33,46,55,78].includes(t.id);
   const anim=t.moves&&!d.labPaused()&&!document.hidden;
   const width=heavy?(anim?240:384):dual?448:anim?448:704;
   const stacked=small.matches&&dual;
   const wide=width*(dual&&!stacked?2:1),high=width/2*(stacked?2:1);
   if(canvas.width!==wide||canvas.height!==high){canvas.width=wide;canvas.height=high}
   if(dual)renderOne(t.base,frame,width,0,0);
   const ms=renderOne(v,frame,width,dual&&!stacked?width:0,stacked?width/2:0);
   if(dual){
     ctx.fillStyle='#d4f1e5';
     if(stacked)ctx.fillRect(0,width/2-1,width,2);else ctx.fillRect(width-1,0,2,width/2);
     $('Left').textContent='参考　'+amount(t.base);
     $('Right').textContent='当前　'+amount(v);
   }
   const counter=(id,work,aux)=>{
     if(id===8)return work+' 簇 · '+aux+' 面';
     if(id===14)return work*2+' 面';
     if(id===15||id===16)return '可见 '+work;
     if(id===51||id===52)return work+' 次覆盖测试';
     if(id===54)return work+'² 输入';
     if(id===76)return work+' 节点';
     if(id===86)return '末端误差 '+work+' mm';
     if(id===89)return ['待机','行走','跳起','落地'][work-1];
     if(id===90)return work?'命中':'未命中';
     if(id>=91&&id<=93)return work+' 次提交 · '+aux+' 个对象';
     if(id===94)return work+' 面';
     if(id===96)return '峰值 '+aux+' 层';
     if(id===99)return work+' 条撕裂线';
     if(id===100)return work+' 帧超出 16.67 ms';
     return '';
   };
   const detail=counter(t.id,d.labWork(0),d.labWork(1));
   $('Method').textContent=ways[t.method]+(detail?'　·　'+detail:'');
   $('Meter').textContent='Wasm　'+width+' × '+width/2+'　'+ms.toFixed(2)+' ms';
   $('Meter').title='单次当前画面的内核墙钟耗时，受浏览器计时精度影响，未计入画布合成与游戏渲染。';
   $('Value').value=v;$('Value').setAttribute('aria-valuetext',amount(v));$('Number').value=amount(v);
   $('Time').value=frame;$('At').value=(frame/60).toFixed(2)+' s';
   canvas.dataset.topic=t.id;canvas.dataset.frame=frame;canvas.dataset.value=v;
 }
 function select(id){
   if(!Number.isInteger(id)||id<1||id>d.labSize())return;
   const changed=id!==d.labTopic();
   d.labSelect(id);
   if(quiet.matches&&changed&&spec().moves&&!d.labPaused())d.labPress(183);
   const t=spec();section=t.group;
   $('ID').textContent=pad(id);$('Topic').textContent=t.name;$('EN').textContent=t.en;
   $('Value').min=t.min;$('Value').max=t.max;$('Label').textContent=t.knob;
   $('Clock').hidden=!t.moves;document.getElementById('labHelp').textContent=t.hint;
   $('Explain').textContent=explain[t.id-1][1];
   canvas.setAttribute('aria-label',t.name+'　'+t.hint);
   list();paint();schedule();
 }
 function compare(value){
   dual=value;modal.classList.toggle('compare',dual);
   $('Single').setAttribute('aria-pressed',String(!dual));$('Pair').setAttribute('aria-pressed',String(dual));
   $('Side').hidden=!dual;paint();
 }
 function open(){
   if(!d)init();
   if(!modal.open)modal.showModal();
   if(!active){
     active=true;
     const id=Number(params.get('lab'));
     select(Number.isInteger(id)&&id>=1&&id<=100?id:1);
     const v=Number(params.get('level')),f=Number(params.get('tick'));
     if(params.has('level')&&Number.isInteger(v)&&v>=spec().min&&v<=spec().max)d.labSet(v);
     if(params.has('tick')&&Number.isInteger(f)&&f>=0&&f<360&&spec().moves)d.labSeek(f);
     if(params.get('pair')==='1')compare(true);
   }else list();
   paint();schedule();
 }
 function neighbor(k){
   $('Find').value='';select((d.labTopic()-1+k+info.length)%info.length+1);
 }
 $('Prev').onclick=()=>neighbor(-1);$('Next').onclick=()=>neighbor(1);
 $('Find').oninput=list;$('Select').onchange=()=>select(Number($('Select').value));
 $('Find').addEventListener('keydown',e=>{if(e.key==='Enter')$('List').querySelector('button')?.click()});
 $('Single').onclick=()=>compare(false);$('Pair').onclick=()=>compare(true);
 $('Play').onclick=()=>{d.labPress(183);schedule();paint()};
 $('Step').onclick=()=>{d.labPress(186);schedule();paint()};
 $('Time').oninput=()=>{d.labSeek(Number($('Time').value));schedule();paint()};
 $('Value').oninput=()=>{d.labSet(Number($('Value').value));paint()};
 $('Reset').onclick=()=>{
   d.labPress(184);if(quiet.matches&&spec().moves)d.labPress(183);
   paint();schedule();
 };
 $('Close').onclick=()=>modal.close();
 $('Link').onclick=async()=>{
   const u=new URL(location.href);u.search='';
   u.searchParams.set('lab',d.labTopic());u.searchParams.set('level',d.labValue());
   if(spec().moves)u.searchParams.set('tick',d.labTime());
   if(dual)u.searchParams.set('pair',1);
   try{await navigator.clipboard.writeText(u.toString());show('已复制当前参数与帧位置')}
   catch{show('链接复制受限，可用编号 '+pad(d.labTopic())+' 重新打开')}
 };
 $('Image').onclick=()=>{
   const link=document.createElement('a');
   link.download=pad(d.labTopic())+'-'+spec().name+'-'+d.labValue()+'-'+pad(d.labTime())+'.png';
   link.href=canvas.toDataURL('image/png');link.click();
 };
 modal.addEventListener('keydown',e=>{
   e.stopPropagation();
   if(e.target.tagName==='INPUT'||e.target.tagName==='SELECT')return;
   if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();neighbor(e.key==='ArrowLeft'?-1:1)}
 });
 modal.addEventListener('close',cancel);
 document.addEventListener('visibilitychange',()=>{if(modal.open){paint();schedule()}});
 small.addEventListener('change',()=>{if(modal.open)paint()});
 if(only){
   $('Close').hidden=true;
   modal.addEventListener('cancel',e=>e.preventDefault());
 }
 if(launcher)launcher.onclick=open;
 if(only||params.has('lab'))open();
}
mountRenderingLessons();
