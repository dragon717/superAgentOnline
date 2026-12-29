"""AF construction coordinates for real-time GLSL editing.

The render buffers, the cloth binder and the exported model keep their
original vertex order. A separate, transient half-float stream contains the
pre-adjustment face, native AF coordinates, and parametric hair attachments.
"""
from functools import lru_cache
import numpy as np
from runtime import select
from shape import Shape,EYE0
from planes import landmarks
from periocular import lid_strip,Brow,skin_depth,root_ink

def prepare(card,source,triangles,dressed):
    model=Shape(card)
    model.solve_profile(source)
    if dressed and card.pattern!='postCape':
        source,triangles=wearable(source,triangles)
    model.detail=None
    base=model.refine(model.project(source['p'].astype('d')),triangles,source)
    keep,_=lid_strip(source,triangles,base)
    idx=np.unique(triangles[keep[triangles].all(1)])
    origin,ipd=landmarks(base,source['rgba'][:,3])
    frame=np.empty((len(idx),8),dtype='<f2')
    frame[:,:3]=source['p'][idx]-[0.,0.,EYE0]
    frame[:,3]=source['rgba'][idx,3]
    frame[:,4:7]=base[idx]-origin
    frame[:,7]=0.
    return frame,origin,ipd

def wearable(source,triangles):
    m=source['rgba'][:,3]
    mask=np.isin(m,[0,3,4,5,6,13,14,15,21,31,41,43])
    mask|=(m>=32)&(m<=44)&(m!=33)&(m!=41)&(m!=43)&(source['p'][:,2]<410)
    return select(source,triangles,mask)

def attach(frame,shape,v,faces,selected=None):
    native,origin,ipd=frame
    first=len(native)
    # All tapered sweeps precede the first separate garment or hair group.
    # The two cap vertices are the exact root and tip of the strand.
    other=np.flatnonzero(v['rgba'][first:,3]!=6)
    end=first+int(other[0]) if len(other) else len(v)
    if selected is None:subset=np.arange(end)
    else:subset=selected[selected<end]
    chart=np.zeros((end,8),'<f2')
    chart[:first]=native
    if end>first:
        mask=(faces[:,0]>=first)&(faces[:,0]<end)
        tri=faces[mask]
        starts=np.r_[first,tri[1:,0][tri[1:].min(1)>np.maximum.accumulate(tri.max(1))[:-1]],end].astype('i')
        sizes=np.diff(starts)
        if not np.all(np.isin(sizes,[57,62])):raise ValueError('unexpected AF follicle layout')
        for size in (57,62):
            ids=starts[:-1][sizes==size]
            if not len(ids):continue
            cells=ids[:,None]+np.arange(size)[None,:]
            p=v['p'][cells].astype('d')*1000-origin
            root=p[:,-2];tip=p[:,-1]
            n=(size-2)//5
            centres=p[:,:-2].reshape(-1,n,5,3).mean(2)
            tag=np.full(len(ids),61) if size==57 else np.where(tip[:,2]>root[:,2],62,63)
            chart[cells,:3]=root[:,None]
            chart[cells,3]=tag[:,None]
            chart[cells,4:7]=np.concatenate([np.repeat(centres,5,axis=1),p[:,-2:]],axis=1)
            chart[cells,7]=np.r_[np.repeat(np.linspace(0.,1.,n),5),0.,1.]
    brow=Brow(shape,origin,ipd)
    m=shape.m
    meta=dict(count=len(subset),reference=origin.tolist(),socket=shape.eye-origin[2],mouth=m.mouth,
              oral=m.mouthZ,width=m.breadth/149.79,length=m.length/228.306,neck=m.neck,
              brow=[brow.start,brow.stop,*brow.heights,brow.peak],ipd=float(ipd))
    # Sample the same front envelope as the generator at 0.5 mm steps.
    # This is an auxiliary field, not an edit to the reference vertex data.
    p=v['p'][:first].astype('d')*1000.
    tri=faces[faces.max(1)<first]
    depth=skin_depth(p,tri,native[:,3]==0,origin)
    surface=np.ascontiguousarray(depth[88:249:2,60:637:2],dtype='<f2')
    if surface.shape!=(81,289) or not np.isfinite(surface).all():raise ValueError('brow surface')
    meta.update(rootInk=[*(root_ink(shape)/255.).tolist(),float(bool(m.scar))],fieldSize=[289,81])
    return meta,chart[subset].tobytes()+surface.tobytes()
