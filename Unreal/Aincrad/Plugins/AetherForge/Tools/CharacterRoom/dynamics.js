// Chest-relative dynamics clock. All positions are mm. Animated quantities
// drive the skeleton or the contact object; neither prescribes tissue motion.
export const hz=240, duration=12;
export const demo={ 'height-mm':1700,'span-mm':1715,'hip-ratio':.515,frame:1.03,chest:1.16,soft:1.12,
  compliance:1,damping:.34,support:.24,'pitch-deg':85,'ipd-mm':63,'press-mm':20 };
const clamp=x=>Math.max(0,Math.min(1,x));
const smooth=x=>{x=clamp(x);return x*x*(3-2*x)};
const curve=x=>{x=clamp(x);return x*x*x*(10+x*(-15+6*x))};
function stride(t){
 return 34*curve(t/.39)-46*curve((t-.45)/.168)+12*curve((t-.618)/.294);
}
export function drive(t){
 let a=stride(t-1.75),b=stride(t-2.96),c=stride(t-4.25);
 return [(a-b+c)*.11,(a+b+c)*.14,a+b+c,(a-b+c)*.079];
}
export function cameraAt(t,config,h,side=0,manual=false){
 const down=manual?1:curve((t-.18)/1.44);
 const angle=(config['pitch-deg']*(manual?1:.44+.56*down))*Math.PI/180;
 const yaw=manual?0:.10*Math.sin((t-7.07)*1.47)*smooth((t-5.99)/.76)*(1-smooth((t-10.4)/.97));
 const co=Math.cos(angle),sin=Math.sin(angle),cy=Math.cos(yaw),sy=Math.sin(yaw);
 const gap=config['ipd-mm']*.5*side;
 // The desktop rig rotates around a cervical pivot. Actual HMD coordinates
 // in FirstPerson.h are never displaced by this desktop animation.
 const rotation=.53*angle;
 const y=18+60*Math.cos(rotation)+41*Math.sin(rotation)+57*smooth((angle-.85)/.71);
 const z=h-145+41*Math.cos(rotation)-60*Math.sin(rotation);
 return {pos:[y*sy+gap*cy,y*cy-gap*sy,z],right:[cy,-sy,0],up:[sy*sin,cy*sin,co],
     forward:[sy*co,cy*co,-sin],pitch:angle*180/Math.PI,tan:Math.tan(40.5*Math.PI/180),near:8};
}
export class Tissue {
 constructor(exports,packet){
   this.api=exports;const memory=exports.memory.buffer;
   const [magic,n,count,stride]=new Uint32Array(packet,0,4);
   const [h,w,trunk,centre]=new Float32Array(packet,16,4);
   if(magic!==0x31474654||count%3||n>exports.tissueMax()||count/3>exports.tissueFaceMax()||stride!==24||
       packet.byteLength!==32+24*n+count*4)throw Error('试穿网格数据无效');
   this.h=h;this.frame=w;this.trunk=trunk;this.z=centre;
   this.input=new Float32Array(memory,exports.tissueInput(),6*n);
   this.input.set(new Float32Array(packet,32,n*6));
   this.indices=new Uint32Array(memory,exports.tissueFaces(),count);
   this.indices.set(new Uint32Array(packet,32+24*n,count));
   this.output=new Float32Array(memory,exports.tissueOutput(),8*n);
   this.stats=new Float32Array(memory,exports.tissueStats(),16);
   if(!exports.tissueBind(n,count/3,w,trunk,centre))throw Error('软组织表面绑定失败');
   let best=-Infinity;
   for(let i=0;i<n;i++){
     const [x,y,z]=this.input.subarray(6*i,6*i+3);
     if(x>12&&x<105&&Math.abs(z-centre)<36&&y>best){best=y;this.marker=i}
   }
   this.frameIndex=0;this.key='';this.n=n;
 }
 solve(time,v,manual=false){
    const {api,h}=this;const t=Math.min(duration,Math.max(time,0)),key=[v.compliance,v.damping,v.support,v.chest,v.soft].join('/');
    const end=manual?0:Math.round(hz*t);
    if(key!==this.key||end<this.frameIndex){api.tissueReset();this.frameIndex=0;this.key=key}
    api.tissueTune(v.compliance,v.damping,v.support,v.chest,v.soft);
    for(;this.frameIndex<end;this.frameIndex++){
       const at=this.frameIndex/hz,p=drive(at-1/hz),q=drive(at),r=drive(at+1/hz);
       const a=q.map((x,k)=>(p[k]+r[k]-2*x)*hz*hz);
       api.tissueStep(1/hz,...a);
    }
    const press=manual?1:smooth((t-6.25)/.933)*(1-smooth((t-9.25)/.996));
    const alpha=manual?(v['press-mm']>0?1:0):smooth((t-5.52)/.76)*(1-smooth((t-10.16)/.94));
    const x=(manual?(this.manualX??.89):1-1.94*curve((t-7.38)/1.72))*53.5*this.frame;
    const radius=47;
    const skin=.25;
    // The depth follows the curved garment apron while the probe traverses it.
    // Calibrate at the closest forward-facing material point for this X.
    const z=this.z+6.5*this.trunk;
    let touch=0;
    if(alpha>0){
      for(let i=0;i<this.input.length;i+=6){
        const d=(radius+skin)**2-(this.input[i]-x)**2-(this.input[i+2]-z)**2;
        if(d>0)touch=Math.max(touch,this.input[i+1]+Math.sqrt(d))
      }
    }
    const y=touch+112*(1-alpha)+4*(1-press)-v["press-mm"]*press+Math.max(0,1-v["press-mm"])*9*press;
    const pad=alpha>0?[x,y,z,radius]:[0,500,this.z,0];
    api.tissueSolve(...pad);
    // A displacement-controlled test. Measure the surface indentation,
    // close the loop on the pad travel, then re-project its contact facets.
    if(alpha>.99&&press>.25&&v['press-mm']>=1){
       let goal=v['press-mm']*press-4*(1-press);
       for(let j=0;j<7&&goal>0&&Math.abs(this.stats[5]-goal)>.04;j++){
          pad[1]+=Math.max(-1.4,Math.min(1.4,this.stats[5]-goal));
          api.tissueSolve(...pad)
       }
    }
    const root=manual?drive(0):drive(t);
    const camera=cameraAt(t,v,h,this.eye??0,manual);
    const measure=[...this.stats];
    measure[11]=this.output[8*this.marker+2]-this.input[6*this.marker+2];
    return {time:t,pad,alpha,root,camera,measure,manual};
 }
}
