"""Build game and GM levels directly from AF sweeps and evaluated skin.
The visible and shadow passes on both levels use the original strand IDs."""
from pathlib import Path
import ctypes,subprocess,sys
import numpy as np
from parts import Part,compact
from runtime import HERE,join,norm,unit
from ScaleGM import guide_data as data

class Reducer:
    def __init__(self,folder):
        folder=Path(folder);folder.mkdir(exist_ok=True,parents=True)
        lib=folder/('Reduce.dylib' if sys.platform=='darwin' else 'Reduce.so')
        source=HERE/'Reduce.cpp'
        if not lib.is_file() or source.stat().st_mtime_ns>lib.stat().st_mtime_ns:
            subprocess.run(['c++','-Wall','-Wextra','-Werror','-std=c++17','-O3','-ffp-contract=off',
                            '-fno-fast-math','-fPIC','-shared',str(source),'-o',str(lib)],check=True)
        self.lib=ctypes.CDLL(str(lib.resolve()))
        self.fn=self.lib.reduceAF
        i=ctypes.c_int;p=ctypes.c_void_p
        self.fn.argtypes=(i,p,i,p,p,i);self.fn.restype=i

    def simplify(self,part,budget,eye=None):
        if not len(part.f)>budget:return part
        mm=np.ascontiguousarray(part.mm,'<f4')
        faces=part.f.astype('<u4',copy=True,order='C')
        weight=np.ones(len(mm),'<f4')
        if eye is not None:
            x,y,z=(mm-eye).T
            front=(y>-9)&(np.abs(x)<65.)
            weight[front]=2.3
            weight[front&(abs(z)<14.)]=6.
            weight[front&(z<-31.)&(z>-92.)&(abs(x)<29.)]=6.
        weight[mm.argmax(0)]=-1.
        weight[mm.argmin(0)]=-1.
        n=self.fn(len(mm),mm.ctypes.data,len(faces),faces.ctypes.data,weight.ctypes.data,budget)
        if n<=0:raise ValueError((part.name,budget,n))
        idx,local=np.unique(faces[:n].ravel(),return_inverse=True)
        return part.subset(idx,local.astype('u4').reshape(-1,3))

def strips(part,n,cols,rows,skip):
    # Lash and brow follicles are transported five-sided tapers. Keep
    # length and curvature of individual strokes as the resolution drops.
    block=n*cols+2
    assert len(part.v)%block==0
    ids=np.arange(0,len(part.v),block*skip)
    ix=np.rint(np.linspace(0,n-1,rows)).astype(int)
    ring=ids[:,None,None]+ix[None,:,None]*cols
    # Pick the diameter with the largest projected span in the frontal
    # plane, preserving a continuous pair of sides along the stroke.
    base=part.v['p'][ids[:,None]+np.arange(cols)]
    wide=np.argmax(norm((base-np.roll(base,2,axis=1))*[1.,0.,1.]),axis=1)
    indices=(ring+np.column_stack((wide,(wide-2)%cols))[:,None]).ravel()
    cells=np.arange(len(indices),dtype='u4').reshape(len(ids),rows,2)
    a,b=cells[:,:-1].reshape(-1,2).T
    f=np.column_stack([a,b,a+2,b,b+2,a+2]).reshape(-1,3)
    return part.subset(indices,f)

def face_level(cast,reducer,fine):
    result=[]
    for p in cast.skin[1:]:
        k=p.name
        if k=='Head':result.append(reducer.simplify(p,11900 if fine else 4070,cast.eye))
        elif 'Globe' in k:result.append(reducer.simplify(p,1260 if fine else 400))
        elif k=='Head.Brow':result.append(strips(p,11,5,5 if fine else 3,2 if fine else 5))
        elif k in ('Head.LashTips','Head.LowerLash'):
            result.append(strips(p,12,5,5 if fine else 3,2 if fine else 5))
        else:result.append(reducer.simplify(p,430 if fine else 142))
    return result

def hair_level(cast,reducer,fine):
    result=[]
    # Lock only real extremal sections. The same silhouette anchors are
    # shared by distant geometry and the metre ruler in the scale room.
    bounds=np.array([[fn(p.v['p'],0) for p in cast.hair] for fn in (np.min,np.max)])
    anchors={p.name:set() for p in cast.hair}
    for slot,best in enumerate((np.argmin,np.argmax)):
        for axis,k in enumerate(best(bounds[slot],axis=0)):
            p=cast.hair[k]
            anchors[p.name].add(int(best(p.v['p'][:,axis])))
    for p in cast.hair:
        key=p.name.split('.')[-1]
        if p.name.startswith('Hair.Fitting.'):
            # A gold wire and tiny pearl carry many more samples per
            # millimetre than a hair bank. Preserve the main extremal points
            # at both levels and spend triangles on their large outlines.
            # Mantles with simulated lining and the long instrument rig
            # have less room for new metalwork in the full actor draw.
            ratio={'postCape':(.142,.112),'brocade':(.205,.18)}.get(cast.shape.c.pattern,(.48,.27))[0 if fine else 1]
            result.append(reducer.simplify(p,max(32,int(len(p.f)*ratio))))
            continue
        if key in ('Underlay','Knot','Parted','Ribbon','Binding'):
            target=(1300 if fine else 550) if key in ('Underlay','Parted') else (630 if fine else 250)
            # Paired ribbon surfaces and their planted loops stay distinct.
            reduced=reducer.simplify(p,target)
            result.append(reduced)
            continue
        v=p.mm
        indices=[];faces=[];base=0
        p.section=np.full(len(p.v),255,dtype=np.uint8)
        for start,n,cols,path in data.sweeps(v,p.f):
            length=norm(np.diff(path,axis=0)).sum()
            if key in ('Stray','Flyaways','Separation','MarketSeparation'):
                edges=2;rows=6 if fine else 4
            elif key=='Wisp':
                edges=3 if fine else 2;rows=8 if fine else 4
            elif key=='Plait':
                edges=8 if fine else 5;rows=37 if fine else 23
            else:
                rows=int(np.clip(4+length/(31 if fine else 66),6 if fine else 4,15 if fine else 9))
                edges=(5 if cols>=26 else 4) if fine else 3
            p.section[start:start+n*cols]=np.tile(np.rint((1.+np.cos(np.arange(cols)*(2*np.pi/cols)))*127),n)
            u=np.rint(np.linspace(0,n-1,rows)).astype('i')
            around=np.rint(np.arange(edges)*cols/edges).astype('i')
            for point in anchors[p.name]:
                if not start<=point<start+n*cols:continue
                j,a=divmod(point-start,cols)
                if j not in u:u=np.sort(np.r_[u,j])
                if a not in around:around=np.sort(np.r_[around,a])
            rows,edges=len(u),len(around)
            section=(start+u[:,None]*cols+around[None,:])
            ix=np.arange(section.size,dtype='u4').reshape(rows,edges)+base
            a,b=ix[:-1],np.roll(ix[:-1],-1,axis=1)
            if edges==2:a=a[:,:1];b=b[:,:1]
            f=np.stack((a,b,b+edges,a,b+edges,a+edges),axis=-1).reshape(-1,3)
            faces.append(f);indices.append(section.ravel());base+=section.size
            if edges>=3:
                lo,hi=ix[0],ix[-1]
                cap=np.full(edges,base,dtype='u4')
                faces.extend([np.stack((np.roll(lo,-1),lo,cap),1),
                              np.stack((hi,np.roll(hi,-1),cap+1),1)])
                indices.append(start+n*cols+np.arange(2));base+=2
        if not indices:raise ValueError('Not a generated AF sweep '+key)
        result.append(p.subset(np.concatenate(indices),np.vstack(faces)))
    return result
