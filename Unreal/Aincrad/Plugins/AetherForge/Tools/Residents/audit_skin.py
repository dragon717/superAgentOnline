"""Run with Blender -b -P audit_skin.py -- /path/to/stage. No source model is modified."""
import numpy as np,sys,struct,json
from mathutils.bvhtree import BVHTree
from pathlib import Path
stage=Path(sys.argv[sys.argv.index('--')+1])
items=[]
for path in sorted(stage.glob('???/left-head.buf')):
 r=path.read_bytes();_,n,m,stride,*_=struct.unpack_from('<6I',r)
 q=1000*np.ndarray((n,3),buffer=r,dtype='<f4',offset=24,strides=(stride,4)).copy()
 tri=np.frombuffer(r,'<u4',m,24+n*stride).reshape(-1,3)
 label=np.arange(n)
 for _ in range(90):
    a=label[tri].min(1);new=label.copy()
    for j in range(3):np.minimum.at(new,label[tri[:,j]],a)
    new=new[new]
    if (new==label).all():break
    label=new
 t=tri[label[tri[:,0]]==0]
 assert len(t)>60000
 a=BVHTree.FromPolygons(q.tolist(),t.tolist(),all_triangles=True,epsilon=0)
 pairs=[(i,j) for i,j in a.overlap(a) if i<j and not set(t[i]).intersection(t[j])]
 where=[]
 if pairs:
    p=q[t[np.array(pairs)[:,0]]].mean(1)
    where=[p.min(0).round(2).tolist(),p.max(0).round(2).tolist()]
 edge=np.sort(np.concatenate([t[:,[0,1]],t[:,[1,2]],t[:,[2,0]]]),axis=1)
 _,frequency=np.unique(edge[:,0].astype(np.int64)*n+edge[:,1],return_counts=True)
 record=dict(id=path.parent.name,skin=int(len(t)),crossingPairs=len(pairs),edgeErrors=int(np.sum(frequency!=2)),where=where)
 print(json.dumps(record),flush=True);items.append(record)
assert len(items)==8
if any(q['crossingPairs'] or q['edgeErrors'] for q in items):sys.exit(1)
