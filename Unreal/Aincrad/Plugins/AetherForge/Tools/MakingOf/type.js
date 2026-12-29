import {s,clamp,project,mix,rad,TAU} from './timeline.js';
const {sin,cos,abs,hypot,floor,min,max,pow,atan2}=Math;
const mono=n=>'500 '+n+'px "Menlo","SFMono-Regular",monospace';
const gold='#ffce76',cream='#fff5c4',blue='#7ec8ff',steel='#88929e';
const palette={type:'#78c7f6',literal:'#d6dfb3',call:'#f4dfaa',word:'#dba3d2',name:'#c8d4e4',punct:'#b7bdd0'};
const tokens=/(\s+|\/\/.*|"(?:[^"\\]|\\.)*"|\b(?:0x[\da-fA-F]+|\d+(?:\.\d*)?f?)|\.\d+f?|[A-Za-z_]\w*|.)/g;
const keyword=/^(?:if|switch|for|return|else|true|false|break|continue|new|from|export|public|using|function)$/;
const type=/^(?:float|int|vec[234]|mat[23]|uint|void|auto|class|struct|double|bool|let|uniform|var|static|const|constexpr|inline)$/;
function paint(c,line,x,y,em,fade=1,edit=''){
 c.textAlign='left';c.textBaseline='middle';c.font=mono(em);
 const a=c.globalAlpha;c.globalAlpha*=fade;
 let len=0;
 for(const m of line.matchAll(tokens)){
    let v=m[0],kind=keyword.test(v)?'word':type.test(v)?'type':/^(\.?\d|")/.test(v)?'literal':/^[a-zA-Z_]/.test(v)?(line[m.index+v.length]==='('?'call':/^[A-Z_0-9]+$/.test(v)?'type':'name'):'punct';
    let w=v.length*em*.6021;
    if(v===edit&&edit!==''){
       c.fillStyle='#b88a3c';c.globalAlpha*=.55;c.beginPath();c.roundRect(x+len-4,y-em*.61,w+8,em*1.22,5);c.fill();
       c.globalAlpha=a*fade;c.fillStyle='#fff3cd'
    }else c.fillStyle=v.startsWith('//')?'#7da994':palette[kind];
    c.fillText(v,x+len,y);len+=w
 }
 c.globalAlpha=a;return len
}
function label(c,v,x,y,em,color,align='left'){
 c.font=mono(em);c.textAlign=align;c.textBaseline='middle';c.fillStyle=color;c.fillText(v,x,y)
}
export function sourceMap(d){
 let a=document.createElement('canvas');a.width=4096;a.height=2976;const c=a.getContext('2d');
 c.fillStyle='#101014';c.fillRect(0,0,a.width,a.height);
 let lines=Object.values(d.code).flat().map(a=>a.trimEnd()).filter(a=>a.length>3&&!a.trim().startsWith('//'));
 for(let j=0;j<8;j++){
   let x=j*512;c.fillStyle='#05060b';c.fillRect(x,0,16,a.height);
   c.save();c.beginPath();c.rect(x+18,0,487,a.height);c.clip();
   for(let i=0;i<186;i++){
      let str=lines[(j*186+i)%lines.length].slice(0,68);
      paint(c,str,x+25,9+i*16,11.6,.80)
   }
   c.restore()
 }
 return a;
}
const bez=(a,b,c,d,t)=>{let v=1-t;return v*v*v*a+3*v*v*t*b+3*v*t*t*c+t*t*t*d};
function segment(c,x,y,z,w,col,thick=1){c.strokeStyle=col;c.lineWidth=thick;c.beginPath();c.moveTo(x,y);c.lineTo(z,w);c.stroke()}
function point(c,x,y,r,col=cream){
 c.beginPath();c.arc(x,y,r,0,TAU);c.fillStyle=col;c.fill()
}
const rnd=i=>{let u=sin(i*132.441+37.123)*41312.52;return u-floor(u)};
function arc(c,x,y,x2,y2,a,b,col,w){
 c.strokeStyle=col;c.lineWidth=w;c.beginPath();c.moveTo(x,y);c.bezierCurveTo(a[0],a[1],b[0],b[1],x2,y2);c.stroke()
}
function glow(c,r=13){c.shadowColor='#ffa331';c.shadowBlur=r}
const trajectory=(c,line,x,y,u,v,k,n=0)=>{
 if(k<=-.31||k>1.20)return;
 const ay=y-69-23*cos(n),by=v+97+26*sin(n*.67);
 const at=t=>[bez(x,x+189,u-197,u,t),bez(y,ay,by,v,t)];
 c.save();glow(c,9);c.font=mono(22);
 for(let i=0;i<line.length;i++){
    let j=clamp(k+(i/line.length-.44)*.39);
    if(j<.001||j>=.999)continue;
    let p=at(j),q=at(j+.006);
    c.save();c.translate(p[0],p[1]);c.rotate(atan2(q[1]-p[1],q[0]-p[0]));
    c.globalAlpha*=s(0,.048,j)*(1.-s(.917,1.,j));c.fillStyle=j>.64?gold:cream;c.fillText(line[i],0,0);c.restore()
 }
 c.restore();
};
function card(c,spec,t){
 let {start,stop,file,from=1,lines,edit='',rate=0,scroll=0,x=86,y=539,width=828,em=30,keep=false}=spec;
 let opacity=s(start,start+.144,t)*(1.-s(stop-.131,stop,t));
 if(t<=start||t>=stop||!opacity)return;
 let unit=em*1.75,index=max(0,min(lines.length-1,Math.floor(scroll)));
 let show=lines.slice(index,index+8);
 if(spec.raw)show=show.map(l=>l.slice(0,Math.floor((width-47)/(em*.602))));
 let top=y-.50*(show.length-1)*unit;
 c.save();c.globalAlpha=opacity;
 if(t>26.16&&t<30.18){
   let dark=c.createLinearGradient(0,0,909,0);
   dark.addColorStop(0,'rgba(11,12,18,.79)');dark.addColorStop(.697,'rgba(11,12,18,.61)');dark.addColorStop(1,'rgba(11,12,18,0)');
   c.fillStyle=dark;c.fillRect(0,0,910,1080);
 }
 c.translate(-28*(1.-s(start,start+.254,t)),0);
 c.shadowColor='#07080d';c.shadowBlur=5;c.shadowOffsetY=2;
 label(c,file.endsWith('js')?'JS':file.endsWith('glsl')?'GL':'C++',x-31,top-1.085*unit,em*.64,'#71bedb','right');
 label(c,file,x,top-1.085*unit,em*.673,'#bac4cd');
 let active=(t-start-.063)*rate;
 for(let i=0;i<show.length;i++){
    const n=index+i,text=show[i],py=top+i*unit;
    if(rate>0&&active<i)break;
    let a=rate>0?s(.0,.79,active-i):1;
    let display=text.slice(0,Math.ceil(a*text.length));
    let preview=c.globalAlpha;
    c.globalAlpha*=i===0&&scroll>0?1-(scroll-index)*.42:1;
    label(c,String(from+n),x-31,py,em*.81,'#79808b','right');
    const w=paint(c,display,x,py,em,1,typeof edit==='function'?edit(n):edit);
    c.globalAlpha=preview;
    if(rate>0&&((active-i)<1&&active>=i||i===show.length-1&&keep&&floor(t*4)%2)){
       segment(c,x+w+4,py-em*.54,x+w+4,py+em*.54,cream,2.6)
    }
 }
 c.restore();
 return {x,top,unit,index};
}
function cursor(c,x,y){
 c.save();c.translate(x,y);c.shadowColor='black';c.shadowBlur=5;c.fillStyle='#fffef7';c.lineWidth=1.75;c.strokeStyle='#25232d';c.beginPath();
 for(const [a,b]of [[0,0],[3,31],[10,22],[17,37],[22,34],[15,20],[27,19]])c.lineTo(a,b);
 c.closePath();c.fill();c.stroke();c.restore()
}
// At each source station use a section sliced through the actual surface.
function contours(c,S,d){
 const t=S.t;
 const add=(name,start,end,lead,paired)=>{
    if(t<start-.48||t>end+.53)return;
    const rings=d[name];
    c.save();c.lineCap='round';c.lineJoin='round';
    for(let k=0;k<rings.length;k++){
       let ring=rings[k],u=k/(rings.length-1);
       let arrival=mix(start,end,u),l=t-arrival;
       let fade=s(-lead-.11,-lead+.111,l)*(1.-s(.035,.283,l));
       if(fade<=.003||!ring.length)continue;
       let head=clamp((l+lead)/max(.179,lead*.49));
       for(let dir of paired?[-1,1]:[1]){
         const points=ring.map(v=>project(S,[v[0]*dir*.001,v[1]*.001,v[2]*.001]));
         const len=points.length;
         c.save();c.globalAlpha*=fade;glow(c,7);c.lineWidth=1.59;
         c.beginPath();c.moveTo(...points[0].slice(0,2));
         for(let i=1;i<=Math.ceil(head*len);i++)c.lineTo(...points[i%len].slice(0,2));
         c.strokeStyle=gold;c.stroke();c.shadowBlur=0;
         for(let j=0;j<12;j++){
            const p=(j+.11*k)%12/12;if(p>head)continue;
            let [x,y]=points[floor(p*len)];point(c,x,y,2.05,cream)
         }
         const last=points[floor(head*len)%len];glow(c,16);
         point(c,last[0],last[1],3.8,cream);
         if(name==='trunk'&&k%2===0&&t<5.41&&l<0.){
            c.globalAlpha*=.82;
            const low=points.reduce((a,b)=>a[1]>b[1]?a:b);
            label(c,(ring[0][2]*.001).toFixed(4),low[0],low[1]+5,16.5,'#ffd899','center')
         }
         c.restore()
       }
    }
    c.restore()
 };
 add('trunk',3.48,5.33,1.06,false);
 add('arm',5.51,6.32,.413,true);
 add('leg',6.56,7.47,.463,true);
 add('skull',7.69,8.69,.453,false)
}
function flowingHair(c,S,d){
 const t=S.t;if(t<11.25||t>14.63)return;
 const guides=d.guides;
 c.save();c.lineCap='round';c.lineJoin='round';
 for(let i=0;i<guides.length;i++){
    let h=guides[i],time=11.23+.0137*i+.482*rnd(66*i+8);
    let k=clamp((t-time)/.839);
    let a=s(time,time+.12,t)*(1.-s(time+.823,time+1.324,t));if(a<.01)continue;
    let q=h.map(v=>project(S,v.map(x=>x*.001)));
    let at=min(h.length-1,Math.ceil(k*(h.length-1)));
    let av=q[Math.floor(at*.5)][2];
    a*=.108+.872*s(-.069,.013,av);
    c.save();c.globalAlpha*=a;c.lineWidth=i%6===0?2.2:1.22;
    c.beginPath();c.moveTo(q[0][0],q[0][1]);
    for(let j=1;j<=at;j++)c.lineTo(q[j][0],q[j][1]);
    c.strokeStyle=i%4?'#fec16b':'#ffefb8';
    if(i%5===0)glow(c,8);c.stroke();
    if(i%3===0){glow(c,11);point(c,...q[at].slice(0,2),3.04)}
    c.restore()
 }
 c.restore()
}
function boneRig(c,S){
 const t=S.t;
 if(t<30.72||t>32.95)return;
 const tw=S.g.moving;
 const joints=[[[0,0,.867],[0,0,1.051]],[[0,0,1.051],[0,0,1.197]],[[0,0,1.197],[0,0,1.318]],[[0,0,1.318],[0,0,1.422]],[[0,0,1.422],[0,.021,1.547]]];
 for(let d of [-1,1]){
    let collar=[.146*d,-.02,1.300],elbow=[.215*d,-.051,1.052],wrist=[.291*d,-.034,.815];
    joints.push([[0,0,1.318],collar],[collar,elbow],[elbow,wrist],[wrist,[.328*d,-.021,.668]]);
    const hip=[.086*d,.011,.857],knee=[.088*d,.010,.451],ankle=[.088*d,.005,.075];
    joints.push([[0,0,.867],hip],[hip,knee],[knee,ankle],[ankle,[d*.088,.163,.026]])
 }
 c.save();glow(c,22);
 for(let i=0;i<joints.length;i++){
   let [a,b]=joints[i].map(p=>project(S,p));
   let j=i<5?i:5+(i-5)%8;
   let f=s(30.78+j*.081,30.98+j*.081,t);
   if(!f)continue;
   c.save();c.globalAlpha*=f*(1.-s(32.08,32.45,t));
   c.translate(a[0],a[1]);c.rotate(atan2(b[1]-a[1],b[0]-a[0]));
   let distance=hypot(b[0]-a[0],b[1]-a[1])*f,h=min(12.,distance*.084);
   c.beginPath();c.moveTo(0,0);c.lineTo(distance*.25,h);c.lineTo(distance,0);c.lineTo(distance*.25,-h);c.closePath();
   c.fillStyle='#ffc779';c.fill();c.strokeStyle='#fff0c8';c.lineWidth=1.15;c.stroke();
   point(c,0,0,4.45,'#ffefbd');c.restore()
 }
 c.restore()
}

function filmCode(c,S,d){
 const t=S.t;
 let show=spec=>card(c,spec,t);
 const chosen=(file,indices)=>indices.map(i=>d.code[file][i-1].trim().replace(/ {2,}/g,' '));
 const list=(file,a,b)=>chosen(file,Array.from({length:b-a+1},(_,i)=>i+a));
 const tuple=q=>q.map(x=>Number(x).toFixed(Number.isInteger(x)?0:1).padStart(5)).join(', ');
 if(t<2.57)show({file:'Examples/Courier.h',start:.39,stop:2.36,from:26,rate:6.2,em:36,x:143,y:476,
     lines:['Courier recipe;','recipe.body.heightMm = 1623;','recipe.body.spanMm   = 1622;','actor.prepare(recipe, jobs);','actor.pose(0.0f);']});
 if(t>=2.36&&t<5.66){
    let rows=d.code['Figure.cpp'].slice(281,289).join(' ').match(/\{[\d,.f\-]+\}/g).slice(0,14);
    let values=rows.map(r=>r.slice(1,-1).split(',').map(q=>Number.parseFloat(q)));
    let lines=['Station q = at({',...values.map(x=>'   { '+tuple(x)+' },'),' }, float(i)/low);'];
    let time=(t-2.43)*5.86,head=clamp(floor(time)-6,0,lines.length-7);
    let card=show({file:'CoreLib/src/Figure.cpp',start:2.36,stop:5.51,from:282,lines:lines.slice(0,7+head),em:30.5,scroll:head,rate:head?0:5.86,keep:true});
    if(card)for(let i=0;i<values.length;i++){
       const step=2.772+i*.165,k=(t-step)/.561;
       let e=values[i],p=project(S,[0,-e[2]*.001,e[0]*.001]);
       trajectory(c,tuple(e).trim().replace(/ /g,''),723,card.top+(Math.min(i+1,6)+.1)*card.unit,p[0],p[1],k,i)
    }
 }
 if(t>=5.51&&t<7.71){
    let arm=t<6.62,file='Figure.cpp',a=arm?330:445;
    let rows=list(file,a,a+4).join('').match(/\{[\d,.f\-]+\}/g);
    let lines=[arm?'Station arm[] = {':'Station leg[] = {',...rows.slice(0,6).map(x=>'    '+x+','),'};'];
    show({file:'CoreLib/src/'+file,start:arm?5.51:6.54,stop:arm?6.62:7.57,from:a,lines,rate:12.04,em:31})
 }
 if(t>=7.57&&t<9.1){
    let q=list('Bust.h',20,25).join('').match(/row\([^)]*\)/g);
    show({file:'Examples/Bust.h',start:7.57,stop:8.97,from:20,lines:['g.loft(0, {',...q.slice(0,6).map(l=>'    '+l+','),'}, 392, 7);'],rate:8.3,em:31})
 }
 if(t>=8.97&&t<11.36){
    show({file:'CoreLib/src/Figure.cpp',start:8.97,stop:11.27,from:860,rate:4.98,em:34.3,
       lines:['lowerBody();','for (float s : {-1.f, 1.f}) {','    if (f.dressed) arm(s);','    hand(s);','    feet(s);','}','if (f.dressed) coat();']})
 }
 if(t>=11.27&&t<13.59){
    let first=Math.max(0,floor((t-11.32)*12)),list=d.guides.slice(first,first+7);
    const lines=list.map((g,i)=>' { '+g[5].map(n=>Number(n).toFixed(1).padStart(6)).join(', ')+' },');
    show({file:'CourierHair.h   /   guides.mm',start:11.27,stop:13.43,from:1+first,lines,em:29.3});
    for(let j=0;j<22;j++){
       let elapsed=t-11.32-j*.086,h=d.guides[j],p=project(S,h[6].map(v=>v*.001));
       trajectory(c,h[5].map(n=>(+n).toFixed(1)).join(', '),633,463+(j%4)*48,p[0],p[1],elapsed/.57,j+8)
    }
 }
 if(t>=13.42&&t<14.91)show({file:'Examples/CourierHair.h',start:13.43,stop:14.74,from:74,rate:6.2,em:30,
    lines:['float family = floor((x + .99f)*3.f);','float bend  = sin(2.28f*family + .54f);','float twist = cos(2.28f*family + .54f);','float sway  = 1.29f*j + 1.06f*x','            + 1.11f*bend;']});
 if(t>=14.7&&t<16.98){
   c.save();c.globalAlpha=.65*(s(15.39,15.68,t)-s(16.3,16.76,t));c.fillStyle='#3563a7';
   c.fillRect(77,532,670,53);c.fillRect(77,585,453,53);c.restore();
   show({file:'CoreLib/src/Capelet.cpp',start:14.74,stop:16.83,from:189,lines:[
    'auto panel = sheet(p, baseCloth,','    57, 48,','    [&](float u, float v) {','        return at(p, u, v);','    }, 2.4f);','return stitch(panel, u, v, 1.45f);'],em:31,rate:7.81});
 }
 if(t>=16.8&&t<18.84){
    let v=S.tail.toFixed(3)+'f';
    show({file:'Examples/CourierHair.h',start:16.83,stop:18.68,from:77,em:35.5,edit:v,
      lines:['float lengthScale = '+v+';','auto fall = [&](float drop) {','    return 41.51f - drop*lengthScale;','};']});
    if(t>16.9&&t<18.71)cursor(c,507+(S.tail-1.)*285,475+13*sin((t-17.)*4.))
 }
 if(t>=18.7&&t<21.41){
   let rows=d.hem.map(([u,z])=>(z-S.hem*s(1.13,.672,z)).toFixed(3));
   show({file:'actor.vert.glsl   /   hem',start:18.68,stop:21.16,from:65,edit:n=>rows[n-1],em:33,lines:[
     'vec2 hem[] = vec2[](',...rows.map((n,i)=>'    vec2('+(i/4).toFixed(2)+',  '+n+')'+(i===4?'':',')),');']});
   if(t>18.87&&t<21.06)cursor(c,443+S.hem*526,440+s(19.36,20.28,t)*159)
 }
 if(t>=21.16&&t<24.61){
    let n=S.key.map(x=>x.toFixed(2));
    show({file:'timeline.js   /   key',start:21.16,stop:24.47,from:101,y:383,em:33.3,lines:['const key = ['+n.join(', ')+'];']});
    show({file:'actor.frag.glsl',start:21.53,stop:24.47,from:76,em:28.7,y:648,rate:5.2,lines:[
      'float nd = dot(n, key);','float lambert = clamp(.43 + .545*nd','                     + .17*n.z, 0., 1.);',
      'vec3 base = pigment * mix(shade, lit, tone);','c = mix(clay, base, ramp(-.032,.02,sweep));']});
    if(t>22.54&&t<24.59){
       const h=s(22.55,22.87,t)-s(24.23,24.53,t);let x=1470+313*S.key[0],y=96+65*S.key[1];
       c.save();c.globalAlpha=h;c.translate(x,y);c.rotate(atan2(573-y,1300-x));
       const g=c.createLinearGradient(0,0,603,0);g.addColorStop(0,'rgba(255,225,151,.38)');g.addColorStop(.85,'rgba(255,233,188,.054)');g.addColorStop(1,'rgba(255,237,215,0)');
       c.beginPath();c.moveTo(0,-12);c.lineTo(651,-202);c.lineTo(651,202);c.lineTo(0,12);c.closePath();c.fillStyle=g;c.fill();
       c.fillStyle='#262934';c.fillRect(-83,-17,74,34);c.fillStyle='#9a713e';c.fillRect(-39,-18,6,36);
       c.fillStyle='#43444c';c.fillRect(-21,-22,20,44);
       c.fillStyle='#f9d188';c.fillRect(-9,-23,4,46);glow(c,23);c.fillStyle='#fff9d4';c.fillRect(0,-20,6,40);c.restore()
    }
 }
 if(t>=24.47&&t<26.31){
   show({file:'CoreLib/src/Capelet.cpp',start:24.47,stop:26.17,from:121,y:330,em:26.4,rate:6.3,lines:[
    'P stitch(Face surface, float u, float v,','         float rise) const {','    float x = sat(u)*surface.nx;','    float y = sat(v)*surface.ny;','    int i = min(int(x), surface.nx - 1);','    int j = min(int(y), surface.ny - 1);','    x -= i;  y -= j;']});
 }
 if(t>=26.17&&t<27.61){
   show({file:'PortraitProfile.h',start:26.17,stop:27.4,from:74,em:27.6,rate:7.28,width:730,lines:[
    'float browHeight(float x) const {','    float t = browFraction(x);','    float peak = bell((t-.619f)/.415f);','    return eyeZ + scale * (1.594f','      + .211f*t + .308f*peak','      - .302f*smooth((t-.68f)/.387f)','      + arch*peak);','}']})
 }
 if(t>=27.4&&t<30.17){
    let toggle=t>28.65&&t<29.19;
    const v=toggle?'.829':'.436';
    show({file:'actor.frag.glsl   /   iris',start:27.4,stop:30.13,em:25.5,from:34,width:695,rate:7.75,edit:v,lines:[
     'float r = length(off);','float a = atan(off.y, off.x);','float ray = sin(39.*twist + 1.49*r);',
     'vec3 root = vec3('+(toggle?'.039,.172,.248':'.235,.102,.075')+');','vec3 edge = vec3('+(toggle?'.106,.829,.710':'.850,.436,.177')+');',
     'vec3 c = mix(root, edge, light);','c += spark * vec3(.98,.96,.97);']});
 }
 if(t>=30.63&&t<32.58){
    const vals=['hip      = {  82,  19,  858 };','ribs     = {   0,   0, 1197 };','shoulder = { 151, -14, 1303 };','elbow    = { 403, -14, 1303 };','wrist    = { 646, -16, 1306 };','knee     = {  88,  14,  450 };','ankle    = {  88,   5,   74 };'];
    show({file:'actor.vert.glsl   /   bind pose · mm',start:30.63,stop:32.31,from:89,em:32,rate:6.9,lines:vals.map(v=>'vec3 '+v)});
    [[.15,0,1.3],[.224,-.035,1.057],[.271,0,.807],[.08,0,.459],[.09,0,.08]].forEach((v,i)=>{
       const p=project(S,v);trajectory(c,vals[i+2].split('=')[1],691,478+i*51,p[0],p[1],(t-30.97-i*.142)/.548,i)
    })
 }
 if(t>=32.31&&t<38.91){
    let g=S.g,u=g.run;
    show({file:'timeline.js   /   stride',start:32.31,stop:38.89,from:12,em:33.5,rate:5.1,lines:[
       'const gait = {','    speed:   '+g.velocity.toFixed(2)+',    // m/s',
       '    cycle:   '+(1/(.92+1.01*u)).toFixed(3)+',','    stance:  '+(.603-.22*u).toFixed(3)+',','    knee:    ['+[g.A,g.B].map(v=>(Math.round((v[0]-v[1])/rad)+'').padStart(3)).join(', ')+'],',
       '    swing:   ['+g.armL[1].toFixed(2)+', '+g.armR[1].toFixed(2)+'],','    lean:    '+(g.lean/rad).toFixed(2),' };']})
 }
}

const canvas=(w,h)=>{let a=document.createElement('canvas');a.width=w;a.height=h;return a};
const flecks=canvas(274,154).getContext('2d',{willReadFrequently:true});
function release(c,S,scene){
 let t=S.t;
 flecks.drawImage(scene,0,0,274,154);
 const pixels=flecks.getImageData(0,0,274,154).data;
 const letters='0123456789.#()*{}+/-';
 c.save();c.font=mono(10.6);c.textBaseline='middle';c.textAlign='center';
 for(let y=5;y<150;y++)for(let x=96;x<=179;x++){
    let i=x+y*274;
    let [r,g,b]=[pixels[4*i],pixels[4*i+1],pixels[4*i+2]];
    if((r<47&&g<49&&b<49)||abs(x-137)>22&&Math.max(r,g,b)<81)continue;
    const seed=rnd(i),lag=(1-y/154)*.425+seed*.162;
    let k=s(lag,lag+.95,t);
    if(k>.99)continue;

    const line=floor(rnd(i+761)*5);
    const qty=[15,28,25,26,17][line];
    const px=bez(x*7.006,x*6.9+433*(seed-.26),1005+338*(rnd(i+190)-.41),142+floor(rnd(i+319)*qty)*21.64,k);
    const py=bez(y*7.01,y*5.37-108*seed,175+randWave(i,137)+161*line,350+line*63,k);
    c.fillStyle='rgb('+floor(63+r*1.03)+' '+floor(65+g*1.035)+' '+floor(74+b*1.037)+')';
    c.globalAlpha=.995*(1.-s(.55,1.,k));
    c.fillText(letters[floor(rnd(i*17)*letters.length)],px,py)
 }
 c.restore()
}
function randWave(i,r){return (rnd(i*17.8)-.5)*r}
function eyeDiagram(c,S){
 const t=S.t;if(t<26.17||t>28.48)return;
 c.save();glow(c,16);
 for(let j=0;j<2;j++){
    let k=s(26.36+j*.43,27.037+j*.39,t);
    let a=1.-s(26.916+j*.536,27.33+j*.48,t);
    c.save();c.globalAlpha*=a;
    const h=[];
    for(let i=0;i<=28*k;i++){
       let p=i/28,dx=(p*2-1);
       let x=.029+(j?.0148:.0193)*dx;
       let y=(j?.089:.086)-.0089*dx*dx-.0047*dx;
       let z=j?1.5191+(-.00437+.00486*p)+.00702*pow(max(.0001,4*p*(1-p)),.93)*(1.2-.4*p):1.5344+.00358*Math.exp(-(((p-.625)/.4)**2))-.0031*s(.68,1,p);
       let point=project(S,[x,y,z]);h.push(point);
    }
    for(let i=1;i<h.length;i++)segment(c,...h[i-1].slice(0,2),...h[i].slice(0,2),gold,2.6);
    for(let i=0;i<h.length;i+=3)point(c,h[i][0],h[i][1],5.3,'#ffb339');
    c.restore()
 }
 c.restore()
}
function trails(c,S){
 const {g,t}=S;
 if(t<34.28||t>38.8)return;
 const fade=s(34.28,34.86,t)-s(38.18,38.78,t);
 c.save();c.globalAlpha=.73*fade;glow(c,9);
 for(let j=0;j<2;j++){
   let start=-.888,end=1.106;
   let phase=g.phase+(j?.5:0),stride=.546+.044*g.run,stance=.603-.22*g.run,period=stride/stance;
   for(let i=floor(phase)-3;i<=floor(phase)+2;i++){
      let y=(i-phase)*period+stride*.5+.031;
      if(y<start-.41||y>end+.12)continue;
      let last=null;
      for(let k=0;k<=42;k++){
         let u=k/42,v=y+u*period;
         if(v<start||v>end)continue;
         let lift=sin(Math.PI*clamp((u-stance)/(1-stance)))**2;
         let a=project(S,[j?.089:-.089,v,.002+lift*(.105+.142*g.run)]);
         if(last)segment(c,...last.slice(0,2),...a.slice(0,2),'#fbc963',2.);
         last=a
      }
      const p=project(S,[j?.089:-.089,y,.0]);
      c.save();c.globalAlpha*=max(0.,1.-abs(y)/1.14);c.strokeStyle='#ffbc61';c.beginPath();c.ellipse(p[0],p[1],47,8,.005,0,TAU);c.stroke();point(c,p[0],p[1],4);c.restore()
   }
 }
 c.restore()
}
const small=canvas(480,270),fx=small.getContext('2d');
export function overlay(c,S,d,scene){
 const t=S.t;
 if(t<1.8)release(c,S,scene);
 if(t>2.28&&t<9.3)contours(c,S,d);
 flowingHair(c,S,d);boneRig(c,S);eyeDiagram(c,S);trails(c,S);
 // Bloom the luminous geometry before drawing type, keeping the editor crisp.
 if(t>41.91||t>2.61&&t<20.98||t>30.59&&t<32.47){
    fx.drawImage(c.canvas,0,0,480,270);
    c.save();c.globalAlpha=t>41.91?.105:.082;c.globalCompositeOperation='screen';
    c.filter='blur(10px)';c.drawImage(small,0,0,1920,1080);c.restore()
 }
 stitches(c,S,d);filmCode(c,S,d)
}

function stitches(c,S,d){
 const t=S.t;
 if(t<24.5||t>26.26)return;
 const a=s(24.53,24.76,t)*(1.-s(26.02,26.23,t));
 c.save();c.globalAlpha*=a;
 const progress=clamp((t-24.84)/1.192);
 const pts=d.embroidery;
 let cue=0;
 for(let i=0;i<pts.length;i++){
    const [x,y,z]=pts[i],u=(228-x)/456;
    const left=439-1.267*x,top=557+(1406-z)*1.081;
    const dist=progress-u;
    c.fillStyle=dist<=0?'#927c5e':'#ffe1a1';c.fillRect(left,top,2.7,2.7);
    if(dist>-.059&&dist<0.&&i%7===0){
       let k=1+dist/.059;
       let theta=-Math.sign(x)*.60*s(104,238,abs(x))*s(962,1233,z);
       let xx=(x-130*Math.sign(x)),zz=z-1304;
       let p=project(S,[(xx*cos(theta)-zz*sin(theta)+130*Math.sign(x))*.001,
          y*.001,(1304+xx*sin(theta)+zz*cos(theta))*.001]);
       let b=bez(left,801,840,p[0],k),v=bez(top,top-24,p[1]+38,p[1],k);
       if(!cue){c.save();c.globalAlpha*=.35;arc(c,left,top,p[0],p[1],[801,top-24],[840,p[1]+38],gold,1.37);c.restore();cue=1}
       c.save();glow(c,11);point(c,b,v,2.7);c.restore()
    }
 }
 c.restore()
}
