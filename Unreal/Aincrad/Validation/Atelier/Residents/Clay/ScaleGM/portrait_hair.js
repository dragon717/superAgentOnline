// Each lock stores a guide number and a continuous distance from root to tip.
// Main pass and shadow pass deliberately use the same transform.
const hairVertex=`
layout(location=5) in vec2 strand;
uniform highp sampler2D comb;
uniform bool moveLocks;
vec3 turned(vec4 q,vec3 p){
  return p+2.*cross(q.xyz,cross(q.xyz,p)+q.w*p);
}
vec3 groomed(vec3 p,inout vec3 n,inout vec3 t){
  if(!moveLocks||strand.x<.5)return p;
  float u=strand.y*(8./65535.);
  int a=min(7,int(u));
  float w=u-float(a);
  ivec2 at=ivec2(a*3,int(strand.x)-1);
  vec3 a0=texelFetch(comb,at,0).xyz,b0=texelFetchOffset(comb,at,0,ivec2(3,0)).xyz;
  vec3 da=texelFetchOffset(comb,at,0,ivec2(1,0)).xyz,db=texelFetchOffset(comb,at,0,ivec2(4,0)).xyz;
  vec4 qa=texelFetchOffset(comb,at,0,ivec2(2,0)),qb=texelFetchOffset(comb,at,0,ivec2(5,0));
  vec3 pa=p-lightOrigin-a0,pb=p-lightOrigin-b0;
  n=normalize(mix(turned(qa,n),turned(qb,n),w));
  t=mix(turned(qa,t),turned(qb,t),w);
  return p+mix(da+turned(qa,pa)-pa,db+turned(qb,pb)-pb,w);
}`;
function groomMesh(g,d,raw,at,info,parts){
 const count=info.guideCount,knots=d.guideKnots();
 if(knots!==9||info.knots!==knots||!Number.isInteger(count)||count<=0||count>d.guideCapacity())
   throw Error('请更新居民的发束数据');
 d.clearGuides();
 if(info.generator!=='AetherForge'||info.version!==2||info.parentOffset==null)throw Error('请发布 AF 居民数据');
 const links=new Float32Array(raw,at+info.parentOffset,count*2);
 const row=knots*3+3;
 const data=new Float32Array(raw,at+info.guideOffset,count*row);
 const cache=new Float32Array(d.memory.buffer,d.guideInput(),knots*3);
 for(let i=0;i<count;i++){
    const j=i*row;
    cache.set(data.subarray(j+3,j+row));
    if(d.addGuide(data[j],data[j+1],data[j+2])!==i)throw Error('发束分区错误');
    if(!Number.isInteger(links[2*i])||!d.parentGuide(i,links[2*i],links[2*i+1]))throw Error('发束父级错误');
 }
 for(const block of parts){
    const {record,p}=block;
    if(record.bindings==null)continue;
    const bind=new Uint16Array(raw,at+record.bindings,p.points*2);
    for(let i=0;i<bind.length;i+=2)if(bind[i]>count)throw Error('发束绑定超出范围');
    block.strands=bind;
 }
 function makeTexture(){
   const tex=g.createTexture();
   g.bindTexture(g.TEXTURE_2D,tex);
   g.texStorage2D(g.TEXTURE_2D,1,g.RGBA32F,knots*3,count);
   for(const k of [g.TEXTURE_MIN_FILTER,g.TEXTURE_MAG_FILTER])g.texParameteri(g.TEXTURE_2D,k,g.NEAREST);
   for(const k of [g.TEXTURE_WRAP_S,g.TEXTURE_WRAP_T])g.texParameteri(g.TEXTURE_2D,k,g.CLAMP_TO_EDGE);
   g.bindTexture(g.TEXTURE_2D,null);
   return tex;
 }
 const texture=makeTexture();
 const palette=new Float32Array(d.memory.buffer,d.guideTexture(),count*knots*12);
 let other=null,pair=null;
 function compare(next){
   pair=next;
   if(pair&&!other)other=makeTexture();
   if(!pair&&other){g.deleteTexture(other);other=null}
 }
 function sample(time,steps,restart,gain=1,upload=true){
   for(let bank=0;bank<(pair?2:1);bank++){
     const done=pair?d.solveTrial(time,steps,restart?1:0,gain,bank,pair.key,pair.values[bank])
                    :d.solveGuides(time,steps,restart?1:0,gain);
     if(done!==count)throw Error('发束计算错误');
     if(!upload)continue;
     g.bindTexture(g.TEXTURE_2D,bank?other:texture);
     g.texSubImage2D(g.TEXTURE_2D,0,0,0,knots*3,count,g.RGBA,g.FLOAT,palette);
     g.bindTexture(g.TEXTURE_2D,null);
   }
 }
 return {texture,get other(){return other},compare,sample,dispose(){
   g.deleteTexture(texture);if(other)g.deleteTexture(other);
 }};
}
