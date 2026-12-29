"""Static fitting stage. Work in mm in the wearer's +X right, +Y front, +Z up frame."""
from pathlib import Path
import os, sys, json, math, struct, subprocess
from types import SimpleNamespace as NS
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import gaussian_filter1d
from scipy.interpolate import CubicSpline, PchipInterpolator
from scipy.sparse import csr_matrix
from scipy.spatial.transform import Rotation
HERE=Path(__file__).resolve().parent
UE=HERE.parents[3]
W=Path(os.environ.get('ATELIER', UE/'LocalProof/Atelier/Forms/Residents-20261226')).resolve()
sys.path.insert(0,str(HERE.parents[1]/'Forms'))
import glb_writer as gl
CODES="A01 A02 A03 A04 K01 K02 K03 K04".split()
NAMES="陶艺师 信使 药师 侦察员 铁匠 果商 卫队长 乐师".split()
IDS=tuple(zip(CODES,NAMES))
HEIGHT=[1664,1623,1692,1731,1827,1761,1876,1802]
EYES=[1562.81,1523.78,1589.81,1623.46,1713.90,1651.06,1759.21,1690.08]
PI=np.pi
X,Y,Z=np.eye(3)
def norm(a):return np.linalg.norm(a,axis=-1)
def unit(a):return a/np.maximum(norm(a)[...,None],1e-12)
def mix(a,b,t):return a+(b-a)*t
def ramp(a,b,t):
    u=np.clip((t-a)/(b-a),0,1)
    return u*u*(3.-2.*u)
def bell(x,c,w):return np.exp(-((x-c)/w)**2)
def polar(a):return np.stack((np.sin(a),np.cos(a),np.zeros_like(a)),axis=-1)
def spline(p,n,ratio=.6):
    p=np.asarray(p,dtype=float)
    t=np.r_[0,(np.maximum(norm(np.diff(p,axis=0)),1e-5)**ratio).cumsum()]
    return CubicSpline(t/t[-1],p,bc_type='natural')(np.linspace(0,1,n))
def vnorm(v,f):
    a,b,c=v[f[:,0]],v[f[:,1]],v[f[:,2]]
    n=np.cross(b-a,c-a)
    t=f.ravel()
    N=np.column_stack([np.bincount(t,weights=np.repeat(x,3),minlength=len(v)) for x in n.T])
    N[norm(N)<1e-11]=Z
    return unit(N)
def clean(v,f,n=None):
    f=np.asarray(f,dtype=np.int32).reshape(-1,3)
    a,b,c=v[f[:,0]],v[f[:,1]],v[f[:,2]]
    f=f[norm(np.cross(b-a,c-a))>1.e-9]
    ids,indices=np.unique(f.ravel(),return_inverse=True)
    return v[ids],indices.reshape(-1,3).astype('i'),None if n is None else n[ids]
def adjacent(v,f):
    inds=np.stack((f,f[:,[1,2,0]]),axis=-1).reshape(-1,2)
    a=csr_matrix((np.ones(len(inds)),inds.T),shape=(len(v),len(v)))
    a=a+a.T
    return a.multiply(1/np.maximum(1,a.sum(axis=1).A)).tocsr()
def smooth(v,f,times,weight=.46,mask=1.):
    a=adjacent(v,f)
    for k in range(times):v=v+(a@v-v)*weight*mask
    return v
def get_fit(i):
    folder=W/'Pre'/CODES[i]
    with open(folder/'fit.dat','rb') as r:
        def read(dtype,n):return np.fromfile(r,dtype,count=n)
        center=read('<f4',3).astype('d')*1000
        def part(key):
            n,m=read('<u4',2)
            v=read([('p','3f'),('n','3f'),('j','4I'),('w','4f')],n)
            t=read('<u4',int(m)*4).reshape(-1,4)
            b=[line.split() for line in (folder/(key+'.bind')).read_text().splitlines()]
            return NS(v=v['p'].astype('d')*1000,n=v['n'].astype('d'),j=v['j'].astype('i'),w=v['w'].astype('d'),
                      f=t[:,1:].astype('i'),slot=t[:,0].astype('i'),names=[k[0] for k in b],
                      parent=np.array([int(k[1]) for k in b]),bones=np.array([k[2:5] for k in b],float)*1000)
        def display():
            n,m=map(int,read('<u4',2))
            v=read('<f4',n*12).reshape(-1,12).astype('d')
            f=read('<u4',m*3).reshape(-1,3).astype('i')
            return NS(v=v[:,:3]*1000,n=v[:,4:7],f=f)
        fit=NS(i=i,code=CODES[i],height=HEIGHT[i],center=center,head=part('head'),body=part('body'),
               rim=display(),hair=display(),runtime=display())
        assert r.read()==b''
    return fit
class Model:
    def __init__(self,i):
        self.i=i;self.code=CODES[i];self.mesh={};self.report={}
    def add(self,name,v,f,n=None):
        v,f,n=clean(np.asarray(v,float).reshape(-1,3),f,n)
        if not len(v):raise ValueError(name)
        if n is None:n=vnorm(v,f)
        assert np.isfinite(v).all() and np.isfinite(n).all(),name
        self.mesh.setdefault(name,[]).append((v,f,unit(n)))
    def combined(self,keys=None):
        v=[];n=[];f=[];count=0
        for name in keys or self.mesh:
            for a,b,c in self.mesh[name]:
                v.append(a);f.append(b+count);n.append(c);count+=len(a)
        return tuple(map(np.concatenate,(v,f,n)))
    def write(self,path,keys=None,tones=None):
        path.parent.mkdir(parents=True,exist_ok=True)
        gl.OUT=path.parent
        doc=gl.Doc(self.code)
        mat=doc.mat('Neutral clay',.8)
        for name in keys or self.mesh:
            v,f,n=self.combined([name])
            p=doc.acc(gl.rot(v*.001),bounds=True);s=doc.acc(gl.rot(n))
            tri=doc.acc(f.astype('<u4').ravel(),'SCALAR',34963)
            attributes=dict(POSITION=p,NORMAL=s)
            if tones and name in tones:
                grey=np.broadcast_to(np.asarray(tones[name]),(len(v),))
                rgb=np.repeat(grey[:,None],3,axis=1).astype('<f4')
                attributes['COLOR_0']=doc.acc(rgb)
            idx=doc.add('meshes',dict(name=name,primitives=[dict(attributes=attributes,indices=tri,material=mat)]))
            doc.node(name,mesh=idx)
        doc.save(path.stem)
def run_views(file,shots,label='stills'):
    file=Path(file).resolve()
    studio=W/'Build/Studio'
    filelist=file.parent/(label+'.txt')
    filelist.write_text('\n'.join(' '.join(str(e) for e in row) for row in shots)+'\n')
    subprocess.run([studio/'Camera',file,filelist],cwd=studio,check=True)
def pre(i):
    p=get_fit(i)
    m=Model(i)
    m.add('Body',p.body.v,p.body.f[p.body.slot==0],p.body.n)
    m.add('Head',p.head.v,p.head.f[np.isin(p.head.slot,[0,3,4])],p.head.n)
    for key,a in [('Head.Lids',p.rim),('Hair',p.hair),('Runtime',p.runtime)]:m.add(key,a.v,a.f,a.n)
    d=W/'Pre'/p.code;file=d/'Archive.glb'
    m.write(file)
    shots=[]
    for layer,key,views,span,x,y,z in [('Head+Body','bare',[0,-45,-90,-135,180,135,90,45],325,0,15,EYES[i]),
        ('Head+Body+Hair','hair',[0,-45,-90,-135,180,135,90,45],442,0,-12,EYES[i]-20),
        ('Runtime','game',[0,-45,-90,180],2080,0,0,965),
        ('Body+Head','shape',[0,90,180],2070,0,0,960)]:
        for a in views:
            w,h=(768,1088) if key=='game' else (960,960) if key=='shape' else (704,704)
            shots.append((d/(key+str(a)+'.png'),layer,w,h,2,x,y,z,span,a,0,0,17 if span<500 else 46,1))
    run_views(file,shots)
if __name__=='__main__':
    for key in sys.argv[1:] or CODES:pre(CODES.index(key))
