// Evaluate the exported glTF in joint space. A looping preview subtracts
// only forward root travel. The hip's lateral motion, tail and NeDO pins
// retain the transforms from the asset, including the two endpoint keys.
const mul4=(dst,out,a,ia,b,ib)=>{
 for(let c=0;c<4;c++)for(let r=0;r<4;r++){
   let v=0;
   for(let k=0;k<4;k++)v+=a[ia+4*k+r]*b[ib+4*c+k];
   dst[out+4*c+r]=v;
 }
};
function rigid(m,o,t,q){
 const [x,y,z,w]=q;
 m[o]=1-2*(y*y+z*z);m[o+1]=2*(x*y+z*w);m[o+2]=2*(x*z-y*w);m[o+3]=0;
 m[o+4]=2*(x*y-z*w);m[o+5]=1-2*(x*x+z*z);m[o+6]=2*(y*z+x*w);m[o+7]=0;
 m[o+8]=2*(x*z+y*w);m[o+9]=2*(y*z-x*w);m[o+10]=1-2*(x*x+y*y);m[o+11]=0;
 m[o+12]=t[0];m[o+13]=t[1];m[o+14]=t[2];m[o+15]=1;
}
function interpolate(a,k,u,n){
 const q=new Array(n);
 let sign=1;
 if(n===4){
   let d=0;
   for(let i=0;i<4;i++)d+=a[k*4+i]*a[k*4+4+i];
   if(d<0)sign=-1;
 }
 for(let i=0;i<n;i++)q[i]=a[k*n+i]*(1-u)+sign*u*a[k*n+n+i];
 if(n===4){
   const norm=Math.hypot(...q);
   if(norm<1e-7)throw Error('旋转数据无效');
   for(let i=0;i<4;i++)q[i]/=norm;
 }
 return q;
}
export function stride(gl,g,read){
 const fail=()=>{throw Error('步态的骨骼、权重或采样时间不完整')};
 const skin=g.skins?.[0],clip=g.animations?.[0],ids=skin?.joints;
 if(!ids||!ids.length||ids.length>1024||!clip?.samplers?.length||g.skins.length!==1)fail();
 const nodes=ids.map(i=>g.nodes[i]),n=ids.length,parent=new Int32Array(n).fill(-1);
 const bind=read(skin.inverseBindMatrices).slice();
 if(bind.length!==16*n||!bind.every(Number.isFinite))fail();
 const tracks=nodes.map(()=>({}));
 nodes.forEach((v,j)=>{
   if(ids[j]!==j||!v||v.mesh!=null||v.matrix||v.scale||v.rotation||v.translation?.length!==3||!v.translation.every(Number.isFinite))fail();
   for(const i of v.children||[]){
     if(i<=j||i>=n||parent[i]!==-1)fail();
     parent[i]=j;
   }
 });
 if(parent.slice(1).some(p=>p<0)||g.nodes.slice(n).some(v=>v.skin!==0||v.scale||v.matrix||v.rotation||v.translation))fail();
 const clock=clip.samplers[0].input,times=read(clock).slice(),period=times.at(-1);
 if(times.length<2||times[0]!==0||times.some((v,i)=>!Number.isFinite(v)||(i&&v<=times[i-1])))fail();
 for(const {sampler,target} of clip.channels){
   const s=clip.samplers[sampler],track=tracks[target.node],name=target.path;
   if(!track||!['translation','rotation'].includes(name)||track[name]||s.input!==clock||s.interpolation!=='LINEAR')fail();
   const values=read(s.output).slice();
   if(values.length!==times.length*(name==='rotation'?4:3)||!values.every(Number.isFinite))fail();
   track[name]=values;
 }
 if(!tracks[0].translation)fail();
 for(const m of g.meshes)for(const p of m.primitives){
   const a=p.attributes,sz=g.accessors[a.POSITION].count;
   if(a.JOINTS_0==null||a.WEIGHTS_0==null)fail();
   let bones=read(a.JOINTS_0),wt=read(a.WEIGHTS_0);
   if(!(bones instanceof Uint16Array)||!(wt instanceof Float32Array)||bones.length!==4*sz||wt.length!==4*sz)fail();
   for(let j=0;j<wt.length;j+=4){
      let total=0;
      for(let i=j;i<j+4;i++){
        if(bones[i]>=n||wt[i]<0)fail();
        total+=wt[i];
      }
      if(!(Math.abs(1-total)<.00001))fail();
   }
 }
 const movement=tracks[0].translation;
 const course=[0,1,2].map(i=>movement[movement.length-3+i]-movement[i]);
 const rest=nodes.map(v=>v.translation),local=new Float32Array(16*n),world=new Float32Array(16*n),palette=new Float32Array(16*n);
 const texture=gl.createTexture();
 gl.activeTexture(gl.TEXTURE5);
 gl.bindTexture(gl.TEXTURE_2D,texture);
 gl.texStorage2D(gl.TEXTURE_2D,1,gl.RGBA32F,4,n);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
 gl.activeTexture(gl.TEXTURE0);
 return {
   period, joints:n,
   draw(seconds){
     const time=seconds%period;
     let k=0;
     while(k+2<times.length&&times[k+1]<=time)k++;
     const u=(time-times[k])/(times[k+1]-times[k]);
     for(let i=0;i<n;i++){
       const track=tracks[i];
       const move=track.translation?interpolate(track.translation,k,u,3):rest[i];
       if(!i)for(let j=0;j<3;j++)move[j]-=course[j]*time/period;
       const q=track.rotation?interpolate(track.rotation,k,u,4):[0,0,0,1];
       const offset=i*16;
       rigid(local,offset,move,q);
       if(!i)world.set(local.subarray(0,16));else mul4(world,offset,world,16*parent[i],local,offset);
       mul4(palette,offset,world,offset,bind,offset);
     }
     gl.activeTexture(gl.TEXTURE5);
     gl.bindTexture(gl.TEXTURE_2D,texture);
     gl.texSubImage2D(gl.TEXTURE_2D,0,0,0,4,n,gl.RGBA,gl.FLOAT,palette);
     gl.activeTexture(gl.TEXTURE0);
   },
   dispose(){gl.deleteTexture(texture)}
 };
}
