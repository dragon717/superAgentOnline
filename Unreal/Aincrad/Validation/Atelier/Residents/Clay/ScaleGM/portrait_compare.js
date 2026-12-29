// One-variable comparison. Both sides are views of one resident, one pose,
// one camera and one simulation time. Only the selected channel is overridden.
const experiments=[
  ['length',30,80,125],['stiffness',35,20,90],['volume',32,20,85],
  ['root',31,20,85],['flare',33,20,85],['hold',34,20,90],
  ['damping',36,15,85],['gravity',37,30,130],['wind',38,0,80]
];
function compareLocks({d,string,el,btn,parent,params,onChange,onSwitch}){
 const root=el('section',parent,null,'abCompare');
 root.id='hairAB';root.setAttribute('aria-label','单项毛发对照');
 const toggle=btn(root,'A/B 发束对照',()=>onSwitch(!pair));
 toggle.id='abToggle';toggle.setAttribute('aria-controls','abTools');
 const tools=el('div',root);tools.id='abTools';
 const top=el('div',tools,null,'abTop');
 const pick=el('select',top);pick.setAttribute('aria-label','对照参数');pick.id='abField';
 for(const [id,key] of experiments)el('option',pick,string(d.channelName(key))).value=id;
 const swap=btn(top,'⇄  互换',()=>{pair.values.reverse();sync();onChange()});swap.id='abSwap';
 const knobs=['A','B'].map((name,i)=>{
   const row=el('label',tools,null,'abSample ab'+name);
   el('b',row,name);
   const range=el('input',row);range.type='range';range.id='ab'+name;range.step=1;
   const output=el('output',row);
   range.oninput=()=>{
     if(!pair)return;
     pair.values[i]=Number(range.value);output.value=range.value+'%';
     onChange();
   };
   return {range,output};
 });
 const options=el('div',tools,null,'abKeep');
 for(const i of [0,1])btn(options,'采用 '+(i?'B':'A'),()=>onSwitch(false,i));
 const help=el('details',tools,null,'abAbout');
 el('summary',help,'读数怎么算');
 const explain=el('div',help);
 let pair=null,requested=params.get('ab');
 const initial=experiments.find(x=>x[0]===requested);
 const label=()=>pair?string(d.channelName(pair.key)):'';
 const meter=el('output',root,null,'abAccessible');meter.id='abReadout';meter.setAttribute('aria-live','off');
 function sync(){
   tools.hidden=!pair;toggle.setAttribute('aria-pressed',String(!!pair));
   toggle.textContent=pair?'退出 A/B 对照':'A/B 发束对照';
   if(!pair)return;
   pick.value=pair.id;
   knobs.forEach(({range,output},i)=>{
     range.min=d.spec(pair.key,0);range.max=d.spec(pair.key,1);range.value=pair.values[i];
     range.setAttribute('aria-label',(i?'B ':'A ')+label());output.value=range.value+'%';
   });
 }
 function setTest(id,fromURL=false){
   const [slug,key,lo,hi]=experiments.find(x=>x[0]===id)||experiments[0];
   const get=(field,fallback)=>{
     const raw=params.get(field);
     return fromURL&&raw!==null&&/^\d{1,3}$/.test(raw)?Math.min(d.spec(key,1),Math.max(d.spec(key,0),Number(raw))):fallback;
   };
   pair={id:slug,key,values:[get('a',lo),get('b',hi)]};sync();
 }
 pick.onchange=()=>{setTest(pick.value);onChange(true)};
 function refresh(count){
   explain.textContent='两边只改变选中的一项。弧长取 '+count+' 条主发束的九点折线平均值，偏移取发梢与本侧无风平衡点的平均距离。排除刘海、扎口和发带。采用后才写入所选值。';
 }
 function layout(w,h){
   const across=w/h>1.05;
   const width=across?Math.floor(w/2):w,height=across?h:Math.floor(h/2);
   return [0,1].map(i=>({x:across&&i?w-width:0,y:!across&&i?h-height:0,w:width,h:height}));
 }
 function draw(ctx,w,h){
   const rects=layout(w,h);
   meter.value=['A','B'].map((l,i)=>l+' '+label()+pair.values[i]+'%，弧长 '+(d.trialMetric(i,0)/10).toFixed(1)+' 厘米，发梢偏移 '+d.trialMetric(i,1).toFixed(1)+' 毫米').join('。');
   ctx.save();
   ctx.lineWidth=1;ctx.strokeStyle='rgba(222,243,234,.6)';
   ctx.beginPath();
   if(rects[1].x){ctx.moveTo(w/2,0);ctx.lineTo(w/2,h)}
   else {ctx.moveTo(0,h/2);ctx.lineTo(w,h/2)}
   ctx.stroke();
   for(let i=0;i<2;i++){
     const r=rects[i],tight=r.w<390||r.h<310;
     const pad=r.w<234?8:tight?12:20;
     const color=i?'#a1edd5':'#ffda9d';
     const top=ctx.createLinearGradient(0,r.y,0,r.y+(tight?48:78));
     top.addColorStop(0,'rgba(12,30,32,.68)');top.addColorStop(1,'rgba(12,30,32,0)');
     ctx.fillStyle=top;ctx.fillRect(r.x,r.y,r.w,tight?48:78);
     const low=ctx.createLinearGradient(0,r.y+r.h-50,0,r.y+r.h);
     low.addColorStop(0,'rgba(11,27,30,0)');low.addColorStop(1,'rgba(11,27,30,.79)');
     ctx.fillStyle=low;ctx.fillRect(r.x,r.y+r.h-50,r.w,50);
     const baseline=r.y+(tight?24:33);
     ctx.textAlign='left';ctx.fillStyle=color;
     ctx.font='700 '+(tight?16:21)+'px Menlo,monospace';ctx.fillText(i?'B':'A',r.x+pad,baseline);
     ctx.font='600 '+(tight?12:15)+'px "PingFang SC",sans-serif';ctx.fillStyle='#f4f6ef';
     ctx.fillText(label()+'  '+pair.values[i]+'%',r.x+pad+(tight?22:28),baseline-1);
     const bottom=r.y+r.h-(tight?10:17);
     ctx.font='500 '+(tight?11:14)+'px "PingFang SC",sans-serif';
     ctx.fillText((r.w<280?'弧长 ':'主束弧长  ')+(d.trialMetric(i,0)*.1).toFixed(1)+' cm',r.x+pad,bottom);
     ctx.textAlign='right';ctx.fillStyle=color;
     ctx.fillText((r.w<280?'偏移 ':'发梢偏移  ')+d.trialMetric(i,1).toFixed(1)+' mm',r.x+r.w-pad,bottom);
   }
   ctx.restore();
 }
 sync();
 return {
   get pair(){return pair},get requested(){return !!initial||requested==='1'},
   enable(fromURL=false){setTest(fromURL&&initial?initial[0]:pick.value,fromURL)},
   disable(){pair=null;sync()},refresh,draw,layout
 };
}
