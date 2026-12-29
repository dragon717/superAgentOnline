"""Write static measured meshes to the common NPC / wildlife scale inspector.
Blender model: X forward, Y left, Z up; glTF: +Y up, -Z forward, +X anatomical right.
No unit-size fits. Metadata describes the exact exported coordinates.
"""
import json,struct,os,sys,hashlib
from pathlib import Path
import numpy as np
from forms import normal,ROOT
R=ROOT
DIR=R/'ScaleGM'/'giants'
def encode_glb(filepath,meshes,origin=0.):
    tree=dict(asset=dict(version='2.0',generator='SAO / Tide Pass / measurement mesh'),accessors=[],bufferViews=[],nodes=[],scenes=[dict(nodes=[])],meshes=[],scene=0,materials=[])
    binary=bytearray();lo=[];hi=[];tags={}
    def add(k,v):
        tree[k].append(v)
        return len(tree[k])-1
    def attr(data,dtype,arity,fmt,bounds=False):
        d=np.ascontiguousarray(data,dtype=dtype)
        buf=add('bufferViews',dict(buffer=0,byteOffset=len(binary),byteLength=d.nbytes))
        binary.extend(d.tobytes());acc=dict(bufferView=buf,count=d.size//arity,componentType=fmt,type='VEC3' if arity==3 else 'SCALAR')
        if bounds:
            m=d.min(0);M=d.max(0);lo.append(m);hi.append(M);acc.update(min=m.tolist(),max=M.tolist())
        return add('accessors',acc)
    for name,v,f,n,ink in meshes:
        xyz=np.column_stack([-v[:,1],v[:,2]-origin,-v[:,0]])
        ns=np.column_stack([-n[:,1],n[:,2],-n[:,0]])
        # Mapping has determinant +1.
        if not np.isfinite(xyz).all() or not np.isfinite(ns).all() or f.max()>=len(v):raise ValueError(name)
        if ink not in tags:tags[ink]=add('materials',dict(name='Clay '+str(ink),doubleSided=True,pbrMetallicRoughness=dict(baseColorFactor=[float(ink)]*3+[1.],roughnessFactor=.78,metallicFactor=0.)))
        geom=dict(attributes=dict(POSITION=attr(xyz,'<f4',3,5126,True),NORMAL=attr(ns,'<f4',3,5126)),indices=attr(f.ravel(),'<u4',1,5125),material=tags[ink])
        node=add('nodes',dict(name=name,mesh=add('meshes',dict(name=name,primitives=[geom]))))
        tree['scenes'][0]['nodes'].append(node)
    tree['buffers']=[dict(byteLength=len(binary))]
    b=json.dumps(tree,ensure_ascii=False,separators=(',',':')).encode('utf8');b+=b' '*((-len(b))%4)
    p=filepath.with_suffix('.tmp')
    with p.open('wb') as out:
        out.write(struct.pack('<4s4I',b'glTF',2,28+len(b)+len(binary),len(b),0x4E4F534A));out.write(b)
        out.write(struct.pack('<II',len(binary),0x004E4942));out.write(binary)
    os.replace(p,filepath)
    return dict(min=(np.min(lo,0).astype(float)*1000).tolist(),max=(np.max(hi,0).astype(float)*1000).tolist())
def specimen(j,meshes,shoulder,origin,version,top_bare=None,preview=None):
    name=['巡行者','守滩兽'][j]
    code=['G01','G02'][j]
    file=DIR/(code+'.glb')
    box=encode_glb(file,meshes,origin);span=np.subtract(box['max'],box['min'])
    assert abs(box['min'][1])<.03
    data=dict(id=code,name=name,kind='giant',glb=file.name,pose='stand',
      heightMm=(shoulder-origin)*1000,shoulderMm=(shoulder-origin)*1000,topMm=box['max'][1],
      headMm=None,handMm=None,spanMm=None,widthMm=span[0],lengthMm=span[2],boundsMm=box,
      bodyTopMm=None if top_bare is None else (top_bare-origin)*1000,
      revision=version,topLabel=['塔尖','背棘'][j],triangles=sum(len(f) for _,v,f,n,c in meshes),sha256=hashlib.sha256(file.read_bytes()).hexdigest())
    if preview:
        p=DIR/(code+'-view.glb');encode_glb(p,preview,origin);data['previewGlb']=p.name
    return data
def publish(entries):
    dst=DIR/'index.json';tmp=dst.with_suffix('.json.tmp')
    tmp.write_text(json.dumps(dict(version=1,units='m',items=entries),indent=2,ensure_ascii=False,allow_nan=False)+'\n')
    os.replace(tmp,dst)
    for e in entries:print(e['name'],e['revision'],e['shoulderMm'],e['topMm'],e['lengthMm'])
