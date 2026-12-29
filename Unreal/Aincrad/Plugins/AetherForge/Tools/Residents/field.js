import {sculptor} from './sculpt.js';
import {Stage} from '/studio.js';
import {HairMotion,shaderSolver} from './hair.js';
export const rad=a=>a*Math.PI/180;
export const clamp=(v,lo,hi)=>Math.max(lo,Math.min(hi,v));
export const takeNames={turn:'无风转头',stop:'反向急停',gust:'侧风与撤风'};
export const angles={A01:[0,.453,-.045],A02:[-138,.668,-.108],A03:[145,.732,-.16],A04:[27,.662,-.143],
 K01:[28,.38,-.015],K02:[32,.421,-.03],K03:[21,.371,-.018],K04:[144,.822,-.196]};
export async function get(url,options){
 const r=await fetch(url,options);
 if(!r.ok)throw Error(r.status===400?'参数不符合当前配方范围':'读取失败（'+r.status+'）');
 return r
}
export function send(code,kind,values,tier='studio',signal){
 return get('/residents/shape',{method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify({code,kind,values,tier}),signal})
}
export async function catalogue(){return (await get('/residents/controls.json')).json()}
function unpack(raw,stage){
 const size=new DataView(raw).getUint32(0,true),offset=4+size;
 const meta=JSON.parse(new TextDecoder().decode(new Uint8Array(raw,4,size)));
 const end=offset+(meta.meshBytes??raw.byteLength-offset);
 const actor=stage.upload(raw.slice(offset,end));
 actor.anchor=meta.origin.map(x=>x*.001);actor.line=actor.anchor[2];actor.spacing=meta.ipd;
 return {actor,meta,data:new Uint8Array(raw,end)}
}
export class Field{
 constructor(){
    this.glass=document.createElement('canvas');this.stage=new Stage(this.glass)
 }
 size(w,h){
    if(this.glass.width!==w)this.glass.width=w;
    if(this.glass.height!==h)this.glass.height=h
 }
 async model(options){
    const {code,kind,values,tier,clips,signal}=options;
    const reply=await send(code,kind,values,tier,signal);
    const raw=await reply.arrayBuffer();
    const sim=kind==='hair'?await shaderSolver():null;
    if(signal?.aborted)throw new DOMException('Aborted','AbortError');
    const {actor,meta,data}=unpack(raw,this.stage);
    let sculpt=null;
    if(meta.faceChart&&options.rows){
        try{sculpt=await sculptor(this,{actor,meta},values,options.rows,data)}
        catch(e){this.stage.release(actor);throw e}
    }
    const tracks=[];
    const track=i=>tracks[i]??(tracks[i]=new HairMotion(sim,this.stage,actor,meta,data,clips));
    const pose=(mode,clip,frame,tune,until)=>{
       const list=mode==='style'?[tune[3],1]:[tune[3]];
       const stats=list.map((hold,i)=>track(i).evaluate(clip,frame,[...tune.slice(0,3),hold],until));
       if(stats.includes(null))return null;
       const pair=list.map((_,i)=>({...actor,groom:tracks[i].live}));
       if(mode==='fixed')pair.unshift({...actor,groom:track(0).fixed});
       return {actors:pair,stats}
    };
    return {actor,meta,pose,sculpt,dispose:()=>{sculpt?.close();tracks.forEach(t=>t.dispose());this.stage.release(actor)}}
 }
 draw(ctx,actors,camera,x,y,w,h,scale=1){
    this.size(Math.max(2,Math.round(w*scale/actors.length)*actors.length),Math.max(2,Math.round(h*scale)));
    const half=w/actors.length;
    for(let j=0;j<actors.length;j++){
       const X=x+j*half,cx=X+half*.48,cy=y+h*.31;
       const gradient=ctx.createRadialGradient(cx,cy,0,cx,cy,Math.max(half*.78,h*.86));
       gradient.addColorStop(0,'#fafbf9');gradient.addColorStop(.64,'#e5ebe8');gradient.addColorStop(1,'#cbd6d1');
       ctx.fillStyle=gradient;ctx.fillRect(X,y,half,h)
    }
    this.stage.draw(actors,{...camera,align:true});
    ctx.drawImage(this.glass,x,y,w,h);
    ctx.fillStyle='#95a7a298';
    for(let i=1;i<actors.length;i++)ctx.fillRect(Math.round(x+i*half),y,1,h)
 }
}
export function project(camera,actor,xyz,w,h){
 const {focus,span,yaw,elevation}=camera,s=Math.sin(yaw),c=Math.cos(yaw);
 const [x,y,z]=xyz.map((v,i)=>v*.001-actor.anchor[i]-focus[i]);
 const up=-(x*s+y*c)*Math.sin(elevation)+z*Math.cos(elevation);
 return [w*.5+(y*s-x*c)*h/span,h*.5-up*h/span]
}
