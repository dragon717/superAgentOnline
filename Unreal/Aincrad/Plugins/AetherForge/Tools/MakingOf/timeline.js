// Shot times, in seconds. World axes are metres, Z up, +Y forward.
export const duration=55, fps=60, TAU=2*Math.PI, rad=Math.PI/180;
export const clamp=(x,l=0,h=1)=>Math.max(l,Math.min(h,x));
export const smooth=x=>(x=clamp(x),x*x*(3-2*x));
export const s=(a,b,x)=>smooth((x-a)/(b-a));
export const mix=(a,b,t)=>a+(b-a)*t;
const {sin,cos,min,max,pow,acos,sqrt,atan2,PI}=Math;
const rate=t=>.92+1.01*s(34.45,35.95,t)-1.01*s(36.4,38.05,t);
// Integrate the pace curve, never scale an accumulated phase by a new speed.
const integral=(t,a,b)=>{let q=clamp((t-a)/(b-a));return max(0,t-b)+(b-a)*q*q*q*(1-.5*q)};
function speed(t){
 const r=s(34.45,35.95,t)-s(36.4,38.05,t);
 return s(32.15,32.93,t)*rate(t)*(.546+.044*r)/(.603-.22*r);
}
const path=new Float64Array(55*240+1);
for(let i=1;i<path.length;i++)path[i]=path[i-1]+speed((i-.5)/240)/240;
function distance(t){
 const v=clamp(t*240,0,path.length-1),i=Math.floor(v);
 return mix(path[i],path[Math.min(i+1,path.length-1)],v-i)-path[42*240];
}
// Lower convex silhouette of A02 sole 44, measured in millimetres.
const sole=[[-59,4.3],[-52,.756],[-41.5,.22217],[-31,0],[30,0],[171,2.3],[186,3.76],[201,5.99998],[210,13.30]];
export function contact(roll){
   return Math.max(...sole.map(([y,z])=>-.07407-(y-19)*.001*sin(roll)-(.001*z-.07407)*cos(roll)));
}
export function stride(t){
 const moving=s(32.15,32.93,t),run=s(34.45,35.95,t)-s(36.4,38.05,t);
 const phase=.92*(t-32.33)+1.01*(integral(t,34.45,35.95)-integral(t,36.4,38.05));
 const stance=.603-.22*run, stride=.546+.044*run;
 const velocity=rate(t)*stride/stance;
 // Integrate world travel. The screen grid then moves at the belt speed
 // even during acceleration, with no velocity-times-clock discontinuity.
 const travel=distance(t);
 const cycle=phase*TAU;
 // During stance each ankle moves backwards at belt speed.
 // In swing the arc clears the ground and returns heel-first.
 const leg=sign=>{
   let u=phase+(sign>0?.5:0);u-=Math.floor(u);
   let v=clamp((u-stance)/(1-stance));
   let y=u<=stance?stride*(.5-u/stance):stride*(-.5+smooth(v))-.065*(1+run)*sin(TAU*v);
   let h=sin(PI*v)**2*(.131+.205*run)*(1.25-.54*v);
   // Heel strike, flat support, toe roll, then a relaxed ankle in swing.
   let heel=.192-.094*run,push=.329+.235*run;
   let roll=u<stance ? heel*(1-s(0,.234,u/stance))-push*s(.628,.997,u/stance)
        : -push-(.25+.293*run)*s(0,.24,v)+(.25+.293*run+push+heel)*s(.24,.924,v);
   roll*=moving;
   h=h*moving+Math.max(0,contact(roll));
   let pivot=roll>0?-.070:.167;
   let delta=pivot*(1-cos(roll))-.071*sin(roll);
   return {y:moving*y+delta,h,roll,u,v};
 };
 let lo=leg(-1),hi=leg(1);
 const limit=q=>.78442-q.h-sqrt(max(.001,.78442**2-q.y*q.y));
 let lower=max(limit(lo),limit(hi),moving*mix(.0305+.0245*cos(2*cycle-.63),.052-.048*cos(2*cycle-.54),run));
 // Hip shift, step and knee are coupled by the same chain.
 const solve=q=>{
    let l1=.40853,l2=.37589;
    let dz=l1+l2-lower-q.h;
    let L=clamp(Math.hypot(q.y,dz),Math.abs(l1-l2)+.00001,l1+l2);
    let a=atan2(q.y,dz);
    let thigh=a+acos(clamp((l1*l1+L*L-l2*l2)/(2*l1*L),-1,1));
    let shin=a-acos(clamp((l2*l2+L*L-l1*l1)/(2*l2*L),-1,1));
    if(!moving)thigh=shin=0;
    return [thigh,shin,q.roll,q.u]
 };
 let A=solve(lo),B=solve(hi);
 const arm=sign=>{
    const q=sign<0?lo:hi;
    let a=cos(TAU*(q.u-.069));
    let bend=mix(.19,.27+run*1.02,moving);
    return [(t<2.34?1:s(7.82,9.17,t))*(1.292+.046*moving+.017*sin(t*2.1+sign)),-.074-bend*.32-moving*(.406+.35*run)*a,bend+.078*moving*(1.-a),moving*.161*sin(TAU*(q.u-.18))]
 };
 return {phase,moving,run,lower,velocity,travel,A,B,armL:arm(-1),armR:arm(1),
    sway:.019*moving*sin(cycle-.47),twist:.085*moving*cos(cycle-.75),lean:moving*(.05+.20*run)};
}
export function shot(t){
 let yaw=0,pitch=.095,span=2.10,ax=.678,ay=.495,focus=[0,0,.838],lens=2.12;
 const M=(a,b,x,y)=>mix(a,b,s(x,y,t));
 const g=stride(t);
 if(t<2.37){
    ax=.5;span=1.985;pitch=.074;yaw=M(-7,15,0,2);
 }else if(t<8.96){
    yaw=M(-38,25,2.35,5.8)+M(0,23,5.84,7.3)-M(0,38,7.35,9.10);
    pitch=M(.30,.072,3.8,7.18);span=M(1.09,1.59,4.3,5.8)+M(0,.43,5.85,7.77);
    focus=[0,0,M(1.129,.826,5.41,7.25)];ax=.69;
 }else if(t<11.27){
    yaw=M(11,-41,8.93,11.48);span=M(2.025,1.915,9.16,10.81);pitch=.084
 }else if(t<14.78){
    yaw=32+281*s(11.10,15.15,t);pitch=.162+.082*sin((t-11.2)*1.40);span=.738+.08*cos((t-11.2)*1.81);
    focus=[0,-.029,1.376];ax=.685
 }else if(t<21.28){
    span=M(2.12,1.951,15.7,17.41);yaw=M(-26,43,14.71,16.21)+M(0,127,16.21,17.68)+M(0,88,18.38,20.75)+M(0,70,20.73,21.45);
    pitch=.085+.055*sin(t*1.1);ax=.68
 }else if(t<24.53){
    yaw=M(-36,22,21.22,24.65);span=M(2.04,1.90,21.67,24.6);pitch=.055
 }else if(t<26.23){
    span=M(.74,.545,24.41,26.4);focus=[0,.042,M(1.17,1.288,24.35,26.1)];
    yaw=M(41,-12,24.22,26.40);pitch=.12;ax=.695
 }else if(t<30.52){
    let k=s(26.22,27.29,t),z=s(29.01,30.52,t);
    span=mix(.232,.071,k)+.486*z*z;
    yaw=M(-32,-7,26.19,27.38)+M(0,20,29.11,30.84);pitch=.025+.018*sin(t*2);
    ax=.712-.134*z;focus=[mix(.018,.029,k)*(1-z),mix(.026,.083,k)-.069*z,1.512+.010*k-.099*z];
    lens=2.13+1.16*k;
 }else if(t<38.72){
    span=2.02+.13*g.run;pitch=.094-.051*g.run;
    yaw=M(0,76,31.49,34.32)+M(0,13,34.36,36.3)-M(0,41,36.47,38.96);
    ax=.656;focus=[0,0,.814-.06*g.run]
 }else if(t<43.96){
    let back=s(38.74,41.55,t),advance=s(42.08,43.91,t);
    span=2.014+10.37*back-10.32*advance;
    ax=.656-.156*s(38.7,40.27,t);
    yaw=mix(54,0,s(38.7,42.66,t));pitch=.102-.035*back-.035*advance;
    focus=[0,0,.811+1.62*(back-advance)];lens=2.12-.92*back+.49*advance;
 }else{
    ax=.5;span=2.064+.099*sin((t-43.96)*1.22)-.19*s(51.7,54.94,t);
    yaw=-360*s(43.91,52.87,t);pitch=.032+.076*sin((t-43.96)*.59)**2;
    focus=[0,.018,.811+.013*sin(t*2.1)];lens=1.69;
 }
 const a=yaw*rad,cam=[sin(a)*cos(pitch),cos(a)*cos(pitch),sin(pitch)];
 // Keep the orbit within the near rail throughout the side traverse.
 if(t>=43.96)lens-=.805*sin(a)**2;
 const right=[-cos(a),sin(a),0],up=[-sin(a)*sin(pitch),-cos(a)*sin(pitch),cos(pitch)];
 let world=s(41.86,42.95,t),tail=1+.28*s(16.93,17.68,t)-.53*s(17.75,18.37,t)+.25*s(18.52,18.94,t);
 let hem=.151*s(18.69,19.38,t)-.26*s(19.42,20.16,t)+.109*s(20.24,20.88,t);
 let keyPhi=(-33+112*s(22.48,23.53,t)-124*s(23.57,24.57,t))*rad;
 const key=[sin(keyPhi)*.81,cos(keyPhi)*.81,.58643];
 const blink=Math.max(s(26.12,26.205,t)-s(27.51,27.805,t),...[29.62,34.89,38.93,44.81,49.33,53.73].map(b=>s(b-.087,b,t)-s(b+.02,b+.147,t)));
 const light=t<2.34?1:s(21.55,22.57,t);
 let moment=120*s(17.40,20.30,t)*(1-s(20.54,21.33,t))+(t>30.5?g.moving*(49+28*sin((t-32.4)*2.41)+19*g.run):0);
 return {t,yaw,pitch,focus,span,lens,cam,right,up,ax,ay,key,blink,world,tail,hem,g,light,moment};
}
export function project(S,P){
 const d=P.map((v,i)=>v-S.focus[i]),dot=v=>v[0]*d[0]+v[1]*d[1]+v[2]*d[2];
 const w=1-dot(S.cam)/(S.lens*S.span);
 return [1920*S.ax+1080*dot(S.right)/S.span/w,1080*S.ay-1080*dot(S.up)/S.span/w,dot(S.cam)]
}
