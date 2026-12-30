"""Transfer fixed-step NeDO cloth to glTF without recording a mesh per frame.

Every support is a child of an existing anatomical joint. At most four
weights transport both the authored pose and the cloth offset. Distances
are recipe millimetres, except for the solver boundary and glTF output.
"""
from copy import deepcopy
from pathlib import Path
import struct
import subprocess
import tempfile
import numpy as np
from scipy.spatial import cKDTree
from walk import step,TO_GL

HERE=Path(__file__).resolve().parent
SRC=HERE.parents[3]/'Source/Aincrad'


def samples(model,rig,weights,times):
    # Preserve forward root motion when computing relative airflow.
    # A walking stride spans 74.4 solver ticks and a run spans 43.2.
    # Settle over all five phases, then average measured cycles. Fast
    # changes of direction carry residual vibration across more strides.
    duration=float(times[-1])
    cycle=15 if rig.running else 5
    settle=5
    ticks=np.arange(int(np.ceil((settle+cycle)*duration*60))+1)/60.
    poses=[step(rig,t/duration)[1] for t in ticks]
    rest=np.array(list(rig.rest.values()))
    axes=np.array([[pose[name][1] for name in rig.rest] for pose in poses])
    origin=np.array([[pose[name][0] for name in rig.rest] for pose in poses])
    shift=origin-np.einsum('fnij,nj->fni',axes,rest)
    block=bytearray(struct.pack('<I',len(model.charts)))
    for category,bone,chart,space,closed,both in model.charts:
        h,w=chart.shape[:2]
        source=chart.reshape(-1,3)
        ids,wt=weights(source,bone,rig,model.card)
        basis=np.einsum('fkqij,kq->fkij',axes[:,ids],wt)
        move=np.einsum('fkqj,kq->fkj',shift[:,ids],wt)
        carried=(np.einsum('fkij,kj->fki',basis,source)+move)*.001
        air=np.broadcast_to(np.array([.72,-.41,.03]),(len(ticks),1,3))
        block.extend(struct.pack('<4I2d',w,h,len(ticks),int(closed)+2*int(both)+4*int(rig.running and category=='wrap'),space,1./60.))
        block.extend(np.ascontiguousarray(np.concatenate([air,carried],axis=1),dtype='<f8').tobytes())
    with tempfile.TemporaryDirectory(prefix='af-drape-') as tmp:
        runner=Path(tmp)/'bake'
        subprocess.run(['clang++','-std=c++17','-O3','-ffp-contract=off',
                        '-I'+str(SRC),HERE/'ClothBake.cpp','-o',runner],check=True)
        result=subprocess.run([runner],input=block,stdout=subprocess.PIPE,check=True).stdout
    offset=0
    play=(np.arange(settle,settle+cycle)[:,None]*duration+times)*60.
    lower=np.floor(play).astype(int)
    fraction=(play-lower)[...,None,None]
    for category,bone,chart,space,closed,both in model.charts:
        cells=len(ticks)*chart.size
        world=np.frombuffer(result,dtype='<f8',count=cells,offset=offset).reshape(len(ticks),-1,3)
        offset+=cells*8
        steps,accepted=struct.unpack_from('<2I',result,offset)
        offset+=8
        assert steps==len(ticks) and accepted
        sampled=(1.-fraction)*world[lower]+fraction*world[np.minimum(lower+1,len(ticks)-1)]
        delta=sampled.mean(axis=0)*1000.
        seam=float(np.linalg.norm(delta[0]-delta[-1],axis=1).max())
        # Positions are periodic in the carrier frame. Share the boundary
        # sample and retain the independent measurements for the audit.
        delta[0]=delta[-1]=.5*(delta[0]+delta[-1])
        yield category,chart,closed,delta,accepted,seam
    assert offset==len(result)


def support_triangles(rows,columns,closed):
    grid=np.arange(rows*columns).reshape(rows,columns)
    if closed:grid=np.column_stack([grid,grid[:,0]])
    a,b,c,d=(q.ravel() for q in (grid[:-1,:-1],grid[:-1,1:],grid[1:,:-1],grid[1:,1:]))
    return np.vstack([np.stack([a,c,b],axis=1),np.stack([c,d,b],axis=1)])


class Support:
    def __init__(self,points,triangles,delta):
        self.points=points
        self.triangles=triangles
        self.delta=delta
        self.tree=cKDTree(points[triangles].mean(axis=1))

    def attach(self,vertices):
        """Closest point on a control face or one of its three edges."""
        _,choices=self.tree.query(vertices,k=min(12,len(self.triangles)))
        tri=self.triangles[choices]
        a,b,c=self.points[tri].transpose(2,0,1,3)
        p=vertices[:,None,:]
        ab,ac,v=b-a,c-a,p-a
        def dot(x,y):return np.einsum('...j,...j->...',x,y)
        aa,bb,cc=dot(ab,ab),dot(ac,ac),dot(ab,ac)
        d,e=dot(ab,v),dot(ac,v)
        det=np.maximum(aa*bb-cc*cc,1.e-10)
        s,t=(d*bb-e*cc)/det,(e*aa-d*cc)/det
        weight=np.stack([1.-s-t,s,t],axis=-1)
        residual=v-s[...,None]*ab-t[...,None]*ac
        best=np.where(weight.min(axis=2)>=0.,dot(residual,residual),np.inf)
        for j,(start,end) in enumerate(((a,b),(b,c),(c,a))):
            edge=end-start
            u=np.clip(dot(p-start,edge)/np.maximum(dot(edge,edge),1.e-9),0.,1.)
            diff=p-start-u[...,None]*edge
            distance=dot(diff,diff)
            take=distance<best
            weight[take]=0.
            weight[...,j][take]=1.-u[take];weight[...,(j+1)%3][take]=u[take]
            best=np.minimum(best,distance)
        row=np.arange(len(vertices));index=best.argmin(axis=1)
        return tri[row,index],weight[row,index]


class Drape:
    def __init__(self,model,rig,skin,clip,scale):
        times,tracks=clip
        self.rig=deepcopy(rig)
        self.tracks=list(tracks);self.times=times;self.scale=scale
        self.parents=list(rig.rest)
        self.axes=np.array([[world[name][1] for name in self.parents]
                            for _,world,_ in (step(rig,t/times[-1]) for t in times)])
        self.joints={};self.fields={};self.report={}
        self.reused={};self.parentsByJoint={};self.offsetByJoint={}
        groups={}
        for name,grid,closed,delta,accepted,seam in samples(model,rig,skin,times):
            h,w=grid.shape[:2]
            groups.setdefault(name,[]).append((grid.reshape(-1,3),support_triangles(h,w,closed),delta))
            entry=self.report.setdefault(name,dict(charts=0,accepted=0,peakMm=0.,seamMm=0.))
            entry['charts']+=1;entry['accepted']+=accepted
            entry['peakMm']=max(entry['peakMm'],round(float(np.linalg.norm(delta,axis=2).max()),5))
            entry['seamMm']=max(entry['seamMm'],round(seam,5))
        for name,layers in groups.items():
            offset=0;ix=[]
            for v,tri,_ in layers:
                ix.append(tri+offset);offset+=len(v)
            self.fields[name]=Support(np.vstack([a for a,b,c in layers]),np.vstack(ix),
                                      np.concatenate([c for a,b,c in layers],axis=1))

    def joint(self,name,point,parent):
        field=self.fields[name]
        if np.max(np.abs(field.delta[:,point]))<1.e-6:return parent
        key=(name,point,parent)
        if key not in self.joints:
            base=self.parents[parent]
            # Close-fitting straps have many near-identical carrier
            # tracks. Share one only after checking every world-space key.
            limit=.22
            track=field.delta[:,point]
            if name!='wrap':
                pool=self.reused.setdefault((name,parent),[])
                for other,index in pool:
                    if np.linalg.norm(other-track,axis=1).max()<limit:
                        self.joints[key]=index
                        return index
                pool.append((track,len(self.rig.rest)))
            tag=f'{name}.{point}.{base}'
            self.joints[key]=len(self.rig.rest)
            # Local translations cancel only the rotation of the parent.
            # Its original inverse bind continues to drive all rigid motion.
            at=field.points[point]
            self.rig.joint(tag,at,base)
            local=np.einsum('fji,fj->fi',self.axes[:,parent],field.delta[:,point])
            motion=(local+at-self.rig.rest[base])@TO_GL.T*self.scale
            self.tracks.append((tag,'translation',motion))
            self.parentsByJoint[tag]=base
            self.offsetByJoint[tag]=field.delta[:,point]
        return self.joints[key]

    def pose(self,anatomy,frame):
        world=dict(anatomy)
        for tag,parent in self.parentsByJoint.items():
            anchor,axes=world[parent]
            fixed=anchor+axes@(self.rig.rest[tag]-self.rig.rest[parent])
            world[tag]=fixed+self.offsetByJoint[tag][frame],axes
        return world

    def bind(self,tag,bone,vertices,ids,weights):
        material=None
        if bone=='belt':
            if tag.split(' ')[0] in ('Wrap','Apron','Overlap','Rear','Vent'):material='wrap'
            elif tag in ('Belt','Saddle stitching','Turned edge','Loop','Keeper piping','Keeper gilt'):material='waist'
        elif bone=='chest' and tag.startswith('Sling'):material='sling'
        elif bone=='wrist' and tag in ('Vambrace','Turnback','Band','Band edge','Wrist guard'):material='wrist'
        elif bone=='calf' and tag in ('Greave','Rim','Shin strap','Shin strap edge'):material='shin'
        if material is None:return ids,weights
        field=self.fields[material]
        index,bary=field.attach(vertices)
        if weights[:,2:].any():raise ValueError('A sewn surface expects at most two joint influences')
        # Intersect the two anatomical intervals with the three barycentric
        # intervals. There can be only four nonempty pieces. Both sets of
        # weights sum back to their originals, including along the tail vent.
        total=np.cumsum(bary,axis=1)
        cut=weights[:,0]
        output=np.zeros_like(ids);amount=np.zeros_like(weights)
        size=np.zeros(len(vertices),dtype=int)
        for j in range(3):
            left=total[:,j]-bary[:,j];right=total[:,j]
            for parent,share in ((0,np.minimum(cut,right)-left),(1,right-np.maximum(cut,left))):
                rows=np.nonzero(share>1.e-8)[0]
                if not len(rows):continue
                unique,inverse=np.unique(np.column_stack((index[rows,j],ids[rows,parent])),axis=0,return_inverse=True)
                values=np.array([self.joint(material,int(pt),int(bone)) for pt,bone in unique],dtype='<u2')
                output[rows,size[rows]]=values[inverse]
                amount[rows,size[rows]]=share[rows]
                size[rows]+=1
        assert (size<=4).all() and np.allclose(amount.sum(axis=1),1.,atol=1.e-6)
        if material=='wrap':
            pin=vertices[:,2]>=1181.
            output[pin]=ids[pin];amount[pin]=weights[pin]
        # Adjacent anchors and coalesced tracks may refer to the same
        # joint. A glTF vertex must list that influence only once.
        for j in range(3):
            for k in range(j+1,4):
                same=output[:,j]==output[:,k]
                amount[same,j]+=amount[same,k]
                amount[same,k]=0.
        keep=np.argsort(-amount,axis=1,kind='stable')
        output=np.take_along_axis(output,keep,axis=1)
        amount=np.take_along_axis(amount,keep,axis=1)
        output[amount==0]=0
        amount/=amount.sum(axis=1,keepdims=True)
        return output,amount
