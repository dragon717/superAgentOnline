import {Studio,project,basis,mul,vadd,sub,turn,dot} from './scene.js';
const $=id=>document.getElementById(id);
const stage=$('stage'),grid=$('grid').getContext('2d'),ink=$('ink').getContext('2d');
let studio, catalog=[], rows=[], active='', group='all', view='front', yawModel=0, dirty=false;
let selection=new Set(),bareOuter=new Set();
const initial=new URLSearchParams(location.search);
let surface=initial.get('look')==='material'||(initial.get('portrait')==='1'&&!initial.has('look'))?'material':'clay';
const tinted=()=>surface==='material'||!!clothPreview?.active();
const dyes=new Map();
const hair=$('showHair'),labels=$('showTags'),gridSwitch=$('showGrid'),body=$('showBody'),anatomy=$('showBones');
const C={yaw:0,el:0,perspective:false,span:34,dist:250,center:[0,14,0],w:100,h:100,fit:34};
const state=()=>({group,surface,unclothed:[...bareOuter],view,yawModel,active,show:rows.map(r=>r.id),flags:[hair,labels,gridSwitch,body,anatomy].map(e=>e.checked),camera:{center:C.center,yaw:C.yaw,el:C.el,perspective:C.perspective,span:C.span,fit:C.fit}});
let dpr=1, hit=[], bad=[], msg=0, pendingURL=null;
const clamp=(x,a,b)=>Math.min(b,Math.max(a,x));
const kindLabel={hero:'主角',npc:'居民',wildlife:'野生动物',monster:'类人魔物',giant:'巨型生命'};
const biped=r=>r.pose==='T';
const withHair=r=>r.kind==='npc'||r.kind==='hero';
const viewLabel={front:'正面',rear:'背面',side:'侧面',top:'俯视',iso:'斜看',free:'自由'};
function envelope(r){
 const e=r.outfitBoundsMm,b=r.boundsMm;
 if(!e)return b;
 return {min:e.min.map((q,j)=>Math.min(q,b.min[j])),max:e.max.map((q,j)=>Math.max(q,b.max[j]))}
}
const unit=(mm,decimal=true)=> mm==null?'—':mm>=3000?(mm/1000).toFixed(decimal?2:1)+' m':(mm/10).toFixed(1)+' cm';
const topName=r=>r.kind==='npc'?'含头发最高点':(r.topLabel||'轮廓顶');
const top=r=>withHair(r)&&!hair.checked?r.heightMm:body.checked&&r.bodyTopMm?r.bodyTopMm:r.topMm;
function tip(text,lifetime=2200){
 $('warn').textContent=text;$('warn').hidden=!text;
 clearTimeout(msg);if(lifetime)msg=setTimeout(()=>{$('warn').hidden=true},lifetime);
}
function axes(){
 Object.assign(C,basis(C));C.dist=C.perspective?C.span/(2*Math.tan(Math.PI*24/180)):300;
}
function projectRow(r,q){
 return project(vadd(r.pos,turn(q,r.rot)),C);
}
function allCorners(r){
 const b=envelope(r),res=[];
 for(let k=0;k<8;k++){
   let v=[0,1,2].map(j=>((k&(1<<j))?b.max[j]:b.min[j])*.001);
   if(k&2)v[1]=Math.max(top(r),r.outfitBoundsMm?.max?.[1]||0)*.001;
   res.push(vadd(r.pos,turn(v,r.rot)));
 }
 return res
}
function enabled(item,g){
 if(g==='custom')return selection.has(item.id);

 return g==='all'||item.kind===g;
}
let portrait=null;
let clothPreview=null;
let walk=null;
function measuring(){
 walk=null;
 updateList();loadVisible();invalidate();
}
function stepClock(){
 if(!walk)return;
 const layer=studio.data.get(walk.id);
 if(!layer?.gait||document.hidden||walk.paused){walk.last=0;return}
 const now=performance.now();
 if(walk.last)walk.time+=(now-walk.last)*.001;
 walk.last=now;
}

// Scope is the visible residents. Portrait and Shift-click address one person.
// The running solver owns the third selection; leaving it restores the static view.
function currentResident(){
 const actor=rows.find(r=>r.id===active);
 return actor?.kind==='npc'&&actor.outfitName?actor:null;
}
function syncModes(){
 const actor=currentResident(),first=actor||rows.find(r=>r.kind==='npc'&&r.outfitName);
 const turns=rows.some(biped);
 const gait=rows.length===1&&rows[0].rigGlb&&!portrait?.visible();
 if(!gait||walk?.id!==rows[0]?.id)walk=null;
 $('stride').hidden=!gait;
 $('walk').textContent=walk?(walk.paused?'继续':'暂停'):'行走';
 $('walk').setAttribute('aria-pressed',walk&&!walk.paused?'true':'false');
 $('measure').hidden=!walk;
 $('residentModes').hidden=!turns;
 $('wardrobe').hidden=!first;
 $('makeup').hidden=!first;
 $('tryCloth').closest('label').hidden=!first;
 $('showHair').closest('label').hidden=!rows.some(withHair);
 $('showBones').closest('label').hidden=!first;
 for(const input of $('preview').querySelectorAll('input'))input.checked=input.value===(clothPreview?.active()?'cloth':surface);
 $('showBody').closest('label').hidden=!rows.some(r=>r.bodyTopMm);
 if(!first)return;
 const on=portrait?.appearanceOf(first.id).on??(initial.get('lookPreset')==='natural');
 for(const radio of $('makeup').querySelectorAll('input')){
   radio.checked=(radio.value==='on')===on;radio.disabled=!portrait;
 }
 const worn=!bareOuter.has(first.id);
 for(const input of $('wardrobe').querySelectorAll('input'))input.checked=(input.value==='full')===worn;
 $('tryCloth').disabled=!actor||!clothPreview;
 $('tryCloth').parentElement.title=actor?'穿好外衣并聚焦'+actor.name+'，模拟四秒衣料运动':'请先选中一位居民';
}
function materialFor(r){
 const layer=studio.data.get(r.id);
 if(!tinted()||portrait?.visible()||r.kind!=='npc'||!layer||layer.colored||layer.coloring)return;
 const room=studio;
 const epoch=version;
 layer.coloring=true;
 let bytes=dyes.get(r.id);
 if(!bytes){
   bytes=fetch(r.folder+'/'+r.id+'.face',{cache:'no-store'}).then(res=>{
     if(!res.ok)throw Error('缺少材质文件');
     return res.arrayBuffer();
   });
   dyes.set(r.id,bytes);
 }
 bytes.then(raw=>{
   if(epoch!==version||room!==studio||room.data.get(r.id)!==layer)return;
   room.colorize(r.id,layer,raw,layer.version===r.folder+'/'+r.glb);invalidate();
 }).catch(err=>{
   if(epoch!==version||room!==studio||room.data.get(r.id)!==layer)return;
   dyes.delete(r.id);
   if(tinted()){
     surface='clay';clothPreview?.reset();syncModes();invalidate();
     tip(r.name+' · '+err.message+'，已恢复灰模',5500);
   }
 }).finally(()=>{layer.coloring=false});
}
function syncSurface(){
 if(C.w!==stage.clientWidth||C.h!==stage.clientHeight)resize();
 syncModes();portrait?.setColor(tinted());rows.forEach(materialFor);invalidate();
}
function chooseLook(next){
 if(next==='cloth'){
   const actor=currentResident();
   if(!actor||!clothPreview){syncModes();return}
   if(portrait?.visible()){
     portrait.close();select(actor.id);
   }else portrait?.endRuler();
   bareOuter.delete(actor.id);
   updateList();clothPreview.open();loadVisible();
 }else{
   surface=next==='material'?'material':'clay';
   clothPreview?.reset();syncSurface();
 }
}
function changeWear(full,single){
 for(const r of rows)if(r.kind==='npc'&&r.outfitName&&(!single||r.id===active)){
   if(full)bareOuter.delete(r.id);else bareOuter.add(r.id);
 }
 updateList();invalidate();
}
function updateList(){
 portrait?.syncRoom?.();
 clothPreview?.sync();
 const present=new Set(rows.map(r=>r.id));
 syncModes();
 for(let d of $('list').querySelectorAll('.item')){
   let on=present.has(d.dataset.id);d.querySelector('input').checked=on;
   d.classList.toggle('is-selected',d.dataset.id===active);
   d.querySelector('.figure').textContent=unit(catalog.find(r=>r.id===d.dataset.id).heightMm,false);
 }
 $('count').textContent=rows.length+' / '+catalog.length;
 for(let el of $('group').querySelectorAll('button'))el.setAttribute('aria-pressed',el.dataset.value===group);
 for(let el of $('views').querySelectorAll('button'))el.classList.toggle('on',el.dataset.value===view);
 const r=catalog.find(q=>q.id===active);
 const stats=$('details');stats.replaceChildren();
 if(!r)return;
 const head=document.createElement('h3');head.textContent=r.name;
 const badge=document.createElement('span');badge.className='stage';badge.textContent=r.id+' · '+(walk?.id===r.id?(walk.paused?'步态暂停':'行走预览'):biped(r)?r.pose+' 形站姿':'自然站立');
 head.appendChild(badge);stats.appendChild(head);
 const stat=(key,v,cls='')=>{
  if(v==null||v==='—')return;
  let row=document.createElement('div'),num=document.createElement('b');
  row.className='stat '+cls;row.textContent=key;num.textContent=v;row.appendChild(num);stats.appendChild(row)
 };
 stat(walk?.id===r.id?'量体身高 · 到颅顶':biped(r)?'身高 · 到颅顶':'肩高 · 不计背饰',unit(r.heightMm),'major');
 stat(topName(r),unit(r.topMm),'top');
 if(biped(r)){
   if(r.bodyType)stat('体型',r.bodyType);
   if(r.outfitName)stat('服装',bareOuter.has(r.id)?'无衣素体':r.outfitName);
   stat('臂展',unit(r.spanMm));stat('头长',unit(r.headMm));stat('手长',unit(r.handMm));
   if(r.headUnits)stat('头身比',r.headUnits.toFixed(2)+' 头身');
 }else{
   stat('体长',unit(r.lengthMm));stat('最宽处',unit(r.widthMm??r.boundsMm.max[0]-r.boundsMm.min[0]));
   if(r.bodyTopMm)stat('兽身最高点',unit(r.bodyTopMm));
 }
 let detail=document.createElement('p');
 const compare=rows.find(q=>q.kind==='npc'&&q.id==='K03')||catalog.find(q=>q.id==='K03');
 const vs=compare&&r.kind!=='npc'?('最高点相当于 '+(r.topMm/compare.heightMm).toFixed(1)+' 个'+compare.name+'的身高。'):'';
 detail.textContent=(r.revision?r.revision+'　':'')+vs;stats.appendChild(detail);
 $('toggle').textContent=rows.length===1?'全部同台':'只看选中';
}
function makeList(){
 const host=$('list');host.replaceChildren();
 for(const k of ['hero','npc','wildlife','monster','giant']){
    const batch=catalog.filter(r=>r.kind===k).sort((a,b)=>a.heightMm-b.heightMm);if(!batch.length)continue;
    const title=document.createElement('h3');title.textContent=kindLabel[k]+'　/　'+(biped(batch[0])?'身高':'肩高');host.appendChild(title);
    for(const r of batch){
      const d=document.createElement('div');d.className='item';d.dataset.id=r.id;
      const check=document.createElement('input');check.type='checkbox';check.setAttribute('aria-label','显示'+r.name);
      check.addEventListener('change',()=>{
        selection=new Set(rows.map(u=>u.id));
        if(check.checked){selection.add(r.id);active=r.id}else selection.delete(r.id);
        if(!selection.size){check.checked=true;tip('至少保留一位对照对象');return}
        arrange('custom',view==='free'?'front':view);
      });
      const button=document.createElement('button'), id=document.createElement('span'),n=document.createElement('span');
      id.className='id';id.textContent=r.id==='Boar'?'M01':r.id;n.className='figure';button.append(id,r.name,n);
      button.addEventListener('click',()=>select(r.id));
      button.addEventListener('dblclick',()=>fit(true));
      d.append(check,button);host.appendChild(d)
    }
 }
}
function select(id){
 active=id;
 if(!rows.some(r=>r.id===active)){
   selection=new Set(rows.map(r=>r.id));selection.add(id);arrange('custom',view==='free'?'front':view);return;
 }
 updateList();invalidate();loadVisible()
}
function arrange(g,v,frame=true){
 group=g;view=v;rows=catalog.filter(r=>enabled(r,g));
 if(!rows.length){group='all';rows=catalog.slice()}
 if(!rows.length)return;
 if(!rows.some(r=>r.id===active))active=rows[0].id;
 let rank=o=>o.heightMm;
 rows.sort((a,b)=>rank(a)-rank(b));
 const topView=v==='top';
 const useSide=v==='side';
 let pen=0;
 yawModel=useSide?Math.PI*.5:v==='rear'?Math.PI:0;
 const maxH=Math.max(...rows.map(r=>r.topMm*.001));
 for(let [i,r] of rows.entries()){
   r.rot=yawModel;
   if(useSide&&(r.id==='G01'||r.id==='M02'))r.rot=-r.rot; // face the other animal
   const b=envelope(r),lo=mul(b.min,.001),hi=mul(b.max,.001);
   const mid=turn(mul(vadd(lo,hi),.5),r.rot);
   const width=useSide?hi[2]-lo[2]:hi[0]-lo[0];
   const space=i===0?0:r.kind==='giant'||rows[i-1].kind==='giant'?Math.max(.88,maxH*.049):.18;
   pen+=space+width*.5;r.pos=[-pen-mid[0],-lo[1],-mid[2]];
   pen+=width*.5
 }
 for(const r of rows)r.pos[0]+=pen*.5;
 C.el=topView?Math.PI/2:v==='iso'?.27:0;
 C.yaw=v==='iso'?-.59:0;C.perspective=false;
 if(frame)fit(!!portrait?.liveRuler?.()||!!clothPreview?.active());
 updateList();invalidate();loadVisible();
}
function fit(single){
 if(portrait?.visible()){portrait.setView(view==='free'?'iso':view);return}
 let chosen=single?rows.filter(r=>r.id===active):rows;if(!chosen.length)return;
 axes();const points=chosen.flatMap(allCorners);
 const extent=vec=>{let k=points.map(p=>dot(p,vec));return [Math.min(...k),Math.max(...k)]};
 const [l,r]=extent(C.right),[b,t]=extent(C.up),[n,f]=extent(C.back);
 let vertical=Math.max(t-b,0.4),horizontal=Math.max(r-l,.26);
 let span=Math.max(vertical/(C.h<440?.68:.755),horizontal*C.h/C.w/(C.w<600?.79:.856));
 if(C.perspective)span+=.51*(f-n);
 C.center=vadd(vadd(mul(C.right,(r+l)*.5),mul(C.up,(b+t)*.5)),mul(C.back,(n+f)*.5));
 if(!single)C.fit=span;
 C.span=clamp(span,.042,360);axes();invalidate();loadVisible()
}
const isGiantRow=r=>r.kind==='giant';
function drawMarks(){
 if(portrait?.visible()){hit=[];portrait.background(grid,ink);return}
 const w=C.w,h=C.h,m=h/C.span,c=grid,ctx=ink;
 c.clearRect(0,0,w,h);ctx.clearRect(0,0,w,h);hit=[];
 const bg=c.createLinearGradient(0,0,0,h);bg.addColorStop(0,'#f5f6f2');bg.addColorStop(.7,'#eff2ef');bg.addColorStop(1,'#dbe5e2');
 c.fillStyle=bg;c.fillRect(0,0,w,h);
 const flat=Math.abs(C.el)<.00001&&!C.perspective&&Math.abs(Math.sin(C.yaw))<.00001;
 const plan=C.el>1.566&&!C.perspective;
 const ground=project([0,0,0],C),baseY=ground[1];
 const pattern=(g,a,b,d,e,col,width=1,dash=[])=>{g.beginPath();g.setLineDash(dash);g.lineWidth=width;g.strokeStyle=col;g.moveTo(a,b);g.lineTo(d,e);g.stroke();g.setLineDash([])};
 const label=(g,value,x,y,col='#4e676a',size=11,align='center',bold=false)=>{
   g.textAlign=align;g.textBaseline='middle';g.fillStyle=col;
   g.font=(bold?'600 ':'')+size+'px "SF Pro Text","PingFang SC",Arial,sans-serif';g.fillText(value,x,y);
 };
 const tag=(g,value,x,y,col,size=11)=>{
   g.font='600 '+size+'px "PingFang SC",sans-serif';let tw=g.measureText(value).width+14;
   x=clamp(x,tw/2+3,w-tw/2-3);
   g.fillStyle=col;g.beginPath();g.roundRect(x-tw/2,y-10,tw,20,5);g.fill();label(g,value,x,y,'#fff',size,'center',true)
 };
 let pick=target=>{let power=Math.pow(10,Math.floor(Math.log10(target)));return [1,2,5,10].find(x=>x*power>=target-1e-10)*power};
 let step=C.span>=1.2&&C.span<=4.6?.1:pick(43/m);
 if(step*m<19)step=pick(36/m);if(C.span<4.3&&C.span>1.15)step=.1;
 const tiny=step/10*m>=2.3?step/10:step/2,ratio=Math.round(step/tiny);
 const units=val=>Math.abs(val)>=1?Number(val.toFixed(3))+' m':Number((val*100).toFixed(2))+' cm';
 $('ticks').textContent='主格 '+units(step);
 $('mode').textContent=(C.perspective?'透视':'正交')+' · '+viewLabel[view];
 $('camera').textContent=C.perspective?'透视':'正交';
 $('axis').textContent=flat?'Y ↑　cm':plan?'Z ↕　m':'Y ↑　3D';
 $('mag').textContent=Math.round(C.fit/C.span*100)+'%';
 if(gridSwitch.checked){
   if(flat||plan){
     let interval=tiny*m;
     for(let axis=0;axis<2;axis++){
      let start=axis?baseY:ground[0],limit=axis?h:w;
      for(let i=Math.floor(-start/interval);start+i*interval<limit;i++){
        let pos=Math.round(start+i*interval)+.5;
        let major=i%ratio===0,middle=!major&&i%(ratio/2)===0;
        let color=major?'#5f777d45':middle?'#78928c28':'#6f878d12';
        if(!axis)pattern(c,pos,0,pos,h,color);
        else{
          pattern(c,0,pos,w,pos,color);
          if(major&&pos>53&&pos<h-15){
            let tx=Number((-i*tiny*(plan?1:100)).toFixed(3));
            if(plan||tx>=0){
             pattern(c,0,pos,10,pos,'#6b8889');pattern(c,w-10,pos,w,pos,'#6b8889');
             label(c,String(tx),16,pos-7,'#526b70',10,'left');if(w>600)label(c,String(tx),w-16,pos-7,'#526b70',10,'right')
            }
          }
        }
      }
     }
     if(flat)pattern(c,0,baseY,w,baseY,'#253f42',1.8)
   }else{
     const d=pick(C.span/15);
     const line3=(a,b)=>{
      const p=project(a,C),q=project(b,C);if(p[2]<.08||q[2]<.08)return;
      pattern(c,p[0],p[1],q[0],q[1],'#66858438',1)
     };
     let x=Math.round(C.center[0]/d)*d,z=Math.round(C.center[2]/d)*d;
     for(let k=-34;k<=34;k++){
       line3([x+k*d,0,z-34*d],[x+k*d,0,z+34*d]);line3([x-34*d,0,z+k*d],[x+34*d,0,z+k*d])
     }
   }
   let one=m;
   if(one<Math.min(w*.5,470)){
    const a=w-one-28,b=h-17;
    pattern(ctx,a,b,a+one,b,'#315b5c',2);
    for(let k=0;k<=2;k++)pattern(ctx,a+one*k/2,b-5,a+one*k/2,b+3,'#315b5c',1.4);
    label(ctx,'1 m',a+one/2,b-12,'#21494b',11)
   }else{
    const length=step*m;pattern(ctx,w-length-30,h-17,w-30,h-17,'#315b5c',2);
    label(ctx,units(step),w-length/2-30,h-28,'#29494b',11)
   }
 }
 const selected=rows.find(r=>r.id===active);
 let collisions=[];
 for(let r of rows){
   const pts=allCorners(r).map(v=>project(v,C));
   const q=project(r.pos,C);if(q[2]<=0)continue;
   const left=Math.min(...pts.map(p=>p[0])),right=Math.max(...pts.map(p=>p[0])),lo=Math.max(...pts.map(p=>p[1])),hi=Math.min(...pts.map(p=>p[1]));
   if(left>w||right<0||lo<0||hi>h)continue;
   hit.push({r,left,right,lo,hi,z:q[2]});
   const on=r===selected,mid=(left+right)*.5,bw=right-left;
   const scaleFoot=Math.max(5,bw*(r.kind==='npc'?.2:.46));
   if(!plan&&q[1]<h+40&&q[1]>-40){
    c.save();c.translate(q[0],q[1]);c.scale(scaleFoot,Math.max(3,scaleFoot*(.065+.22*Math.abs(Math.sin(C.el)))));
    let soft=c.createRadialGradient(0,0,.01,0,0,1);soft.addColorStop(0,'#132b3361');soft.addColorStop(1,'#2c424300');c.fillStyle=soft;c.fillRect(-1,-1,2,2);c.restore()
   }
   if(!labels.checked||walk?.id===r.id)continue;
   if(flat&&(bw>43||on)){
     const y=baseY-r.heightMm*m*.001,y2=baseY-top(r)*m*.001;
     const extremity=r.kind==='npc'?bw*.5+8:Math.max(16,Math.min(bw*.47,w*.19));
     const accent=on?'#006760':'#347c76bd',amber=on?'#af5a1a':'#aa6228cd';
     if(y>25&&y<h-8){
      pattern(ctx,mid-extremity,y,mid+extremity,y,accent,on?1.8:1.2,[5,3]);
      if(on&&bw>60){pattern(ctx,mid-extremity,y,mid-extremity,baseY,accent,1.25);pattern(ctx,mid-extremity-5,y,mid-extremity+6,y,accent,2)}
     }
     if(top(r)>r.heightMm+1&&y2>10&&y2<h)pattern(ctx,mid-extremity*.62,y2,mid+extremity*.62,y2,amber,on?1.9:1.25);
     if(on&&bw>80&&!(r.kind==="npc"&&bw<215)){
       if(y>25&&y<h-14)tag(ctx,(isGiantRow(r)||r.kind==='wildlife'?'肩高 ':'身高 ')+unit(r.heightMm),mid-extremity+9,y-2,'#086f68');
       if(top(r)>r.heightMm+1&&y2>26&&y2<h-10)tag(ctx,(body.checked&&r.bodyTopMm?'兽身':topName(r))+' '+unit(top(r)),mid+Math.min(bw*.25,68),y2-15,'#9e5420')
     }
     if(on&&r.kind==='npc'&&anatomy.checked){
      if(r.headMm&&r.heightMm){let x=mid+.11*m,z=y+r.headMm*.001*m;pattern(ctx,x,y,x,z,'#5955a0',2);tag(ctx,'头长 '+unit(r.headMm),x+35,z+9,'#54538a')}
      if(r.wristMm&&r.tipMm){
        const p=projectRow(r,mul(r.wristMm,.001)),t=projectRow(r,mul(r.tipMm,.001));
        pattern(ctx,p[0],p[1],t[0],t[1],'#5955a0',3);tag(ctx,'手长 '+unit(r.handMm),t[0],t[1]+24,'#54538a')
      }
     }
   }
   if(mid<0||mid>w||hi>h-40)continue;
   let py=lo+19;
   if(py>h-14||py<28)continue;
   if(bw<42&&!on)continue;
   if(collisions.some(v=>Math.abs(v-mid)<55)&&!on)continue;
   collisions.push(mid);
   if(on)tag(ctx,r.name,mid,py,'#193f40',12);else label(ctx,r.name,mid,py,'#2d4948',12,'center',true);
   if(py<h-46&&bw>52)label(ctx,unit(r.heightMm),mid,py+19,'#516a6d',11)
 }
}

let version=0,task=0;
let requestMap=new Map();
const fullFor=r=>portrait?.id()===r.id||clothPreview?.active()===r.id||!r.previewGlb||rows.length===1||(active===r.id&&r.topMm*.001*C.h/C.span>215);
let loadLater=0;
function loadVisible(){
 if(!studio)return;
 const round=version;
 clearTimeout(loadLater);
 loadLater=setTimeout(()=>{
  if(round!==version)return;
  for(const r of rows){
   materialFor(r);
   const key=walk?.id===r.id?r.rigGlb:fullFor(r)?r.glb:r.previewGlb;
   const file=r.folder+'/'+key;
   if(studio.data.get(r.id)?.version===file){
     // Discard any different in-flight geometry after a quick reset.
     requestMap.delete(r.id);continue;
   }
   if(requestMap.get(r.id)?.file===file)continue;
   const seq=++task;requestMap.set(r.id,{file,seq});
   loading();
   fetch(file+'?rev='+round,{cache:'no-store'}).then(res=>{
    if(!res.ok)throw Error(file+' '+res.status);
    return res.arrayBuffer()
   }).then(bytes=>{
    if(round!==version||requestMap.get(r.id)?.seq!==seq)return;
    studio.upload(r.id,bytes,file,r);materialFor(r);
    invalidate()
   }).catch(e=>{
    if(round!==version||requestMap.get(r.id)?.seq!==seq)return;
    if(key===r.rigGlb){measuring();tip('步态文件不可用，已恢复量体。'+e.message,0)}
    else if(key!==r.glb){delete r.previewGlb;loadVisible()}
    else{bad.push(r.name);tip(r.name+' 载入失败。'+e.message,0);console.error(e)}
   }).finally(()=>{
    if(requestMap.get(r.id)?.seq===seq)requestMap.delete(r.id);
    loading();
   })
  }
  loading();
 },45)
}
function loading(){
 const count=rows.filter(r=>studio.data.has(r.id)).length;
 const outstanding=rows.some(r=>requestMap.has(r.id));
 $('loading').textContent=count<rows.length?'载入中　'+count+' / '+rows.length:'正在细化选中模型';
 $('loading').hidden=!outstanding;
}
function invalidate(){
 if(dirty)return;dirty=true;
 const refresh=()=>{
  if(!dirty)return;dirty=false;axes();
  studio.hairTrial=portrait?.liveRuler?.()||null;
  stepClock();drawMarks();let shown=studio.draw(C,rows,{walk,hair:hair.checked,body:body.checked,bareOuter,colored:tinted(),lookFor:portrait?.appearanceOf,portrait:portrait?.visible()?portrait:null});
  const details=rows.map(r=>studio.data.get(r.id)).filter(Boolean);
  let worst=Math.max(0,...details.map(k=>k.deviation));
  $('quality').textContent=details.length===rows.length?'✓ 对齐偏差 '+worst.toFixed(2)+' mm　/　限值 5 mm':'核对模型 '+details.length+' / '+rows.length;
  const animated=walk&&studio.data.get(walk.id)?.gait;
  if(animated)$('quality').textContent='✓ 量体已校验　·　'+animated.joints+' 个关节及衣片支点　·　'+animated.period.toFixed(2)+' 秒 / 步态周期';
  if(animated&&!walk.paused&&!document.hidden)invalidate();
  let fine=rows.filter(r=>studio.data.get(r.id)?.version===r.folder+'/'+r.glb||studio.data.get(r.id)?.gait).length;
  $('source').textContent='同一地面　·　'+(shown/1e4).toFixed(1)+' 万面　·　精模 '+fine+'/'+rows.length;
 };
 requestAnimationFrame(refresh);
 if(document.visibilityState!=="visible")setTimeout(refresh,75);
}
function resize(){
 C.w=Math.max(stage.clientWidth,1);C.h=Math.max(stage.clientHeight,1);dpr=Math.min(2.5,Math.max(1.5,devicePixelRatio));
 for(const k of ['mesh','ink','grid']){
  let c=$(k);c.width=Math.round(C.w*dpr);c.height=Math.round(C.h*dpr);
  if(k!=='mesh')c.getContext('2d').setTransform(dpr,0,0,dpr,0,0);
 }
 studio.resize($('mesh').width,$('mesh').height);axes();invalidate()
}
function rebuild(recover=false){
 walk=null;
 portrait?.close();
 clothPreview?.reset();
 const run=++version;dyes.clear();
 const was=recover?state():null;bad=[];requestMap=new Map();
 $('loading').hidden=false;
 return Promise.all(['residents','wildlife','giants','actors'].map(async folder=>{
  try{
    const response=await fetch(folder+'/index.json?t='+Date.now(),{cache:'no-store'});
    if(!response.ok)throw Error(folder);
    const json=await response.json();if(json.units!=='m'||json.version!==1)throw Error(folder+' 单位或版本不符');
    return json.items.map(r=>{
     if(!r.boundsMm||Math.abs(r.boundsMm.min[1])>.6||Math.abs(r.boundsMm.max[1]-r.topMm)>1.1||!r.glb.endsWith('.glb'))throw Error(r.name+' 标尺需校验');
     return {...r,folder}
    })
  }catch(err){bad.push(folder);console.error(err);return []}
 })).then(data=>{
   if(run!==version)return;
   for(const key of [...studio.data.keys()])studio.remove(key);
   catalog=data.flat().sort((a,b)=>a.heightMm-b.heightMm);if(!catalog.length)throw Error('没有找到可用模型');
   for(const kind of ['hero','monster']){
     document.querySelector('#group [data-value="'+kind+'"]').hidden=!catalog.some(r=>r.kind===kind);
   }
   const giants=catalog.some(r=>r.kind==='giant');
   const giantTab=document.querySelector('#group [data-value="giant"]');
   giantTab.hidden=!giants;
   giantTab.style.display=giants?'':'none';
   active=giants?'G01':catalog[0].id;makeList();
   if(bad.length)tip('尚未载入 '+bad.join('、'),0);
   if(!was&&!pendingURL){
     const params=new URLSearchParams(location.search);
     const target=params.get('id');if(catalog.some(r=>r.id===target))active=target;
     const g=params.get('group'),v=params.get('view');
     const ids=(params.get('compare')||'').split(',').filter(id=>catalog.some(r=>r.id===id));
     if(ids.length)selection=new Set(ids);
     arrange(ids.length?'custom':Object.hasOwn(kindLabel,g)&&catalog.some(r=>r.kind===g)?g:'all',['front','rear','top','side','iso'].includes(v)?v:'front');
     if(params.get('wear')==='base')changeWear(false,false);
     if(params.get('focus')==='1')fit(true);
   }
   else{
    let prior=was||pendingURL;pendingURL=null;selection=new Set(prior.show);bareOuter=new Set(prior.unclothed||[]);
    active=prior.active;surface=prior.surface==='material'?'material':'clay';
    [hair,labels,gridSwitch,body,anatomy].forEach((e,i)=>{e.checked=prior.flags[i]});
    const intended=('free'===prior.view?(prior.yawModel>1.7?'rear':prior.yawModel>.3?'side':'front'):prior.view);
    arrange(prior.group,intended);
    if(!was){Object.assign(C,prior.camera);view=prior.view;axes();updateList();invalidate()}
   }
 })
}
function free(){view='free';for(let el of $('views').querySelectorAll('button'))el.classList.remove('on')}
function pan(x,y){
 C.center=vadd(C.center,vadd(mul(C.right,-x*C.span/C.h),mul(C.up,y*C.span/C.h)));invalidate()
}
function zoom(scale,x=C.w*.5,y=C.h*.5){
 const old=C.span;C.span=clamp(old*scale,.025,500);
 const shift=(old-C.span)/C.h;
 C.center=vadd(C.center,vadd(mul(C.right,(x-C.w*.5)*shift),mul(C.up,(C.h*.5-y)*shift)));
 invalidate();loadVisible()
}
function photograph(){
 let output=document.createElement('canvas');output.width=$('mesh').width;output.height=$('mesh').height;
 const cv=output.getContext('2d');for(let name of ['grid','mesh','ink'])cv.drawImage($(name),0,0);
 cv.save();cv.scale(dpr,dpr);cv.font='600 13px "PingFang SC",sans-serif';cv.fillStyle='#294743';cv.fillText('木鸟领域   /   尺度 GM      '+$('mode').textContent+'　  '+$('ticks').textContent,18,22);cv.restore();
 output.toBlob(blob=>{const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='尺度对照-'+rows.map(r=>r.id).join('-')+'.png';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),12000)})
}
const pointers=new Map(),heldButtons=new Map(),keys=new Set();let moved=0,lastTime=0,loop=null;
function pick(e){
 const rect=stage.getBoundingClientRect(),x=e.clientX-rect.left,y=e.clientY-rect.top;
 const nearest=hit.filter(q=>q.left-5<x&&q.right+5>x&&q.lo+36>y&&q.hi-12<y).sort((a,b)=>a.z-b.z)[0];
 if(nearest)select(nearest.r.id);return !!nearest
}
function tween(t){
 if(!keys.size){loop=null;lastTime=0;return}
 const d=Math.min(.06,(t-(lastTime||t))/1000);lastTime=t;
 const move=C.span*.58*(keys.has('shift')?2.85:1)*d;
 let a=Number(keys.has('d'))-Number(keys.has('a')),b=Number(keys.has('e'))-Number(keys.has('q')),v=Number(keys.has('w'))-Number(keys.has('s'));
 if(a||b||v){
  C.center=vadd(C.center,vadd(mul(C.right,move*a),[0,move*b,0]));
  if(v){if(C.perspective)C.center=vadd(C.center,mul(C.back,-move*v));else zoom(Math.exp(-v*d*1.34))}
  invalidate()
 }
 loop=requestAnimationFrame(tween);
}
function attach(){
 $('walk').onclick=()=>{
   const subject=rows.length===1&&rows[0];
   if(!subject?.rigGlb)return;
   if(walk){stepClock();walk.paused=!walk.paused;walk.last=0}
   else walk={id:subject.id,time:0,paused:false,last:0};
   updateList();loadVisible();invalidate();
 };
 $('measure').onclick=measuring;
 document.addEventListener('visibilitychange',()=>{if(walk){walk.last=0;invalidate()}});
 // Use click on the outfit inputs so a mixed group can be normalised by
 // clicking the current value. Native radios also dispatch clicks on arrow keys.
 for(const input of $('wardrobe').querySelectorAll('input'))input.onclick=event=>{
   changeWear(input.value==='full',portrait?.visible()||event.shiftKey&&!!currentResident());
 };
 for(const radio of $('makeup').querySelectorAll('input')){
   radio.onclick=event=>{
     if(!portrait)return;
     const single=portrait.visible()||(event.shiftKey&&!!currentResident());
     const ids=rows.filter(r=>r.kind==='npc'&&(!single||r.id===active)).map(r=>r.id);
     portrait.setMakeup(ids,radio.value==='on');
     if(!tinted())chooseLook('material');else {syncModes();invalidate()}
   };
 }
 $('preview').onchange=e=>chooseLook(e.target.value);
 for(const el of $('views').querySelectorAll('button'))el.onclick=()=>arrange(group,el.dataset.value);
 for(const el of $('group').querySelectorAll('button'))el.onclick=()=>{
  if(el.dataset.value==='custom'&&!selection.size)selection=new Set(rows.map(r=>r.id));
  arrange(el.dataset.value,'front')
 };
 $('toggle').onclick=()=>{if(rows.length===1)arrange('all','front');else {selection=new Set([active]);arrange('custom','front')}};
 $('camera').onclick=()=>{C.perspective=!C.perspective;axes();invalidate()};
 $('focus').onclick=()=>fit(true);
 $('read').onclick=()=>rebuild(true).catch(e=>tip(e.message,0));
 $('reset').onclick=()=>{walk=null;clothPreview?.reset();if(portrait?.visible())portrait.setView('iso');else arrange(group,'front')};
 $('help').onclick=()=>$('guide').showModal();
 $('plus').onclick=()=>zoom(.76);$('minus').onclick=()=>zoom(1.32);$('save').onclick=photograph;
 $('share').onclick=async()=>{
    let url=location.origin+location.pathname+'#'+encodeURIComponent(JSON.stringify(state()));
    history.replaceState(null,'',url);
    try{await navigator.clipboard.writeText(url);tip('已复制本机视角链接')}catch{tip('镜头已写入地址栏，复制地址即可分享本机视角')}
 };
 for(let control of [hair,labels,gridSwitch,body,anatomy])control.onchange=()=>{
    if(control===hair&&portrait?.visible())portrait.hair(hair.checked);
   if(control===anatomy&&anatomy.checked){labels.checked=true;if(!rows.some(v=>v.id===active&&v.kind==='npc')){active='A02';if(!rows.some(v=>v.id===active))arrange('npc','front');updateList()}fit(true)}
    invalidate()
 };
 stage.oncontextmenu=e=>e.preventDefault();
 stage.addEventListener('pointerdown',e=>{
   stage.focus({preventScroll:true});stage.setPointerCapture(e.pointerId);heldButtons.set(e.pointerId,e.button);pointers.set(e.pointerId,[e.clientX,e.clientY]);
   moved=pointers.size>1?50:0
 });
 stage.addEventListener('pointermove',e=>{
    if(!pointers.has(e.pointerId))return;
    const old=pointers.get(e.pointerId),newer=[e.clientX,e.clientY];pointers.set(e.pointerId,newer);
    let dx=newer[0]-old[0],dy=newer[1]-old[1];moved+=Math.abs(dx)+Math.abs(dy);
    if(pointers.size===2){
      let other=[...pointers.entries()].find(p=>p[0]!==e.pointerId)[1];
      let dist=q=>Math.hypot(q[0]-other[0],q[1]-other[1]);
      if(dist(newer)>2&&dist(old)>2)zoom(dist(old)/dist(newer));pan(dx*.5,dy*.5);return
    }
    if(e.shiftKey||e.buttons===2||e.buttons===4||(!e.buttons&&[1,2].includes(heldButtons.get(e.pointerId)))){pan(dx,dy);return}
    if(moved>2){C.yaw+=dx*.009;C.el=clamp(C.el+dy*.007,-1.558,1.569);free();invalidate()}
 });
 stage.addEventListener('pointerup',e=>{if(moved<4&&e.button===0)pick(e);pointers.delete(e.pointerId);heldButtons.delete(e.pointerId)});
 for(let type of ['pointercancel','lostpointercapture'])stage.addEventListener(type,e=>{pointers.delete(e.pointerId);heldButtons.delete(e.pointerId)});
 stage.ondblclick=e=>{if(pick(e))fit(true)};
 stage.addEventListener('wheel',e=>{e.preventDefault();let b=stage.getBoundingClientRect();zoom(Math.exp(clamp(e.deltaY*(e.deltaMode? .04:e.ctrlKey?.009:.0017),-.35,.35)),e.clientX-b.left,e.clientY-b.top)},{passive:false});
 window.addEventListener('keydown',e=>{
   if(e.metaKey||e.altKey||e.ctrlKey||document.querySelector('dialog[open]'))return;
   let k=e.key.toLowerCase();if(k==='escape'&&portrait?.visible()){portrait.close();return}if(k==='0'&&portrait?.visible()){portrait.setView('iso');return}if(k==='0'||k==='escape'){walk=null;clothPreview?.reset()}if(k==='0')arrange(group,'front');if(k==='f')fit(true);if(k==='p')$('camera').click();
   if(k==='escape')arrange(group,'front');if(k==='?')$('guide').showModal();
   if(['shift','a','s','d','w','q','e'].includes(k)){keys.add(k);if(!loop)loop=requestAnimationFrame(tween)}
 });
 window.addEventListener('keyup',e=>keys.delete(e.key.toLowerCase()));
 window.addEventListener('blur',()=>{pointers.clear();heldButtons.clear();keys.clear()});
 new ResizeObserver(()=>{if(C.w===stage.clientWidth&&C.h===stage.clientHeight)return;resize();if(rows.length&&view!=='free'&&Math.abs(C.span-C.fit)<1.e-6)fit(false)}).observe(stage)
}
try{
 if(location.hash)try{let v=JSON.parse(decodeURIComponent(location.hash.slice(1)));if(Array.isArray(v.show)&&v.camera&&Array.isArray(v.flags))pendingURL=v}catch{}
 studio=new Studio($('mesh'));resize();attach();
 const loaded=rebuild().catch(e=>tip(e.message,0));
 const saved={};
 Promise.all([loaded,import('./portrait.js')]).then(([,module])=>{
   portrait=module.installPortrait({
     refreshModes:syncModes,rows:()=>rows,studio:()=>studio,selected:()=>active,colored:tinted,previewMaterial:()=>{if(!tinted())chooseLook('material')},load:loadVisible,camera:C,invalidate,resize,warn:tip,
     closeCloth:()=>{clothPreview?.reset();saved.group=group;saved.view=view;saved.active=active;saved.camera={...C,center:[...C.center]};saved.tips=$('tips').textContent},
     pick:id=>{active=id;if(!rows.some(r=>r.id===id))arrange('npc','front',false);updateList();
       $('tips').textContent='拖动环视　·　滚轮缩放　·　0 回到人像机位　·　Esc 返回尺度'},
     setView:mode=>{view=mode;axes();for(const item of $('views').querySelectorAll('button'))item.classList.toggle('on',item.dataset.value===mode)},
     restore:()=>{active=saved.active;arrange(saved.group,saved.view,false);Object.assign(C,saved.camera);axes();$('tips').textContent=saved.tips;updateList();loadVisible();rows.forEach(materialFor);invalidate()}
   });
   syncModes();
   const params=new URLSearchParams(location.search);
   if(params.get('portrait')==='1'&&params.get('cloth')!=='1'&&params.get('look')!=='cloth')portrait.open(params.get('id')||'A01');
 }).catch(e=>{tip('工作台未载入 · '+e.message,0);console.error(e)});
 Promise.all([loaded,import('./cloth.js')]).then(([,module])=>{
    const current=()=>{const row=rows.find(r=>r.id===active);return row&&{...row,dressed:!!row.outfitName&&!bareOuter.has(row.id)}};
    clothPreview=module.fitting({current,focus:()=>{resize();fit(true)},studio:()=>studio,
        invalidate,onState:syncSurface,stopRequest:()=>{if(studio)loadVisible()}});
    syncModes();
    if(initial.get('cloth')==='1'||initial.get('look')==='cloth')chooseLook('cloth');
 }).catch(e=>console.warn('布料仿真未载入',e.message));
 $('mesh').addEventListener('webglcontextlost',e=>{e.preventDefault();tip('显存已释放，正在恢复…',0)});
 $('mesh').addEventListener('webglcontextrestored',()=>{studio=new Studio($('mesh'));resize();rebuild(true)});
}catch(e){tip(e.message,0);$('loading').hidden=true;console.error(e)}
