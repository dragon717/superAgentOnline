import {freshLook,appearanceControls} from './appearance.js';
import {Stage} from './studio.js';
import {inputs,defaults,valuesOf,sectionOf} from './adjuster.js';
import {Movement} from './movement.js';
import {demo,duration as trialLength} from './dynamics.js';
const $=id=>document.getElementById(id);
const canvas=$('picture'),ctx=canvas.getContext('2d',{alpha:false}),glass=document.createElement('canvas');
const params=new URLSearchParams(location.search),film=params.has('film');
document.body.classList.toggle('film',film);
const stage=new Stage(glass),W=1920,H=1080,top=82,lower=91,sh=H-top-lower;
const key='#08675e',ink='#193735';

let cast=[],step=0,angle=0,elevation=.026,zoom=1,seq=0,playback=0,scheduled=0;
const defaultSeed='9968540799781137457';
let portrait=false,seed=defaultSeed;
let custom=null,pending=null,loaded=false,extra=0;
let draggingForm=false,previewRequest=0;
const defaultWind=1.85;
let windSpeed=defaultWind,windFrame=0,autoWind=false,playingWind=false,inspection=null;
const inspect=$('inspectFit');
function previewDelta(){
 const old=custom?.proportions||defaults();
 return [values['ear-scale']/old['ear-scale']-1,values['ear-out']/old['ear-out']-1,values['brow-peak']-old['brow-peak']]
}
const plain=freshLook(),natural={...freshLook(),on:true};
let look={...natural};
const cosmetics=appearanceControls($('appearance'),(_,changed,channel)=>{
 if(!loaded)return;
 stop();
 if(channel==='body'){
   portrait=false;zoom=1;extra=0;
   if(step!==0){step=0;$('hair').checked=false;$('clay').checked=true;return rebuild()}
   refreshPanel();render();return;
 }
 $('clay').checked=false;
 if(!portrait||step===2){
   portrait=true;zoom=1;extra=0;if(step===2)step=1;
   refreshPanel();render();rebuild();return
 }
 refreshPanel();render()
});
cosmetics.select(look);
const values=defaults();
if(!film&&params.get('preset')==='study')Object.assign(values,demo);
let lab=null,experiment=false,manual=false,focusDetail='';
const supports=[.05,.24,.88];
function setManual(value){
 manual=value;$('push').setAttribute('aria-pressed',String(value));
}
function setTrialBusy(busy){
 for(const b of document.querySelectorAll('.transport button,.transport input,#eyeChoice button,#quick button'))b.disabled=busy
}
$('eyeChoice').onclick=e=>{
 if(!lab?.model||e.target.dataset.eye==null)return;
 lab.eye=Number(e.target.dataset.eye);lab.model.eye=lab.eye;
 for(const k of $('eyeChoice').children)k.setAttribute('aria-pressed',String(+k.dataset.eye===lab.eye));
 render()
};
$('quick').onclick=e=>{
 if(!lab?.model||e.target.dataset.index==null)return;
 values.support=supports[Number(e.target.dataset.index)];
 refreshPanel();runTest()
};
const trialFilm=film&&params.has('test'),reviewFilm=film&&params.has('review');
const intro=15.6,replay=3.6;
function reviewFrame(t){
  const common={movie:true,phase:0,pitch:.012};
  if(t<5.8){
    const angle=t<3.4?90*ease((t-.61)/2.54):90+90*ease((t-3.4)/1.98);
    render({...common,yaw:angle})
  }else if(t<8){
    render({...common,yaw:52*ease((t-6.15)/1.85),pitch:0,face:'无发上色',colored:true})
  }else if(t<10.8){
    render({...common,yaw:64+39*ease((t-8.12)/2.43),pitch:.015,face:'耳廓',colored:true})
  }else if(t<13.9){
    render({...common,yaw:18*(1-ease((t-11.09)/2.23)),pitch:.001,face:'眉眼',colored:true})
  }else if(t<intro){
    render({...common,phase:1,yaw:14*ease((t-14.13)/1.42),face:'带发上色',cosmetic:true})
  }else if(t>=intro+replay+trialLength){
    // End with the actual registered clothing and both independent cloth rigs.
    const u=t-(intro+replay+trialLength);
    render({phase:2,yaw:53,pitch:.022,moment:clamp((u-.35)*30,0,120),movie:true,cosmetic:true});
  }else{
    let k=t-intro,slow=k>=5.45&&k<5.45+replay;
    let at=slow?2.05+(k-5.45)*.25:k<5.45?k:k-replay;
    lab.draw(at,demo,false,true,slow)
  }
}
function runTest(from=0){
 stop();setManual(false);lab.trace=null;
 const speed=$('quarter').getAttribute('aria-pressed')==='true'?.25:1;
 const start=performance.now()-1000*from/speed;
 const tick=now=>{
    if(!experiment)return;
    let t=Math.max(0,Math.min(trialLength,(now-start)*.001*speed));
    lab.draw(t,values,false,false,speed<1&&t>=1.73&&t<5.44);$('time').value=t;
    playback=t<trialLength?requestAnimationFrame(tick):0;
    if(!playback)$('trialPlay').textContent='重播'
 };
 $('trialPlay').textContent='暂停';playback=requestAnimationFrame(tick)
}
async function loadTest(playAfter=true){
 if(!lab)lab=new Movement(ctx,film);
 setTrialBusy(true);
 const rev=++seq;pending?.abort();clearTimeout(scheduled);stop();
 const signal=(pending=new AbortController()).signal;
 if($('export').disabled){$('status').textContent='请调整臂展和身高比例';return}
 $('status').textContent='正在绑定躯干与接触面…';
 try{
   if(!await lab.load(values,signal)||rev!==seq)return;
   $('status').textContent='';lab.model.eye=lab.eye||0;setTrialBusy(false);
   if(playAfter)runTest();else render();
 }catch(e){if(e.name!=='AbortError')$('status').textContent=e.message}
}
function testMode(on){
 experiment=on;
 document.body.classList.toggle('experiment',on);
 $('trial').setAttribute('aria-pressed',String(on));
 $('trial').textContent=on?'返回造型':'动态测试';
 $('dynamics').open=on;$('dynamics').parentElement.scrollTop=0;setManual(false);
 if(on){refreshPanel();return loadTest()}
 $('quarter').setAttribute('aria-pressed','false');return rebuild()
}
$('trial').onclick=()=>testMode(!experiment);
$('time').oninput=()=>{stop();setManual(false);$('trialPlay').textContent='重播';lab.time=+$('time').value;render()};
$('trialPlay').onclick=()=>{
 if(playback){stop();$('trialPlay').textContent='继续'}
 else runTest($('trialPlay').textContent==='继续'?lab.time:0)
};
$('quarter').onclick=()=>{
 const on=$('quarter').getAttribute('aria-pressed')!=='true';
 $('quarter').setAttribute('aria-pressed',String(on));
 runTest(on?1.75:0)
};
$('stress').onclick=()=>{lab.map=!lab.map;$('stress').setAttribute('aria-pressed',String(lab.map));render()};
$('push').onclick=()=>{stop();setManual(!manual);render()};
const clamp=(f,a=0,b=1)=>Math.max(a,Math.min(b,f)),rad=x=>x*Math.PI/180;
const ease=t=>{let u=clamp(t);return u*u*(3-2*u)};
const text=(value,x,y,size,color=ink,align='left',weight=500,mono=false)=>{
 ctx.textAlign=align;ctx.textBaseline='middle';ctx.fillStyle=color;
 ctx.font=weight+' '+size+'px '+(mono?'Menlo, monospace':'"PingFang SC", sans-serif');ctx.fillText(value,x,y);
};
function pill(x,y,w,h,r,c){ctx.fillStyle=c;ctx.beginPath();ctx.roundRect(x,y,w,h,r);ctx.fill()}
function line(x0,y0,x1,y1,c,w=1){ctx.beginPath();ctx.lineWidth=w;ctx.strokeStyle=c;ctx.moveTo(x0,y0);ctx.lineTo(x1,y1);ctx.stroke()}
const scenes=(i)=>i===0?0:1;
const getData=async(url,signal)=>{
 let r=await fetch(url,{signal});if(!r.ok)throw Error('未能生成该配方，检查身高与臂展的组合');
 return r.arrayBuffer()
};
async function loadFigure(full){
 const mode=full?'full':'base';
 const spec='wear='+mode+'&tier='+(film?'studio':'preview');
 const actor=stage.upload(await getData('/mesh?'+spec));
 if(full)actor.anim=stage.motion(await getData('/motion?'+spec));
 return actor
}
function label(x,name,sub,color){
 pill(x,27,7,29,3,color);text(name,x+21,42,30,ink,'left',600);
 text(sub,x+216,44,17,'#66817d','left',500,true);
}
function render({phase=step,yaw=angle,pitch=elevation,moment=phase===2?windFrame:0,movie=false,face='',colored=false,cosmetic=false}={}){
 if(!loaded)return;
 if(experiment&&lab?.model&&!movie){
   const lock=$('quarter').getAttribute('aria-pressed')==='true'&&!manual&&lab.time>=1.73&&lab.time<5.44;
   lab.draw(lab.time,values,manual,false,lock);return
 }
 const base=cast[scenes(phase)],pair=[movie?base:custom||base];
 const cw=W;
 let gray=movie?(phase===0&&!colored):$('clay').checked;
 let span=(movie?1.863:Math.max(1.863,(values['height-mm']+178)/1000))/ (movie?1:zoom);
 let focus=[0,0,movie?.838:Math.max(.837,values['height-mm']*.0005+.027)+extra];
 if(!movie&&portrait){
   face=$('hair').checked?'带发':'无发';
   if(gray)face+='灰模';else face+='上色';
   if(focusDetail)face=focusDetail;
 }
 if(face){
   span=(face==='衣领细节'?.239:face==='耳廓'?.107:face==='眉眼'?.126:face==='眼部'?.142:phase===1?.392:.286)/(movie?1:zoom);
   focus=face==='衣领细节'?[0,.094,1.341]:face==='耳廓'?[.066,-.003,1.5]:face==='眉眼'?[0,.084,1.527]:face==='眼部'?[0,.093,1.519]:phase===1?[.028,-.014,1.502]:[0,.015,1.517];
 }
 let fY=top+sh*.5+focus[2]*Math.cos(pitch)*sh/span;
 ctx.fillStyle='#f8faf8';ctx.fillRect(0,0,W,H);
 {
    const ox=0,mid=W/2;
    const backdrop=ctx.createRadialGradient(mid,top+.363*sh,20,mid,top+.419*sh,sh*.83);
    backdrop.addColorStop(0,'#fbfcfa');backdrop.addColorStop(.68,'#e9eeec');backdrop.addColorStop(1,'#dce4e1');
    ctx.fillStyle=backdrop;ctx.fillRect(ox,top,cw,sh);
    if(fY>=top&&fY<top+sh){
      const width=sh/span*100/1000;
      for(let z=0;z<=22;z++){
        let h=fY-z*width;
        if(h<top+10)break;
        let x=ox+19;
        line(x,h,x+(z%5?7:13),h,'#748b852f',1.5);
        if(!(z%5))text(String(z*10),x+18,h,14,'#647b7699','left',400,true);
      }
      line(ox,fY,cw+ox,fY,'#65807849');
      ctx.save();ctx.translate(mid,fY+1);ctx.scale(1,.094);
      const shadow=ctx.createRadialGradient(0,0,0,0,0,sh/span*.404);
      shadow.addColorStop(0,'#1a383553');shadow.addColorStop(1,'#21393100');
      ctx.fillStyle=shadow;ctx.fillRect(-cw*.5,-cw,cw,cw*2);ctx.restore();
    }
    label(ox+39,'程序化建模','AETHERFORGE',key);
    if(!movie&&step!==0&&!portrait&&$('seeSkirt').checked){
      text('披风下层',ox+443,43,21,'#855627','left',600)
    }
    if(face&&face!=='衣领细节'&&!gray){
       const on=movie?cosmetic:look.on;
       pill(ox+419,23,134,37,18,on?'#f2e2dd':'#e3ebe7');
       text(on?'清透裸妆':'素颜',ox+486,42,19,on?'#844a40':'#456560','center',600)
    }
    text('A02',cw-42,42,21,'#758782','right',500,true);
 }
 stage.draw(pair,{yaw:rad(yaw),elevation:pitch,span,focus,gray,moment,mood:movie?0:values.mood,
   preview:!movie&&draggingForm?previewDelta():null,underCape:!movie&&step!==0&&!portrait&&$('seeSkirt').checked,inspection:!movie&&step!==0&&!portrait&&inspect.checked?inspection:null,profile:movie?(cosmetic?natural:plain):look,pupil:movie?58:values['pupil-mm'],eyeLine:(movie?1623:values['height-mm'])*.001-.104,align:!!face});
 ctx.drawImage(glass,0,top,W,sh);
 line(0,top,W,top,'#cad5d1');line(0,H-lower,W,H-lower,'#becfca');
 const cy=H-lower/2;
 text('信使  A02',39,cy,26,ink,'left',600);
 text(face||'T-POSE',206,cy,face?22:18,'#5f7972','left',500,!face);
 if(movie){
 const index=reviewFilm&&phase!==2?(face==='耳廓'?1:face==='眉眼'?2:phase===1?3:0):face==='衣领细节'?2:face?1:phase===0?0:phase+1;
 pill(600,cy-29,720,58,29,'#e2ebe7');
 for(let i=0;i<4;i++){
    const center=690+180*i;
    if(i===index)pill(center-86,cy-25,172,50,25,key);
    text((reviewFilm&&phase!==2?['素体','耳廓','眉眼','带发妆面']:['素体','面部特写','完整着装','布料仿真'])[i],center,cy,22,i===index?'white':'#48625b','center',i===index?600:500);
 }
 }else{
   text('拖动旋转　·　滚轮缩放　·　⇧ 拖动平移',W/2,cy,19,'#617974','center')
 }
 if(phase===2){
    text((movie?defaultWind:windSpeed).toFixed(2)+' m/s  侧风',W-283,cy,20,'#5c746f','right');
    pill(W-257,cy-3,110,6,3,'#cfdbd7');
    let t=moment/30,gust=ease(t/.65)*(1-ease((t-2.85)/.82));
    if(gust>.015&&(movie||windSpeed>0))pill(W-257,cy-3,110*gust*(.76+.21*Math.sin(3.6*t)+.12*Math.sin(7.1*t)),6,3,key);
    text(t.toFixed(2)+' s',W-40,cy,20,ink,'right',500,true);
 }else text('正交  /  '+Math.round((yaw%360+360)%360)+'°',W-41,cy,21,'#46665f','right',500);
}
const duration=35.4;
function recordAt(t){
 if(reviewFilm)return reviewFrame(t);
 if(trialFilm){lab.draw(t,demo,false,true);return}
 if(t<5.1){
    render({phase:0,yaw:76*ease((t-.84)/3.77),pitch:.015,movie:true});
 }else if(t<7.3){
    render({phase:0,yaw:25*ease((t-5.28)/1.97),pitch:.003,face:'无发灰模',movie:true});
 }else if(t<13.4){
    render({phase:0,yaw:90*ease((t-8.39)/4.26),pitch:0,face:'无发上色',movie:true,colored:true});
 }else if(t<15.4){
    render({phase:0,yaw:90-18*ease((t-13.65)/1.54),pitch:0,face:'耳廓',movie:true,colored:true});
 }else if(t<17.8){
    render({phase:0,yaw:9*(1-ease((t-15.67)/1.8)),pitch:.002,face:'眼部',movie:true,colored:true});
 }else if(t<20.2){
    render({phase:0,yaw:0,pitch:0,face:'无发上色',movie:true,colored:true,cosmetic:t>=18.8});
 }else if(t<23.24){
    render({phase:1,yaw:47*ease((t-20.65)/2.33),pitch:.001,face:'带发上色',movie:true,cosmetic:true});
 }else if(t<25.24){
    render({phase:1,yaw:31*(1-ease((t-23.24)/1.77)),pitch:.078,face:'衣领细节',movie:true,cosmetic:true});
 }else if(t<30.36){
    render({phase:1,yaw:166*ease((t-26.04)/4.16),pitch:.033,movie:true,cosmetic:true});
 }else{
    render({phase:2,yaw:53,pitch:.022,moment:clamp((t-30.81)*30,0,120),movie:true,cosmetic:true});
 }
}
window.characterFrame=recordAt;
window.characterDuration=reviewFilm?intro+replay+trialLength+4.8:trialFilm?trialLength:duration;
function stop(){
 if(playback)cancelAnimationFrame(playback);playback=0;
 if(experiment)$('trialPlay').textContent='重播';
 if(playingWind){playingWind=false;windFrame=Math.round(windFrame);updateScrub()}
 $('run').textContent='播放演示'
}
function play(){
 if(!loaded)return;
 if(playback&&!playingWind){stop();render();rebuild();return}
 if(playingWind)stop();
 clearTimeout(scheduled);pending?.abort();seq++;$('status').textContent='';
 const start=performance.now();$('run').textContent='停止播放';
 const tick=now=>{
   let t=(now-start)/1000;
   if(t>=duration){stop();render();rebuild();return}
   recordAt(t);playback=requestAnimationFrame(tick)
 };
 playback=requestAnimationFrame(tick)
}
function pinFit(){
   return {index:Math.round(windFrame),wind:windSpeed,yaw:angle%360,zoom,pan:extra,elevation,
     studio:$('quality').checked,gray:$('clay').checked,inspect:inspect.checked,underCape:$('seeSkirt').checked};
}
function readFit(fit){
   if(fit===undefined)return null;
   if(!fit||typeof fit!=='object'||!Number.isInteger(fit.index)||fit.index<0||fit.index>120)throw Error('布料帧');
   for(const [id,lo,hi]of [['yaw',-360,360],['zoom',.74,7],['pan',-1.,1.],['elevation',-1.5,1.5]]){
      if(!Number.isFinite(fit[id])||fit[id]<lo||fit[id]>hi)throw Error(id)
   }
   if(fit.wind!==undefined&&(!Number.isFinite(fit.wind)||fit.wind<0||fit.wind>8))throw Error('风速');
   if(fit.studio!==undefined&&typeof fit.studio!=='boolean')throw Error('精度');
   for(const id of ['gray','inspect','underCape'])if(typeof fit[id]!=='boolean')throw Error(id);
   return fit;
}
function restoreFit(fit){
   step=2;portrait=false;focusDetail='';autoWind=false;
   windSpeed=fit.wind??defaultWind;angle=fit.yaw;zoom=fit.zoom;extra=fit.pan;elevation=fit.elevation;windFrame=fit.index;
   $('quality').checked=!!fit.studio;inspect.checked=fit.inspect;$('seeSkirt').checked=fit.underCape;$('clay').checked=fit.gray;
}
function updateScrub(){
 $('windFrame').value=String(Math.round(windFrame));
 $('windClock').textContent=(windFrame/30).toFixed(2)+' s   '+Math.round(windFrame)+' / 120';
 $('windPlay').textContent=playingWind?'暂停':windFrame>=120?'重播':'播放';
}
function moveCloth(){
 stop();playingWind=true;
 if(windFrame>=120)windFrame=0;
 const start=performance.now()-windFrame/0.03;
 const tick=now=>{
   if(step!==2||experiment)return;
   windFrame=clamp((now-start)*.03,0,120);
   render();
   if(windFrame<120)playback=requestAnimationFrame(tick);
   else{playback=0;playingWind=false}
   updateScrub()
 };
 updateScrub();playback=requestAnimationFrame(tick)
}
$('windPlay').onclick=()=>{
 if(playingWind){stop();windFrame=Math.round(windFrame);updateScrub();render()}else moveCloth()
};
$('windFrame').oninput=e=>{stop();windFrame=Number(e.target.value);updateScrub();render()};
$('seeSkirt').onchange=()=>{stop();render()};
inspect.onchange=()=>{stop();refreshPanel();if(inspect.checked)rebuild();else render()};
function clearInspection(){if(inspection)stage.release(inspection.actor);inspection=null}
// A wind change reuses the current cut and advances only the native solver.
function tracks(q,signal){
 return getData('/motion?'+q+'&wind='+windSpeed,signal)
}
function applyTracks(actor,motion){
 const next=stage.motion(motion);
 if(actor.anim)stage.g.deleteTexture(actor.anim);
 actor.anim=next;actor.wind=windSpeed;
}
$('windSpeed').onchange=async e=>{
 const value=e.target.valueAsNumber;
 if(!Number.isFinite(value)||value<0||value>8){e.target.value=windSpeed;return}
 stop();windSpeed=value;
 if(!custom?.windQuery||$('status').textContent||scheduled&&draggingForm)return rebuild();
 const rev=++seq;pending?.abort();const next=new AbortController();pending=next;
 $('status').textContent='更新风场…';$('windPlay').disabled=$('windFrame').disabled=true;
 try{
   const pair=await tracks(custom.windQuery,next.signal);
   if(rev!==seq)return;
   applyTracks(custom,pair);$('status').textContent='';render()
 }catch(err){
   if(rev!==seq||err.name==='AbortError')return;
   windSpeed=custom.wind;$('windSpeed').value=windSpeed;$('status').textContent=err.message;
 }finally{if(rev===seq)$('windPlay').disabled=$('windFrame').disabled=false}
};
function refreshPanel(){
 $('windSpeed').value=windSpeed;
 let h=values['height-mm'],span=values['span-mm'],hip=h*values['hip-ratio'];
 $('quality').parentElement.hidden=portrait;
 $('clothTools').hidden=step===0||portrait;
 $('scrub').hidden=step!==2;$('export').title=step===2&&!experiment?'导出当前服装、视角、检查分层与固定帧':'导出角色参数';$('fitHint').hidden=!inspect.checked;
 updateScrub();
 $('shoulder').textContent=((h-317.32)/10).toFixed(1)+' cm';
 $('hip').textContent=(hip/10).toFixed(1)+' cm';
 $('knee').textContent=((74.07+(hip-74.07)*(449.96-74.07)/(858.49-74.07))/10).toFixed(1)+' cm';
 for(let [k,,,,,,unit] of inputs){
   let v=values[k];$(k).value=v;
   $(k+'-read').textContent=k==='mood'?(v<-.05?'低落':v>.05?'微笑':'中性')+' '+Math.round(Math.abs(v)*100)+'%':
      unit==='°'?v+'°':k==='damping'?v.toFixed(2):unit==='mm'&&!['height-mm','span-mm'].includes(k)?v.toFixed(1)+' mm':unit==='%'?(v*100).toFixed(1)+'%':unit==='mm'?(v/10).toFixed(1)+' cm':v.toFixed(2)+'×'
 }
 for(const b of $('quick').children)b.setAttribute('aria-pressed',String(supports[Number(b.dataset.index)]===values.support));
 $('tail').disabled=!$('hair').checked;
 $('tail').parentElement.hidden=!$('hair').checked;
 $('portrait').setAttribute('aria-pressed',String(portrait));$('portrait').textContent=portrait?'全身':'脸部';
 $('export').disabled=span<h*.86||span>h*1.15;
 for(const b of $('modes').children)b.setAttribute('aria-pressed',String(Number(b.dataset.step)===step))
}
async function rebuild(){
 if(!loaded)return;
 if(experiment){refreshPanel();return loadTest(false)}
 const rev=++seq;stop();pending?.abort();clearTimeout(scheduled);const next=new AbortController();pending=next;
 refreshPanel();
 if($('export').disabled){$('status').textContent='臂展请保持在身高的 86% 至 115% 之间';return}
 const precise=portrait||$('quality').checked;
 let q=new URLSearchParams({seed,tier:precise?'studio':'preview',wear:step===0?'base':'full',hair:$('hair').checked?1:0});
 for(const [k,v] of Object.entries(values))if(k!=='mood'&&sectionOf[k]!=='motion')q.set(k,v);
 let temp=null;
 const playNext=autoWind;autoWind=false;
 try{
    const submitted={...values};
    if(step===2){$('windPlay').disabled=true;$('windFrame').disabled=true}
    $('status').textContent=draggingForm?'':'更新中…';
    const packet=await getData('/mesh?'+q,next.signal);if(rev!==seq)return;
    temp=stage.upload(packet);temp.proportions=submitted;
    if(step===2){
      const pair=await tracks(q,next.signal);
      if(rev!==seq){stage.release(temp);return}
      temp.windQuery=q.toString();applyTracks(temp,pair)
    }
    if(rev!==seq){stage.release(temp);return}
    if(step!==0&&inspect.checked&&!portrait){
      const baseQuery=new URLSearchParams(q);
      baseQuery.set('wear','base');baseQuery.set('hair','0');
      const bodyPacket=await getData('/mesh?'+baseQuery,next.signal);
      if(rev!==seq){stage.release(temp);return}
      const h=values['height-mm']*.001;
      clearInspection();inspection={actor:stage.upload(bodyPacket),hip:h*values['hip-ratio'],limits:[h*values['hip-ratio']-.172,h-.312,.16*values.frame]}
    }else clearInspection();
    draggingForm=false;stage.release(custom);custom=temp;temp=null;
    $('diagnostics').textContent=(precise?'程序化精模':'程序化预览')+'  ·  '+(custom.count/30000).toFixed(1)+' 万面';
    $('status').textContent='';render();
    if(step===2){$('windPlay').disabled=false;$('windFrame').disabled=false;if(playNext)moveCloth()}
 }catch(e){stage.release(temp);if(rev===seq&&e.name!=='AbortError'){draggingForm=false;render();$('status').textContent=e.message}}
}
for(const [k,name,min,max,d,value] of inputs){
 const label=document.createElement('label');
 label.innerHTML='<span>'+name+'</span><output id="'+k+'-read"></output><input type="range" id="'+k+'" min="'+min+'" max="'+max+'" step="'+d+'" value="'+value+'">';
 $(sectionOf[k]).append(label);
 $(k).oninput=()=>{values[k]=Number($(k).value);stop();
   if(sectionOf[k]==='motion'){
     refreshPanel();
     if(!experiment){testMode(true);return}
     if(k==='press-mm')setManual(true);
     if(k==='compliance'||k==='damping'||k==='support'){manual=false;lab.time=2.31}
     if(k==='pitch-deg'||k==='ipd-mm')lab.time=Math.max(1.68,lab.time);
     $('time').value=lab.time;$('push').setAttribute('aria-pressed',String(manual));
     render();return
   }
   if(experiment&&sectionOf[k]!=='traits'&&k!=='mood'){
      refreshPanel();clearTimeout(scheduled);scheduled=setTimeout(()=>loadTest(false),110);return
   }
   if(sectionOf[k]==='traits'||k==='mood'){
     if(k.startsWith('ear-')){
        focusDetail='耳廓';angle=85;elevation=0;zoom=1;$('hair').checked=false;
     }else if(k==='brow-peak'||k==='pupil-mm'){
        focusDetail='眼部';angle=0;elevation=0;zoom=1
     }else if(focusDetail){focusDetail='';angle=0;zoom=1}
     let changed=!portrait;
     if(changed){portrait=true;zoom=1;extra=0}
     if(step===2){step=1;refreshPanel();return rebuild()}
     if(changed&&k==='mood'){refreshPanel();render();return rebuild()}
   }
   refreshPanel();
   if(k==='mood')render();else{
     seq++;pending?.abort();clearTimeout(scheduled);
     draggingForm=k.startsWith('ear-')||k==='brow-peak';
     if(draggingForm){
        $('status').textContent='';
        $('diagnostics').textContent='交互预览  ·  停止调整后载入精模';
        if(!previewRequest)previewRequest=requestAnimationFrame(()=>{previewRequest=0;if(draggingForm)render()})
     }
     scheduled=setTimeout(rebuild,draggingForm?145:88)
   }}
}
$('variant').onclick=()=>{
 const rand=()=>crypto.getRandomValues(new Uint32Array(1))[0]/4294967296;
 const range=(lo,hi)=>lo+(hi-lo)*(.5*(rand()+rand()));
 // Derive within the same archetype. Wardrobe, makeup and expression
 // are kept independent of the new rest shape.
 seed=crypto.getRandomValues(new BigUint64Array(1))[0].toString();
 let h=Math.round(range(1490,1850));
 Object.assign(values,{'height-mm':h,'span-mm':Math.round(h*range(.96,1.04)),
   'hip-ratio':+range(.49,.56).toFixed(3),frame:+range(.88,1.15).toFixed(2),
   jaw:+range(.86,1.14).toFixed(2),'pupil-mm':+range(53,65).toFixed(1),
   'ear-scale':+range(.91,1.10).toFixed(2),'ear-out':+range(.81,1.14).toFixed(2),
   'brow-peak':+range(-1.6,2.1).toFixed(1),soft:+range(.64,1.38).toFixed(2),chest:+range(.59,1.29).toFixed(2),tail:+range(.68,1.26).toFixed(2)});
 rebuild()
};
$('reset').onclick=()=>{windSpeed=defaultWind;focusDetail='';angle=0;zoom=1;extra=0;elevation=.026;setManual(false);seed=defaultSeed;
 if(lab){lab.yaw=56;lab.time=0;lab.map=false;lab.eye=0;
    if(lab.model){lab.model.eye=0;lab.model.manualX=undefined}
    $('time').value=0;
    for(const k of $('eyeChoice').children)k.setAttribute('aria-pressed',String(+k.dataset.eye===0));
    for(const i of ['stress','quarter'])$(i).setAttribute('aria-pressed','false')
 }$('clay').checked=!step;for(let [k,,,,,v] of inputs)values[k]=v;look={...natural};cosmetics.select(look);$('hair').checked=!!step;rebuild()};
$('modes').onclick=e=>{if(e.target.dataset.step==null)return;focusDetail='';step=Number(e.target.dataset.step);autoWind=step===2;windFrame=0;if(step===2){portrait=false;zoom=1;extra=0}else if(portrait)zoom=1;$('hair').checked=!!step;$('clay').checked=!step;rebuild()};
$('clay').onchange=()=>{stop();render()};$('hair').onchange=rebuild;
$('quality').onchange=rebuild;
$('views').onclick=e=>{if(e.target.dataset.deg!=null){stop();focusDetail='';angle=Number(e.target.dataset.deg);elevation=.026;render()}};
$('run').onclick=play;
$('fit').onclick=()=>{stop();focusDetail='';zoom=1;elevation=.026;angle=0;extra=0;render()};
$('portrait').onclick=()=>{stop();if(focusDetail)angle=0;focusDetail='';portrait=!portrait;zoom=1;elevation=.003;extra=0;
 if(portrait&&step===2)step=1;
 refreshPanel();render();rebuild()};
$('export').onclick=()=>{
 const recipe={version:1,appearance:{...look},...values,hair:$('hair').checked?'on':'off',wear:step===0?'base':'full',seed};
 if(step===2&&!experiment){stop();render();recipe.fitView=pinFit()}
 const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify(recipe,null,2)+'\n'],{type:'application/json'}));a.download='A02.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),2000)
};
$('importRecipe').onclick=()=>$('file').click();
$('file').onchange=async e=>{
  const f=e.target.files[0];if(!f)return;
  try{
    if(f.size>65536)throw Error();
    const r=JSON.parse(await f.text());
    const proposed=valuesOf(r),fit=readFit(r.fitView);
    if(fit&&r.wear!=='full')throw Error('衣装层');
    if(typeof r.seed!=='string'||!/^\d{1,20}$/.test(r.seed)||BigInt(r.seed)>18446744073709551615n)throw Error();
    if(r.version!==1||!['base','full'].includes(r.wear)||!['on','off'].includes(r.hair))throw Error();
    const next=freshLook();
    for(const k of Object.keys(next)){
      const x=r.appearance?.[k];
      if(k==='on'){if(typeof x!=='boolean')throw Error()}
      else if(!Number.isFinite(x)||x<0||x>(k==='tone'?2:k==='hairTint'?4:1))throw Error();
      if((k==='tone'||k==='hairTint')&&!Number.isInteger(x))throw Error();
      next[k]=x
    }
    Object.assign(values,proposed);
    setManual(false);focusDetail='';angle=0;zoom=1;extra=0;elevation=.026;seed=r.seed;look=next;cosmetics.select(look);step=r.wear==='full'?1:0;
    $('hair').checked=r.hair==='on';$('clay').checked=!step;
    if(fit)restoreFit(fit);else windSpeed=defaultWind;
    if(fit&&experiment)testMode(false);else rebuild();
  }catch(err){$('status').textContent='未载入，请使用本编辑器导出的有效配方'}
  e.target.value=''
};
let drag=null,dragProbe=false;
function movePad(e){
 const r=canvas.getBoundingClientRect(),w=Math.min(r.width,r.height*W/H);
 lab.model.manualX=clamp((e.clientX-(r.x+r.width*.5+w*.25))/(w*.095),-1.24,1.24);
 setManual(true);render();
}
canvas.onpointerdown=e=>{stop();canvas.setPointerCapture(e.pointerId);drag=[e.clientX,e.clientY];
 const b=canvas.getBoundingClientRect();dragProbe=experiment&&lab?.model&&e.clientX>b.x+b.width*.5;
 if(dragProbe)movePad(e)};
canvas.onpointermove=e=>{if(!drag)return;
 if(dragProbe){movePad(e);return}
 if(experiment){if(!lab?.model)return;$('quarter').setAttribute('aria-pressed','false');lab.yaw=clamp(lab.yaw+(e.clientX-drag[0])*.42,-84,84);drag=[e.clientX,e.clientY];render();return}angle+=(e.clientX-drag[0])*.35;
 if(e.shiftKey)extra=clamp(extra+(e.clientY-drag[1])*.002/zoom,-.79,.81);else elevation=clamp(elevation+(e.clientY-drag[1])*.006,-1.5,1.5);
 drag=[e.clientX,e.clientY];render()};
canvas.onpointerup=canvas.onlostpointercapture=()=>drag=null;
canvas.onwheel=e=>{e.preventDefault();if(experiment)return;stop();const old=zoom;zoom=clamp(zoom*Math.exp(-.001*e.deltaY),.74,7);
 let r=canvas.getBoundingClientRect(),h=Math.min(r.height,r.width*H/W);
 extra=clamp(extra+(r.top+r.height*.5-e.clientY)/h*(1/old-1/zoom)*2.19,-.79,.81);render()};
async function init(){
 refreshPanel();
 if(trialFilm){
   lab=new Movement(ctx,true);await lab.load(demo);
   loaded=true;$('status').textContent='';recordAt(Number(params.get('at')||0));window.characterReady=true;return
 }
 if(reviewFilm){lab=new Movement(ctx,true);await lab.load(demo)}
 const scale=film?1.5:1;
 glass.width=W*scale;glass.height=Math.round(sh*scale);
 ctx.imageSmoothingEnabled=true;ctx.imageSmoothingQuality='high';
 cast=await Promise.all([loadFigure(false),loadFigure(true)]);loaded=true;
 $('diagnostics').textContent='程序化预览  ·  '+(cast[step].count/30000).toFixed(1)+' 万面';
 $('status').textContent='';if(film)recordAt(Number(params.get('at')||0));else render();
 if(!film&&params.has('clothFrame')&&!params.has('test')){
    const proposed={...values};
    for(const [k] of inputs)if(params.has(k))proposed[k]=Number(params.get(k));
    Object.assign(values,valuesOf(proposed));
    const opt=(key,fallback,a,b)=>params.has(key)&&Number.isFinite(Number(params.get(key)))?clamp(Number(params.get(key)),a,b):fallback;
    step=2;portrait=false;angle=opt('yaw',0,-360,360);
    zoom=opt('zoom',1,.74,7);extra=opt('pan',0,-.79,.81);elevation=opt('elevation',.026,-1.5,1.5);
    windSpeed=opt('wind',defaultWind,0,8);windFrame=Math.round(opt('clothFrame',0,0,120));inspect.checked=params.get('inspect')==='1';$('seeSkirt').checked=params.get('underCape')==='1';
    $('quality').checked=params.get('tier')==='studio';$('hair').checked=params.get('hair')!=='0';$('clay').checked=params.get('gray')==='1';
    await rebuild()
 }else if(params.has('test'))await testMode(true);else if(params.get('preset')==='study')await rebuild();
 window.characterReady=true
}
init().catch(e=>{$('status').textContent=e.message;console.error(e)});
