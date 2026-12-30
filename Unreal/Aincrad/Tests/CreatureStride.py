"""Validate the AF biped from its actual glTF buffers and animation tracks."""
import argparse
from pathlib import Path
import json
import struct
import sys
import tempfile

import numpy as np
from scipy.spatial.transform import Rotation

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Plugins/AetherForge/Tools/Creatures'))
from build import Card,build,skeleton


class Figure:
    def __init__(self,file):
        self.data=file.read_bytes()
        magic,version,length,size,kind=struct.unpack_from('<4sIIII',self.data)
        assert magic==b'glTF' and version==2 and length==len(self.data) and kind==0x4e4f534a
        self.scene=json.loads(self.data[20:20+size])
        n,tag=struct.unpack_from('<II',self.data,20+size)
        self.start=28+size
        assert tag==0x004e4942 and self.start+n==length

    def array(self,index):
        access=self.scene['accessors'][index]
        view=self.scene['bufferViews'][access['bufferView']]
        dtype={5126:'<f4',5123:'<u2',5125:'<u4'}[access['componentType']]
        count=access['count']*{'VEC3':3,'VEC4':4,'MAT4':16,'SCALAR':1}[access['type']]
        assert view['byteLength']==count*np.dtype(dtype).itemsize
        a=np.frombuffer(self.data,dtype,count,self.start+view['byteOffset'])
        assert np.isfinite(a).all()
        return a.reshape(access['count'],-1)

    def pose(self,period=1.24):
        g=self.scene
        joints=g['skins'][0]['joints']
        assert joints==list(range(len(joints)))
        inverse=self.array(g['skins'][0]['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
        anim=g['animations'][0]
        times=self.array(anim['samplers'][0]['input']).ravel()
        assert times.shape==(49,) and np.all(np.diff(times)>0.) and abs(times[-1]-period)<1.e-6
        frames=len(times)
        local=np.tile(np.eye(4),(frames+1,len(joints),1,1))
        parent=np.full(len(joints),-1)
        for i in joints:
            node=g['nodes'][i]
            local[:,i,:3,3]=node['translation']
            for child in node.get('children',[]):
                assert i<child<len(joints) and parent[child]==-1
                parent[child]=i
        assert (parent[1:]>=0).all()
        for event in anim['channels']:
            sampler=anim['samplers'][event['sampler']]
            assert sampler['interpolation']=='LINEAR'
            assert np.array_equal(self.array(sampler['input']).ravel(),times)
            target=event['target'];i=target['node'];a=self.array(sampler['output'])
            if target['path']=='translation':
                local[1:,i,:3,3]=a
            else:
                assert target['path']=='rotation' and np.max(abs(np.linalg.norm(a,axis=1)-1.))<1.e-5
                local[1:,i,:3,:3]=Rotation.from_quat(a).as_matrix()
        for i in joints[1:]:
            local[:,i]=local[:,parent[i]]@local[:,i]
        skin=local@inverse[None]
        assert np.max(abs(skin[0]-np.eye(4)))<1.e-5
        travel=local[-1,0,:3,3]-local[1,0,:3,3]
        assert np.linalg.norm(travel)>.1
        assert np.max(abs(skin[-1,:,:3,3]-skin[1,:,:3,3]-travel))<1.e-5
        assert np.max(abs(skin[-1,:,:3,:3]-skin[1,:,:3,:3]))<1.e-5
        return local[1:],skin[1:],parent

    def primitives(self):
        for mesh in self.scene['meshes']:
            p,=mesh['primitives']
            a={key:self.array(val) for key,val in p['attributes'].items()}
            ix=self.array(p['indices']).ravel()
            assert ix.max()<len(a['POSITION']) and len(ix)%3==0
            yield mesh['name'],a,ix


def verify(directory,card,proof=False):
    file=Figure(directory/'M02-rig.glb')
    g=file.scene;extra=g['extras'];base=extra['anatomicalJoints']
    assert base==31 and sum(a['charts'] for a in extra['NeDO'].values())==12
    assert all(a['accepted']>0 and a['peakMm']>0 and 0.<=a['seamMm']<2. for a in extra['NeDO'].values())
    anatomy=list(skeleton(card).rest)
    assert [v['name'] for v in g['nodes'][:base]]==anatomy
    world,skin,parent=file.pose(.72 if card.running else 1.24)
    assert abs((world[0,0,2,3]-world[-1,0,2,3])/(card.height*.001)
               - (1.38 if card.running else .637)/1.95)<.06
    assert len(parent)==base+extra['clothJoints'] and (parent[base:]<base).all()
    # A planted foot remains still in world space during the entire support
    # interval. This includes the second landing of the phased left foot.
    worst=0.
    for shift,side in [(.5,'L'),(0.,'R')]:
        foot=world[:,anatomy.index('toe'+side),:3,3]
        phase=(np.arange(49)/48.+shift)%1.
        keep=(phase[1:]<=(.392 if card.running else .617))&(phase[1:]>phase[:-1])
        worst=max(worst,float(np.linalg.norm(np.diff(foot,axis=0)[keep],axis=1).max()))
    assert worst<.00001,worst
    reference=Figure(directory/'M02.glb')
    marks={}; posed={}
    if proof:
        for sample in [0,9,18,28,41]:
            posed[sample]=list(Figure(directory/f'M02-s{sample}.glb').primitives())
    geometry=list(file.primitives());plain=list(reference.primitives())
    assert len(plain)==len(geometry)
    assert np.max(abs(skin[:,base:,:3,:3]-skin[:,parent[base:],:3,:3]))<1.e-6
    original=np.arange(len(parent))
    original[base:]=parent[base:]
    positions=skin[:,:,:3,3]
    delta=positions-positions[:,original]
    top=0.;sampleError=0.
    for j,(name,attrs,ix) in enumerate(geometry):
        p=attrs['POSITION']
        assert plain[j][0]==name and np.array_equal(p,plain[j][1]['POSITION']) and np.array_equal(ix,plain[j][2])
        ids=attrs['JOINTS_0'];wt=attrs['WEIGHTS_0']
        assert ids.max()<len(parent) and wt.min()>=0. and np.max(abs(wt.sum(axis=1)-1.))<2.e-6
        for a in range(3):
            for b in range(a+1,4):
                assert not np.any((ids[:,a]==ids[:,b])&(wt[:,a]>0.)&(wt[:,b]>0.)),name
        if name=='Hide':top=max(top,float(p[:,1].max()))
        if (ids>=base).any():
            # A zero-offset child must reproduce the original anatomical
            # skin. Only the local carrier translations may differ.
            motion=np.einsum('tkdj,kd->tkj',delta[:,ids],wt)
            assert np.max(abs(motion[-1]-motion[0]))<1.e-5
            marks[name]=max(marks.get(name,0.),float(np.linalg.norm(motion,axis=2).max())*1000.)
            if name=='Wrap':
                assert np.max(abs(motion[:,p[:,1]>p[:,1].max()-.0001]))<1.e-6
        for k,frame in posed.items():
            if not ((ids>=base).any() or name in ('Hide','Finger','Toe','Eye')):continue
            expected=frame[j][1]['POSITION']
            matrix=np.einsum('ndij,nd->nij',skin[k][ids],wt)
            actual=np.einsum('nij,nj->ni',matrix[:,:3,:3],p)+matrix[:,:3,3]
            actual[:,2]-=world[k,0,2,3]
            sampleError=max(sampleError,float(np.linalg.norm(actual-expected,axis=1).max()))
    for feature in ['Wrap','Apron','Overlap','Rear vent','Sling','Vambrace','Greave']:
        assert marks.get(feature,0.)>.005,(feature,marks)
    assert abs(top*1000.-card.height)<.01 and sampleError<.00001,(top,sampleError)
    print(f"PASS {card.height:g} mm, {base} joints + {len(parent)-base} supports, "
          f"{len(marks)} driven regions, planted drift {worst*1000:.5f} mm, max sample error {sampleError*1000:.5f} mm")
    print({k:round(marks[k],2) for k in ('Wrap','Apron','Overlap','Rear vent','Sling','Vambrace','Greave')})


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--from-asset',type=Path)
    parser.add_argument('--run',action='store_true',help='Validate the travelling entry rig')
    args=parser.parse_args()
    if args.from_asset:verify(args.from_asset,Card(running=args.run))
    else:
        for card in [Card(running=args.run),Card(running=args.run,height=7310.,reach=.87,chest=1.13,muzzle=1.15,horn=.56,tail=1.28,plates=7,seed=2681,side=1)]:
            with tempfile.TemporaryDirectory(prefix='af-motion-') as tmp:
                directory=Path(tmp);build(directory,card,True);verify(directory,card,True)
