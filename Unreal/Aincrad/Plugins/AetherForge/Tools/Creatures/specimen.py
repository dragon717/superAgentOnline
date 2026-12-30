"""AF mesh exchange: one independently skinned mesh for each body/gear region.
All geometry is in root space. Inverse bind matrices stay in metres."""
from pathlib import Path
import json,struct
import numpy as np

def gl(v):
    return np.asarray(v)[...,[0,2,1]]*np.array([1.,1.,-1.])

class Rig:
    def __init__(self):
        self.rest={};self.parent={}
    def joint(self,name,where,parent=None):
        if name in self.rest or (parent and parent not in self.rest):raise ValueError(name)
        self.rest[name]=np.asarray(where,float)
        self.parent[name]=parent
    def index(self,name):
        return list(self.rest).index(name)
    def root(self):
        return next(iter(self.rest))

def pack(path,regions,rig,scale,floor,description,*,skinned=True,clip=None):
    stream=bytearray()
    d=dict(asset={'version':'2.0','generator':'AetherForge / creature'},scene=0,scenes=[{'nodes':[]}],
           nodes=[],meshes=[],materials=[],accessors=[],bufferViews=[],extras=description)
    def add(key,val):
        d[key].append(val);return len(d[key])-1
    def accessor(a,t='VEC3',kind=5126,bounds=False):
        a=np.ascontiguousarray(a,dtype={5126:'<f4',5125:'<u4',5123:'<u2'}[kind])
        if not np.isfinite(a).all():raise ValueError('non-finite attribute')
        stream.extend(b'\0'*(-len(stream)%4))
        view=add('bufferViews',dict(buffer=0,byteOffset=len(stream),byteLength=a.nbytes))
        stream.extend(a.tobytes())
        spec=dict(bufferView=view,componentType=kind,count=len(a),type=t)
        if bounds:
            spec['min']=a.min(0).tolist()
            spec['max']=a.max(0).tolist()
        return add('accessors',spec)
    positions={}
    joint_nodes={}
    inverse=[]
    if skinned:
        for name,offset in rig.rest.items():
            parent=rig.parent[name]
            at=gl((offset-[0,0,floor])*scale)
            positions[name]=at
            local=at if parent is None else at-positions[parent]
            node=add('nodes',dict(name=name,translation=local.tolist()))
            joint_nodes[name]=node
            if parent:d['nodes'][joint_nodes[parent]].setdefault('children',[]).append(node)
            else:d['scenes'][0]['nodes'].append(node)
            matrix=np.eye(4);matrix[3,:3]=-at;inverse.append(matrix)
        d['skins']=[dict(skeleton=0,joints=list(joint_nodes.values()),inverseBindMatrices=accessor(np.array(inverse),'MAT4'))]
    if clip is not None:
        times,channels=clip
        anim=dict(name='Measured stride',samplers=[],channels=[])
        track=accessor(times[:,None],'SCALAR',bounds=True)
        for joint,key,values in channels:
            assert skinned and len(values)==len(times)
            idx=len(anim['samplers'])
            data=accessor(values,'VEC4' if key=='rotation' else 'VEC3')
            anim['samplers'].append(dict(input=track,output=data,interpolation='LINEAR'))
            anim['channels'].append(dict(sampler=idx,target=dict(node=joint_nodes[joint],path=key)))
        d['animations']=[anim]
    triples=[];triangles=0
    for name,material,points,faces,normals,srgb,ids,weight in regions:
        xyz=gl((points-[0,0,floor])*scale).astype('f')
        triples.append(np.array([xyz.min(0),xyz.max(0)]))
        if skinned:
            assert (ids>=0).all() and (ids<len(inverse)).all() and np.allclose(weight.sum(1),1.,atol=1.e-6)
        assert np.isfinite(xyz).all() and np.isfinite(normals).all() and faces.min()>=0 and faces.max()<len(xyz)
        assert np.linalg.norm(normals,axis=1).min()>.99,name
        attr=dict(POSITION=accessor(xyz,bounds=True),NORMAL=accessor(gl(normals)),
                  COLOR_0=accessor(np.power(np.clip(srgb/255.,.001,1),2.2)))
        if skinned:
            attr.update(JOINTS_0=accessor(ids,'VEC4',5123),WEIGHTS_0=accessor(weight,'VEC4'))
        alloy=material in ('brass','gilt','azure')
        mat=add('materials',dict(name=material,doubleSided=True,
             pbrMetallicRoughness=dict(baseColorFactor=[1,1,1,1],roughnessFactor=.23 if alloy or material in ('amber','pupil') else .66,
             metallicFactor=.69 if alloy else 0.)))
        ix=accessor(faces.ravel(),'SCALAR',5125)
        mesh=add('meshes',dict(name=name,primitives=[dict(attributes=attr,material=mat,indices=ix)]))
        d['scenes'][0]['nodes'].append(add('nodes',dict(name=name,mesh=mesh,**({'skin':0} if skinned else {}))))
        triangles+=len(faces)
    stream.extend(b'\0'*(-len(stream)%4));d['buffers']=[{'byteLength':len(stream)}]
    data=json.dumps(d,ensure_ascii=False,separators=(',',':'),allow_nan=False).encode()
    data+=b' '*(-len(data)%4)
    with Path(path).open('wb') as out:
        out.write(struct.pack('<4sIIII',b'glTF',2,28+len(data)+len(stream),len(data),0x4E4F534A));out.write(data)
        out.write(struct.pack('<II',len(stream),0x004E4942));out.write(stream)
    boxes=np.array(triples)*1000.
    return dict(min=boxes[:,0].min(0).tolist(),max=boxes[:,1].max(0).tolist()),triangles
