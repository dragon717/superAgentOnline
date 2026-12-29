// The two editors share one face space (eye line, interocular distance and
// mouth width). Cosmetic masks are evaluated at undeformed bind positions,
// never at screen locations. No sex, character ID or camera condition selects
// a cosmetic or a grooming preset.
export const freshLook=()=>({
  on:false,opacity:.8,foundation:.31,sculpt:.23,blush:.25,brow:.17,eye:.26,lip:.37,
  sheen:.34,tone:0,brows:.88,lashes:.88,stubble:0,beardLength:.28,body:0,hairTint:0
});
const tones=[
  ['玫瑰茶',[.53,.121,.139],[.838,.211,.17]],
  ['蜜桃杏',[.64,.195,.113],[.91,.302,.173]],
  ['干玫瑰',[.445,.102,.152],[.729,.185,.212]]
];
const colors=[['原发色',null],['茶黑',[.029,.018,.016]],['暖栗',[.126,.059,.036]],['冷棕',[.064,.047,.045]],['霜灰',[.37,.363,.35]]];
const sliders=[
  ['opacity','总覆盖度'],['foundation','底妆'],['sculpt','修容与提亮'],['blush','腮红'],
  ['brow','眉妆'],['eye','眼妆'],['lip','唇妆'],['sheen','妆面光泽'],
  ['brows','眉毛浓度'],['lashes','睫毛浓度'],['stubble','胡须密度'],['beardLength','胡须长度'],['body','体毛密度']
];
export function appearanceControls(root,change,external=false){
  root.classList.add('appearance');
  root.innerHTML='<summary>妆容与毛发</summary><div class="lookOptions" role="group" aria-label="化妆状态"><button type="button" data-look="off">素颜</button><button type="button" data-look="on">清透裸妆</button></div><div class="cosmetics"></div><div class="groomControls"></div>';
  if(external)root.querySelector('.lookOptions').remove();
  let current=freshLook();
  const query=s=>root.querySelector(s);
  const add=(parent,k,c)=>{const label=document.createElement('label');label.dataset.channel=k;label.innerHTML=c;query(parent).append(label);return label};
  const menu=(k,name,items)=>name+'<select data-look-key="'+k+'" aria-label="'+name+'">'+items.map(([v],i)=>'<option value="'+i+'">'+v+'</option>').join('')+'</select>';
  add('.cosmetics','tone',menu('tone','唇颊配色',tones));
  add('.groomControls','hairTint',menu('hairTint','毛发色调',colors));
  for(let j=0;j<sliders.length;j++){
    let [k,label]=sliders[j];
    add(j<8?'.cosmetics':'.groomControls',k,label+'<output></output><input data-look-key="'+k+'" type="range" min="0" max="100" step="1" aria-label="'+label+'">')
  }
  const refresh=()=>{
    query('.cosmetics').hidden=!current.on;
    query('[data-channel=beardLength]').hidden=!current.stubble;
    for(let b of root.querySelectorAll('button'))b.setAttribute('aria-pressed',String((b.dataset.look==='on')===current.on));
    for(let item of root.querySelectorAll('[data-look-key]')){
      let k=item.dataset.lookKey,v=current[k];
      if(item.tagName==='SELECT')item.value=String(v);
      else {item.value=String(Math.round(v*100));item.previousElementSibling.value=item.value+'%'}
    }
  };
  root.addEventListener('click',e=>{
    if(!e.target.dataset.look)return;
    current.on=e.target.dataset.look==='on';refresh();change(current,true)
  });
  root.addEventListener('input',e=>{
    let k=e.target.dataset.lookKey;
    if(!k)return;
    current[k]=Number(e.target.value)/(e.target.tagName==='SELECT'?1:100);
    refresh();change(current,true,k);
  });
  refresh();
  return {select(x){current=x;refresh()},value:()=>current};
}
// All dye colours are linear. The eye and lip measurements are millimetres.
export function setAppearance(gl,program,data,eye=29.13,lip=-58.717,width=24.12){
  const l=k=>gl.getUniformLocation(program,k),d=data||freshLook();
  const strength=d.on?d.opacity:0;
  const tone=tones[d.tone]||tones[0],tint=colors[d.hairTint]?.[1];
  gl.uniform3f(l('lookDimensions'),eye,lip,width);
  gl.uniform4f(l('complexion'),strength*d.foundation,strength*d.sculpt,strength*d.blush,strength*d.sheen);
  gl.uniform4f(l('cosmetic'),strength*d.brow,strength*d.eye,strength*d.lip,strength);
  gl.uniform4f(l('grooming'),d.brows,d.lashes,d.stubble,d.body);
  gl.uniform1f(l('beardLength'),d.beardLength);
  gl.uniform3fv(l('lipColour'),tone[1]);gl.uniform3fv(l('cheekColour'),tone[2]);
  gl.uniform4fv(l('hairDye'),tint?[...tint,1]:[0,0,0,0]);
}
export const lookGLSL=`
uniform vec3 lookDimensions,lipColour,cheekColour;
uniform vec4 complexion,cosmetic,grooming,hairDye;
uniform float beardLength;
float fall(float d){return exp(-d*d);}
float spot(vec2 at,vec2 c,vec2 r){vec2 d=(at-c)/r;return exp(-dot(d,d));}
float follicleHash(vec2 a){
  vec3 p3=fract(vec3(a.xyx)*vec3(.1031,.1030,.0973));
  p3+=dot(p3,p3.yzx+33.33);
  return fract((p3.x+p3.y)*p3.z);
}
// Short shafts all grow from stable cells along the local grain. This is the
// close-cut shading layer; silhouette strands use the surface-rooted renderer.
float fuzz(vec2 p,float density,float len,float slope){
  p.x+=slope*p.y;
  vec2 tile=floor(p),uv=fract(p);
  float cover=0.;
  for(int j=0;j<3;j++){
    vec2 cell=tile+vec2(0.,float(j));
    float s=follicleHash(cell);
    if(s>=density)continue;
    float shift=.15+.69*follicleHash(cell+3.14);
    float v=follicleHash(cell+21.)-uv.y+float(j);
    float u=uv.x-shift+(.075+.133*s)*v;
    float t=v/max(.02,len*(.675+.647*s));
    cover=max(cover,(1.-smoothstep(.039,.129,abs(u)))*smoothstep(-.15,.08,t)*(1.-smoothstep(.42,1.,t)));
  }
  return cover;
}
vec3 tintHair(vec3 c){
  float l=dot(c,vec3(.23,.66,.11));
  return mix(c,hairDye.rgb*clamp(.68+l*5.,.65,1.54),hairDye.a);
}
vec3 applyLookAt(vec3 c,vec3 bind,int part,out float dew,float rootCover){
  dew=0.;
  float ex=lookDimensions.x,lip=lookDimensions.y,mouth=lookDimensions.z;
  vec2 xy=vec2(abs(bind.x)*29.13/ex,bind.z*(-58.72/lip));
  float x=xy.x,z=xy.y;
  float front=smoothstep(-38.,-4.,bind.y);
  if(part==3)return tintHair(c);
  if(part==6){
    bool brow=z>8.;
    float k=brow?grooming.x:grooming.y;
    vec3 dye=tintHair(c);
    if(brow)dye=mix(dye,vec3(.046,.023,.018),cosmetic.x*.65);
    return mix(vec3(.58,.341,.257),dye,clamp(k*1.14,0.,1.));
  }
  if(part!=1||front<=.001||z>89.||z< -104.)return c;
  float r=abs(bind.x)/mouth;
  float seal=lip+2.47*pow(min(1.,r),4.)-.38*fall(r/.24);
  float h=bind.z-seal;
  float lipLine=(1.-smoothstep(.92,1.06,r))*(1.-smoothstep(.64,1.13,abs(h)/max(.42,(h>0.?3.42:4.09)*(1.-r*r))));
  float cheek=spot(xy,vec2(39.,-19.),vec2(19.,10.));
  float brow=rootCover>=0.?rootCover:spot(xy,vec2(30.,18.2),vec2(18.,3.25));
  float orbital=spot(xy,vec2(29.,1.8),vec2(19.,8.));
  if(cosmetic.w>.0001){
    float mask=front*(1.-smoothstep(60.,78.,x))*(1.-smoothstep(67.,90.,z))*smoothstep(-99.,-77.,z);
    vec3 before=c;
    float lightness=dot(c,vec3(.22,.69,.09));
    // A thin skin tint keeps natural variation and does not change identity.
    vec3 tint=vec3(1.17,.892,.794)*lightness+vec3(.055,.044,.038);
    c=mix(c,tint,complexion.x*(1.-lipLine)*(.61-.27*orbital-.27*brow));
    float temple=spot(xy,vec2(57.,-26.),vec2(12.,28.));
    float bridge=spot(xy,vec2(0.,-16.),vec2(4.,14.));
    float cheekbone=spot(xy,vec2(37.,-11.),vec2(17.,5.7));
    float contour=.34*temple+.29*spot(xy,vec2(10.,-20.),vec2(4.,13.));
    c*=1.+complexion.y*(.23*bridge+.21*cheekbone-contour);
    c=mix(c,cheekColour,cheek*complexion.z*.51);
    c=mix(c,vec3(.112,.059,.043),brow*cosmetic.x*.73);
    float eyeCrease=spot(xy,vec2(31.,6.14),vec2(16.,4.8));
    float lowerLid=spot(xy,vec2(29.,-6.84),vec2(11.,1.67));
    c=mix(c,vec3(.395,.142,.094),eyeCrease*cosmetic.y*.67);
    c+=cosmetic.y*.109*lowerLid;
    float gradient=.39+.61*fall(r/.79)*fall(h/2.8);
    float opening=smoothstep(.21,.96,abs(h));
    c=mix(c,lipColour,lipLine*gradient*cosmetic.z*opening);
    c=mix(before,c,mask);
    dew=mask*complexion.w*(.25*bridge+.37*cheekbone+.78*lipLine*opening);
  }
  if(grooming.z>0.&&z< -25.){
    float moustache=spot(xy,vec2(12.,-51.7),vec2(13.1,4.31));
    float jaw=spot(xy,vec2(39.,-57.8),vec2(13.2,20.3));
    float chin=spot(xy,vec2(13.,-77.),vec2(22.,12.1));
    float beard=front*(1.-lipLine)*clamp(moustache+chin+jaw,0.,1.);
    float grain=fuzz(vec2(bind.x,z)*1.36,grooming.z,1.66*beardLength+.44,.17*sign(bind.x));
    c=mix(c,tintHair(vec3(.044,.022,.015)),beard*(.27*grooming.z+.72*grain));
  }
  return c;
}
vec3 applyLook(vec3 c,vec3 bind,int part,out float dew){
  return applyLookAt(c,bind,part,dew,-1.);
}
float bodyFuzz(vec3 worldMm){
  float x=abs(worldMm.x),h=worldMm.z;
  float forearm=smoothstep(290.,420.,x)*(1.-smoothstep(580.,648.,x));
  float leg=(1.-smoothstep(160.,202.,x))*smoothstep(77.,143.,h)*(1.-smoothstep(394.,520.,h));
  if(grooming.w<=0.||max(forearm,leg)<.001)return 0.;
  vec2 q=forearm>leg?vec2(worldMm.z+worldMm.y*.36,x):vec2(worldMm.x+worldMm.y*.63,h);
  return .76*max(forearm,leg)*fuzz(q*.94,grooming.w,1.91,.16*sign(worldMm.x));
}
`;
