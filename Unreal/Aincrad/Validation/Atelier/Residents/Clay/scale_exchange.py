"""Write independent, metre-scale GLBs and measurement records for the shared 3D scale GM."""
import argparse, json, os
from pathlib import Path
import numpy as np
from atelier import gl
from hair_sculpt import load_arrays

def bounds(path,include_outfit=False):
    lo=[];hi=[]
    for name,a,t in load_arrays(path):
        if name.startswith('Outfit.') and not include_outfit:continue
        v=a['POSITION'].astype(float)*1000
        assert np.isfinite(v).all() and t.max()<len(v) and len(t)%3==0
        assert np.isfinite(a['NORMAL']).all() and len(a['NORMAL'])==len(v)
        lo.append(v.min(0));hi.append(v.max(0))
    return dict(min=np.min(lo,0).tolist(),max=np.max(hi,0).tolist())

def save_index(folder,items):
    assert len(set(item['id'] for item in items))==len(items)
    for item in items:
        b=item['boundsMm']
        assert abs(b['min'][1])<.01 and abs(b['max'][1]-item['topMm'])<.01
        assert item['heightMm']<=item['topMm'] and item['heightMm']>0.
    data=dict(version=1,units='m',items=items)
    dest=folder/'index.json'
    tmp=dest.with_suffix('.json.tmp')
    tmp.write_text(json.dumps(data,ensure_ascii=False,allow_nan=False,indent=2)+'\n',encoding='utf-8')
    os.replace(tmp,dest)

def boar(source,dest):
    dest.mkdir(parents=True,exist_ok=True)
    data=np.fromfile(source,dtype='<f8')
    assert len(data)%9==3,'Rebuild boar data with the current BoarScale.cpp'
    points=data[3:].reshape(-1,3)
    floor=points[:,2].min()
    points[:,2]-=floor
    # Retain every triangle of the standing game model. Its double-sided pelt
    # and fine bristles use mixed winding. Orient connected shells coherently.
    v,f=np.unique(points.astype('f'),axis=0,return_inverse=True)
    f=f.reshape(-1,3)
    f=orient(v,f)
    n=gl.vertex_normal(v.astype(float),f)
    gl.OUT=dest
    doc=gl.Doc('Bristleback | idle')
    attrs=dict(POSITION=doc.acc(gl.rot(v),bounds=True),NORMAL=doc.acc(gl.rot(n)))
    p=dict(attributes=attrs,indices=doc.acc(f.astype('<u4').ravel(),'SCALAR',34963),
           material=doc.mat('Porcelain grey',.79))
    idx=doc.add('meshes',dict(name='Boar',primitives=[p]))
    doc.node('Boar',mesh=idx)
    doc.save('Boar.tmp')
    tmp=dest/'Boar.tmp.glb'
    b=bounds(tmp)
    os.replace(tmp,dest/'Boar.glb')
    shoulder=float(data[2]-floor)*1000
    mark=np.array([data[0],data[2]-floor,-data[1]])*1000
    off=np.min(np.linalg.norm(gl.rot(v).astype(float)*1000-mark,axis=1))
    print('withers nearest point (mm)',float(off))
    item=dict(id='Boar',name='野猪',kind='wildlife',pose='stand',glb='Boar.glb',heightMm=shoulder,
        topMm=b['max'][1],shoulderMm=shoulder,headMm=None,handMm=None,spanMm=None,
        lengthMm=b['max'][2]-b['min'][2],boundsMm=b)
    if off>5.:raise ValueError(f'Boar withers are {off:.3f} mm from the sampled mesh')
    item['shoulderPointMm']=mark.tolist()
    save_index(dest,[item])
    print(item)

def orient(v,f):
    from collections import defaultdict
    edges=defaultdict(list)
    for k,(i,j,r) in enumerate(f.tolist()):
        for a,b in ((i,j),(j,r),(r,i)):
            edges[min(a,b),max(a,b)].append((k,1 if a<b else -1))
    adj=[[] for _ in f]
    for pairs in edges.values():
        if len(pairs)==2:
            (a,na),(b,nb)=pairs
            adj[a].append((b,-na*nb));adj[b].append((a,-na*nb))
    xyz=v[f].astype(float)
    c=xyz.mean(1);cross=np.cross(xyz[:,1]-xyz[:,0],xyz[:,2]-xyz[:,0])
    sign=np.zeros(len(f),'i')
    for i in range(len(f)):
        if sign[i]:continue
        ids=[i];sign[i]=1
        for k in ids:
            for j,d in adj[k]:
                if sign[j]==0:
                    sign[j]=sign[k]*d;ids.append(j)
        q=np.array(ids)
        centre=c[q].mean(0) if len(q)>12 else [0,0,.56]
        if ((c[q]-centre)*cross[q]*sign[q,None]).sum()<0:sign[q]*=-1
    out=f.copy()
    out[sign<0]=f[sign<0,::-1]
    return out

if __name__=='__main__':
    a=argparse.ArgumentParser()
    a.add_argument('gm',type=Path)
    a.add_argument('--boar',type=Path)
    args=a.parse_args()
    if args.boar:boar(args.boar,args.gm/'wildlife')
