"""Audit chest-local cloth motion, then bake only the 13x13 neutral garment guides."""
from pathlib import Path
import argparse,hashlib,json,math
import numpy as np
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("clip",type=Path)
p.add_argument("paper",type=Path,help="676 rows of x y z paper-u paper-v mobility from the shared cut")
p.add_argument("out",type=Path)
p.add_argument("--header",type=Path)
args=p.parse_args()
target=args.out;target.mkdir(parents=True,exist_ok=True)
sha=hashlib.sha256(args.clip.read_bytes()).hexdigest()
paper=np.loadtxt(args.paper).reshape(4,13,13,6)
uv=paper[:,:,:,3:5]
def triangles(P):
 a,b,c,d=P[:,:-1,:-1],P[:,:-1,1:],P[:,1:,1:],P[:,1:,:-1]
 def area(x,y):
  if x.shape[-1]==2:return np.abs(x[...,0]*y[...,1]-x[...,1]*y[...,0])
  return np.linalg.norm(np.cross(x,y),axis=3)
 return .5*(area(b-a,c-a)+area(c-a,d-a))
S=triangles(uv);assert S.min()>0
def lengths(q):
 return [np.linalg.norm(a-b,axis=-1) for a,b in ((q[:,:,1:],q[:,:,:-1]),(q[:,1:],q[:,:-1]),
             (q[:,1:,1:],q[:,:-1,:-1]),(q[:,1:,:-1],q[:,:-1,1:]))]
rest=lengths(uv)
samples=[];summ=[];local=[]
for idx,text in enumerate(args.clip.read_text().splitlines()):
 j=json.loads(text);M=np.array(j["axes"])
 assert j['frame']==idx and j['cols']==13 and j['rows']==13 and len(j['points'])==676
 assert np.max(np.abs(M@M.T-np.eye(3)))<1e-6 and np.linalg.det(M)>.9999
 q=((np.array(j['points'])-j['neck'])@M.T/j['scale']).reshape(4,13,13,3)
 assert np.all(np.isfinite(q))
 scale=j['scale']
 local.append(q)
 error=[(a/b-1)*100 for a,b in zip(lengths(q),rest)]
 area=100*triangles(q)/S
 seam=max(np.max(np.linalg.norm(q[a,:,c]-q[b,:,c],axis=1)) for a,b,c in ((0,1,12),(2,3,12),(1,3,0)))
 pin=(np.array(j['clasp'])-j['neck'])@M.T/scale
 clasp=max(np.linalg.norm(q[k,3,0]-pin)for k in (0,2))
 opening=np.linalg.norm(q[0,12,0]-q[2,12,0])*scale*1000
 stats=dict(frame=idx,t=j['time'],warp=error[1].max(),weft=error[0].max(),bias=max(e.max()for e in error[2:]),
            biasMin=min(e.min() for e in error[2:]),areaMin=area.min(),areaMax=area.max(),gap_mm=seam*scale*1000,
            clasp_mm=clasp*scale*1000,opening_mm=opening)
 samples.append(stats)
 if idx in (0,60,120,240):
  summ.append(stats);np.savetxt(target/f'pose{idx}.txt',q.reshape(-1,3)*1000,fmt='%.7f')
assert len(local)==241
rms=np.sqrt(np.mean(np.sum((np.diff(np.asarray(local[-31:]),axis=0)*1000*scale)**2,axis=-1)))
result=dict(sha256=sha,frames=len(samples),settledRmsMm=float(rms),checks=summ,
          extremes={k:float((min if k in ['biasMin','areaMin'] else max)(row[k] for row in samples))
                 for k in samples[0] if k not in ['frame','t']})
print(json.dumps(result['extremes']), 'rms',rms)
x=result['extremes']
assert x['gap_mm']<.01 and x['clasp_mm']<.01 and rms<.05
(target/'measurements.json').write_text(json.dumps(result,indent=2)+'\n')
if args.header:
 raw=np.round(local[0].reshape(-1,3)*100000).astype(int)
 assert abs(raw).max()<32768
 out=['#pragma once','// Static fitting guides. Positions from frame 0 in chest-local 0.01 mm.',
        '// Source SHA-256 '+sha,'namespace af::courier_pattern {','inline constexpr short Rest[676][3]={']
 for row in range(52):
  out.append('    '+','.join('{%d,%d,%d}'%tuple(r) for r in raw[row*13:row*13+13])+',')
 out.extend(['};','}'])
 args.header.write_text('\n'.join(out)+'\n')
