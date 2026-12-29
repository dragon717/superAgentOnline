from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).parent))
from inspect_mesh import read
import numpy as np
from mathutils.bvhtree import BVHTree
for arg in sys.argv[sys.argv.index('--')+1:]:
    f=Path(arg);data=read(f)
    for name in ['Head','Body','Clothes.Shirt','Clothes.Breeches']:
        if name not in data:continue
        v,t,n=data[name];b=BVHTree.FromPolygons(v.tolist(),t.tolist(),all_triangles=True)
        a=b.overlap(b)
        ids=np.unique([i for i,j in a if i!=j and set(t[i]).isdisjoint(t[j])]).astype(int)
        result=v[t[ids]].reshape(-1,3)
        if len(result):
            print(f.parent.parent.name,f.name,name,len(ids),result.min(0).astype(int),result.max(0).astype(int),flush=True)
        else:print(f.parent.parent.name,f.name,name,'clear')
