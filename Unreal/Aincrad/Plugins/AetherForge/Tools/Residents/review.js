import {Field,angles,clamp,rad,takeNames,catalogue,project} from './field.js';
import {artwork,direction} from './concept.js';
import {TERMS} from './terms.js';
const ink='#183633',green='#006d5c',umber='#915124',grey='#5c7470',white='#f9faf6';
const el=id=>document.getElementById(id);
export async function review(args){
 const db=await catalogue(),field=new Field(),code=args.get('id')||'K03';
 const kind=args.get('film')||'motion',isHair=kind==='motion';
 const canvas=el('picture'),ctx=canvas.getContext('2d',{alpha:false});
 const label=(s,x,y,size,color=ink,weight=530,align='left',mono=false)=>{
    ctx.font=weight+' '+size+'px '+(mono?'Menlo':'"PingFang SC", sans-serif');
    ctx.fillStyle=color;ctx.textAlign=align;ctx.textBaseline='middle';ctx.fillText(s,x,y)
 };
 const rect=(x,y,w,h,color)=>{ctx.fillStyle=color;ctx.fillRect(x,y,w,h)};
 const clip=args.get('clip')||'gust',mode=args.get('mode')||'style';
 const ss=clamp(Number(args.get('ss')||1),1,2);
 const spec={code,kind:isHair?'hair':'head',clips:db.clips};
 const model=await field.model(spec);
 const view=angles[code];
 const face=kind==='face'||kind==='detail';
 const right=face?await artwork(code,'head',db.art[code]):null;
 const dressed=face?await Promise.all([field.model({code,kind:'full'}),artwork(code,'full',db.art[code])]):null;
 function study(pair,camera){
    field.draw(ctx,[pair[0].actor],camera,0,89,960,905,ss);
    const tag=pair[1].draw(ctx,camera,pair[0].actor,960,89,960,905);
    top(['AF 程序化',pair[1].name],['AETHERFORGE',tag+'  /  原设定'])
 }
 const t0=[1,1,Number(args.get('wind')||1),Number(args.get('hold')||0)];
 function top(heads,notes){
    for(let i=0;i<2;i++){
       const x=960*i,shade=i?umber:green;
       rect(x+42,29,6,31,shade);
       label(heads[i],x+66,44,30,ink,650);
       label(notes[i],x+914,45,20,grey,440,'right');
    }
    rect(959,0,1,89,'#b8c7c2')
 }
 const ease=v=>(v=clamp(v,0,1),v*v*(3-2*v));
 const name=db.names[code];
 async function sculptMovie(){
    const base=db.defaults[code];
    const next=await field.model({code,kind:'head',values:base,rows:db.rows});
    const rows=Object.values(db.rows).flatMap(g=>g[1]);
    const shots=[
       ['gonion',39,.216,0,-.051,-.047,'下颌支与下颌体交界'],
       ['alarSpan',12,.087,0,.024,-.041,'鼻翼基底与鼻翼沟'],
       ['bow',5,.083,0,.018,-.072,'上唇红缘的双峰'],
       ['browPeak',17,.071,.034,.008,.011,'眉弓上的毛流转折'],
       ['curl',45,.056,.034,.008,.001,'从睑缘到毛尖的弯曲']
    ];
    window.characterDuration=20;
    window.characterFrame=t=>{
        t=clamp(t,0,19.999);
        const n=Math.floor(t/4),r=t/4-n;
        const [name0,turn,span,...desc]=shots[n],term=desc.pop();
        const row=rows.find(p=>p[0]===name0),[,caption,lo,hi,step,,unit]=row;
        const end0=base[name0]-lo>hi-base[name0]?lo:hi,end1=end0===lo?hi:lo;
        const lerp=(a,b,t)=>a+(b-a)*ease(t);
        const v=r<.4?lerp(base[name0],end0,(r-.04)/.30):r<.76?lerp(end0,end1,(r-.4)/.30):lerp(end1,base[name0],(r-.76)/.21);
        const value=Math.round(1000*v)/1000;
        const mask=r>.065&&r<.275;
        next.sculpt.evaluate({...base,[name0]:value},mask,row);
        const view={yaw:rad(turn),elevation:n===1?-.045:0,span,focus:desc,gray:n===0};
        rect(0,0,1920,1080,white);
        field.draw(ctx,[model.actor,next.actor],view,0,89,1920,905,ss);
        const format=x=>Number(x.toFixed(2))+(unit==='mm'?' mm':unit);
        top(['AF  基准形态',mask?'GLSL  影响范围':'GLSL  实时形变'],[code+'   '+name+'   /   '+format(base[name0]),caption+'    '+format(value)]);
        label('0'+(n+1),49,1037,22,green,620,'left',true);
        label(caption,118,1037,26,ink,650);
        label(term,410,1037,22,grey,520);
        const min=931,dist=771,pos=x=>Math.round(min+dist*(x-lo)/(hi-lo));
        label(format(lo),901,1038,20,grey,520,'right');
        label(format(hi),1731,1038,20,grey,520);
        rect(min,1036,dist,4,'#c3d2ca');rect(min,1036,pos(value)-min,4,green);
        rect(pos(base[name0]),1026,2,23,umber);
        ctx.beginPath();ctx.arc(pos(value),1038,8,0,Math.PI*2);ctx.fillStyle=green;ctx.fill();
        const err=field.stage.g.getError();if(err)throw Error('WebGL '+err)
    };
    window.characterFrame(0);el('status').textContent='';window.characterReady=true
 }
 if(kind==='sculpt'){await sculptMovie();return}
 function atlas(page){
    const entries=[
       {title:'眉形与睫毛',subtitle:'眉弓决定骨性起伏，眉峰决定眉形转折。先定眉头和眉尾，再顺着眉身调整毛流。',
        camera:[13,.047,.036,.01,.0055],items:[
          ['tail',252,187],['peak',697,187],['body',1128,187],['head',1594,187],
          ['outer',234,791],['upLash',566,904],['loLash',824,805],['rim',1128,909],['inner',1566,852]]},
       {title:'鼻翼与唇形',subtitle:'侧壁收窄能显出鼻翼。闭口线由两片唇共用，唇峰、口角和下唇饱满度分别控制。',
        camera:[21,.107,0,.022,-.055],items:[
         ['sidewall',335,234],['groove',335,390],['ala',335,528],['corners',335,699],['lower',335,851],
         ['dorsum',1585,201],['tip',1585,341],['column',1585,460],['philtrum',1585,586],['bow',1585,714],['sulcus',1585,865]]},
       {title:'下颌与颏颈转折',subtitle:'耳下先看下颌角，再沿下颌下缘看到颏部。转到侧面，检查颏前点、颏下点与颈前的过渡。',
        camera:[63,.225,.012,-.056,-.053],items:[
         ['masseter',273,350],['angle',273,537],['border',273,690],['neck',273,850],
         ['sulcus',1675,473],['pogonion',1675,636],['menton',1620,838],['throat',880,926]]}
    ];
    const {title,subtitle,camera,items}=entries[page],W=1920,Y=90,H=888;
    const [deg,span,...focus]=camera,view={yaw:rad(deg),elevation:.0,span,focus,gray:page===2};
    field.draw(ctx,[model.actor],view,0,Y,W,H,ss);
    label('0'+(page+1),46,45,25,green,600,'left',true);rect(108,27,2,36,'#b2c3bb');
    label(title,139,44,32,ink,650);label('AETHERFORGE    /    '+code+'   '+name,1870,46,21,grey,480,'right');
    label(subtitle,960,1029,25,ink,520,'center');
    const pin=(key,x,y)=>{
       const [cn,en]=TERMS[key];
       const mark=model.meta.marks[key];if(!mark)return;
       const [px,v]=project(view,model.actor,mark,W,H),py=v+Y;
       ctx.font='500 19px -apple-system,sans-serif';
       const len=Math.max(131,ctx.measureText(en).width+42,cn.length*27+48);
       const dx=x-px,dy=y-py;
       const bendY=page===0;
       ctx.strokeStyle='#f5f9f2e8';ctx.lineWidth=4.8;ctx.lineJoin='round';
       ctx.beginPath();ctx.moveTo(px,py);
       if(bendY)ctx.lineTo(px+dx*.36,y-Math.sign(dy)*68);
       else ctx.lineTo(px+dx*.52,y);
       ctx.lineTo(x,y);ctx.stroke();ctx.strokeStyle='#186057';ctx.lineWidth=1.8;ctx.stroke();
       ctx.fillStyle='#f9fcf7f5';ctx.beginPath();ctx.roundRect(x-len/2,y-40,len,80,12);ctx.fill();
       ctx.strokeStyle='#749b8b88';ctx.lineWidth=1;ctx.stroke();
       label(cn,x,y-13,25,ink,630,'center');label(en,x,y+16,17.5,grey,440,'center');
       ctx.beginPath();ctx.arc(px,py,5.3,0,2*Math.PI);ctx.fillStyle=green;ctx.fill();ctx.lineWidth=2.4;ctx.strokeStyle='#f7fffd';ctx.stroke()
    };
    for(const [tag,x,y] of items)pin(tag,x,y)
 }

 function draw(t){
    rect(0,0,1920,1080,white);
    let u=Math.round(clamp(t*60,0,240)),time=u/60;
    if(kind==='atlas'){atlas(clamp(Math.floor(t),0,2))}else if(isHair){
       const v=model.pose(mode,clip,u,t0);
       const camera={span:+args.get('span')||view[1],yaw:rad(args.has('yaw')?+args.get('yaw'):view[0]),
          elevation:rad(+args.get('elev')||2.5),gray:args.has('gray'),focus:[0,-.089,+(args.get('z')||view[2])]};
       field.draw(ctx,v.actors,camera,0,89,1920,905,ss);
       const fixed=mode==='fixed';
       const line=s=>'发梢最大位移  '+s.peak.toFixed(1)+' mm';
       top(fixed?['刚性跟随','发束解算']:['自然发','强定型'],
           [fixed?'仅随头部转动':line(v.stats[0]),line(v.stats[v.stats.length-1])]);
       label(code,42,1038,23,green,560,'left',true);label(name,115,1037,27,ink,640);
       label(takeNames[clip],320,1037,24,ink,560);
       label(clip==='gust'?'风速  '+v.stats[0].speed.toFixed(1)+' m/s':'偏航  '+(v.stats[0].angle*180/Math.PI).toFixed(1)+'°',527,1037,20,grey);
       const key=clip==='gust'?2:clip==='stop'?1.6:2.7;
       rect(787,1035,632,4,'#ccd8d3');rect(787,1035,632*time/4,4,green);
       rect(Math.round(787+632*key/4),1029,2,16,umber);
       ctx.beginPath();ctx.arc(787+632*time/4,1037,7,0,2*Math.PI);ctx.fillStyle=green;ctx.fill();
       label(time.toFixed(2)+' s',1455,1038,22,ink,450,'left',true);
       label((time<key?'':clip==='gust'?'已撤风  ·  ':clip==='stop'?'急停后  ·  ':'已回正  ·  ')+model.meta.guides+' 条导向',1876,1037,20,grey,530,'right')
    }else if(kind==='detail'){
       const j=Math.min(3,Math.floor(t/3.5)),phase=t-3.5*j,k=ease((phase-.36)/2.76);
       const [name0,start,finish,span,...focus]=[
          ['下颌角与颏颈转折',35,89,.235,0,-.05,-.061],
          ['鼻翼、鼻小柱与唇弓',4,47,.129,0,.019,-.057],
          ['眉峰、睑缘与睫毛',5,53,.089,.036,.011,.006],
          ['带发造型',41,0,.396,0,-.081,-.006]
       ][j];
       const degrees=direction(code)*(start+(finish-start)*k);
       const pair=j===3?dressed:[model,right];
       study(pair,{yaw:rad(degrees),elevation:j===1?-.038:0.,span,focus,gray:j===0});
       label(code,42,1038,23,green,560,'left',true);label(name,115,1037,27,ink,640);
       label(name0,960,1037,25,ink,580,'center');
       label('同尺度   /   '+Math.round(degrees)+'°',1875,1037,21,grey,510,'right');
    }else if(face){
       const group=Math.floor(t/6),phase=t-group*6;
       const yaw=[0,45,90][Math.min(2,Math.floor(phase/2))]*direction(code);
       const pair=group?dressed:[model,right];
       study(pair,{yaw:rad(yaw),elevation:0,span:group?.384:.309,gray:false,
             focus:[0,group?-.076:-.062,-.004]});
       label(code,42,1038,23,green,560,'left',true);label(name,115,1037,27,ink,640);
       label(group?'带发造型':'无发结构',960,1037,25,ink,580,'center');
       label(Math.abs(yaw)+'°',1875,1037,21,grey,510,'right')
    }
    const err=field.stage.g.getError();if(err)throw Error('WebGL '+err)
 }
 window.characterFrame=draw;window.characterDuration=isHair?4:kind==='atlas'?3:kind==='detail'?14:12;
 draw(0);el('status').textContent='';window.characterReady=true
}
