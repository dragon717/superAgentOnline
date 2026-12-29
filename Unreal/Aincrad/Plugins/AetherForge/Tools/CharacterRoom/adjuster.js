import {parameters} from './parameters.js';
export const inputs=parameters;
export const defaults=()=>Object.fromEntries(inputs.map(r=>[r[0],r[5]]));
export const sectionOf=Object.fromEntries(inputs.map(r=>[r[0],r[7]]));
export function valuesOf(r){
 const out=defaults();
 for(const [k,,lo,hi] of inputs){
    if(r[k]===undefined&&['jaw','pupil-mm','ear-scale','ear-out','brow-peak'].includes(k))continue;
    if(r[k]===undefined&&sectionOf[k]==='motion')continue;
    if(!Number.isFinite(r[k])||r[k]<lo||r[k]>hi)throw Error(k);
    out[k]=r[k];
 }
 let ratio=out['span-mm']/out['height-mm'];
 if(ratio<.86||ratio>1.15)throw Error('臂展');
 return out
}
