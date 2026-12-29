"""Correct folded skin on the grey study using actual non-local triangle pairs.
Runs in a factory Blender subprocess. Delta stored in the new batch, no changes
to the input heads or to the separate master assets."""
from mathutils.bvhtree import BVHTree
from pathlib import Path
import sys
import numpy as np
def solve(file):
    src=np.load(file)
    xyz=src['v'].copy();tri=src['f']
    offset=src['o']
    valid=xyz[tri].mean(axis=1)-offset
    cut=(abs(valid[:,0])<78)&(valid[:,1]>-35)&(valid[:,2]>-82)&(valid[:,2]<56)
    t=tri[cut]
    a=t.ravel();b=t[:,[1,2,0]].ravel()
    deg=np.maximum(1.,np.bincount(np.r_[a,b],minlength=len(xyz)))
    def neighbours(q):
        return (np.bincount(a,q[b],minlength=len(q))+np.bincount(b,q[a],minlength=len(q)))/deg
    def smooth(q):return np.stack([neighbours(k) for k in q.T],axis=1)
    def intersect(v):
        tree=BVHTree.FromPolygons(v.tolist(),t.tolist(),all_triangles=True)
        pairs=np.array([(i,j) for i,j in tree.overlap(tree) if i<j and set(t[i]).isdisjoint(t[j])],int).reshape(-1,2)
        return pairs
    def normal(q):
        return q/np.maximum(np.linalg.norm(q,axis=1,keepdims=True),1.e-12)
    best=xyz.copy();fewest=100000;log=[]
    for it in range(65):
        fail=intersect(xyz);log.append(len(fail))
        if len(fail)<fewest:best=xyz.copy();fewest=len(fail)
        if not len(fail):break
        # Dense folds on the lip returns and eyelid margins require tiny local
        # moves. Separate opposing sheets before the curvature fairing step.
        u,v,w=xyz[t].transpose(1,0,2)
        face=np.cross(v-u,w-u)
        nn=np.array([np.bincount(a,np.repeat(x,3),minlength=len(xyz)) for x in face.T]).T
        nn=normal(nn);nf=normal(face)
        oppose=np.sum(nf[fail[:,0]]*nf[fail[:,1]],axis=1)
        opposing=np.unique(t[fail[oppose<-.60].ravel()])
        mask=np.zeros(len(xyz));mask[np.unique(t[fail.ravel()])]=1.
        mask2=np.zeros(len(xyz));mask2[opposing]=1.
        for _ in range(2):
            mask=np.maximum(mask,neighbours(mask)*.91)
            mask2=np.maximum(mask2,neighbours(mask2)*.80)
        amount=np.minimum(.82,.39+it*.023)
        for _ in range(2):
            xyz+=(smooth(xyz)-xyz)*(amount*mask[:,None])
        xyz-=nn*(mask2*.041)[:,None]
    print(file.stem,'pairs',log[:9],'best',fewest,'max shift',round(float(np.max(np.linalg.norm(best-src['v'],axis=1))),4),flush=True)
    ids=np.flatnonzero(np.any(best!=src['v'],axis=1))
    np.savez_compressed(file.with_suffix('.delta.npz'),ids=ids,delta=best[ids]-src['v'][ids],input_hash=src['input_hash'],pairs=np.array(log))
if __name__=='__main__':
    for a in sys.argv[sys.argv.index('--')+1:]:solve(Path(a))
