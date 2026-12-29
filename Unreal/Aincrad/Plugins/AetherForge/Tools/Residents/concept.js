// Immutable design sheets. Keep the original orientation, in particular
// the smith's left-facing profile. The three drawings are discrete views.
import {project} from './field.js';
const sheets={
 A01:[140,115,192,402,115,682,115],A02:[143,114,181,417,114,695,114],
 A03:[137,123,178,404,123,675,122],A04:[139,102,178,405,104,694,102],
 K01:[139,100,175,334,99,525,99],K02:[146,109,179,398,109,666,108],
 K03:[139,100,181,392,100,681,100],K04:[147,101,180,411,101,690,101]
};
export function direction(code){return code==='K01'?-1:1}
export function nearest(yaw){
 let a=Math.abs(yaw%360);if(a>180)a=360-a;
 return a<22?0:a<67?1:2
}
export async function artwork(code,layer,measure){
 const img=new Image();
 img.src='/residents/art/'+code+'/'+layer;await img.decode();
 // The measured eye and chin landmarks use 724 px panels. A sheet may
 // end a pixel short after export (the smith's rightmost column).
 const cell=724;
 if(img.naturalHeight!==cell||Math.abs(img.naturalWidth-cell*3)>1)throw Error('原画三视图尺寸不符');
 const hair=layer==='full',sign=direction(code);
 const [cx,ey,tip,mm,obx,oby,sideX,sideY,proj]=measure;
 const [x0,y0,b0,x1,y1,nose,y2]=sheets[code];
 const px=hair?mm*(tip-ey)/((b0-y0)*3):mm;
 const views=hair?[[x0*3,y0*3],[x1*3-724,y1*3],
             [nose*3-1448-sign*proj/px,y2*3]]:
             [[cx,ey],[obx-724,oby],[sideX-1448-sign*proj/mm,sideY]];
 return {
    name:hair?'带发原画':'无发推定图',
    dispose(){img.src=''},
    draw(ctx,camera,actor,ox,oy,w,h){
       const i=nearest(camera.yaw*180/Math.PI);
       const [x,y]=views[i],scale=px*.001*h/camera.span;
       const [u,v]=project(camera,actor,actor.anchor.map(a=>a*1000),w,h);
       const width=Math.min(cell,img.naturalWidth-i*cell);
       ctx.save();ctx.beginPath();ctx.rect(ox,oy,w,h);ctx.clip();
       ctx.fillStyle='#e6e8ec';ctx.fillRect(ox,oy,w,h);
       ctx.imageSmoothingQuality='high';
       ctx.drawImage(img,i*cell,0,width,cell,ox+u-x*scale,oy+v-y*scale,width*scale,cell*scale);
       ctx.fillStyle='#95a7a298';ctx.fillRect(ox,oy,1,h);ctx.restore();
       return ['正面','斜面','侧面'][i]
    }
 }
}
