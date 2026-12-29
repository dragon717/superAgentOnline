"""Fit millimetre contact fields to the AF head and the clothed T-pose."""
import argparse
import hashlib
import json
import tempfile
import struct
from pathlib import Path

import numba
import numpy as np
from scipy.ndimage import distance_transform_edt, gaussian_filter

# Both grids are in the unrotated eye frame. The body stays there during yaw.
# The signed distances are in quarter millimetres, z-major, X contiguous.
HEAD = ((-130., -214., -154.), 2., (131, 145, 157))
COAT = ((-360., -360., -660.), 4., (181, 165, 155))
SLEEVES=tuple(((x,-288.,-516.),6.,(83,65,81)) for x in (-804.,312.))
KNOTS = 9
FORMAT = 0x34444641  # AFD4 extends the torso field over both sleeves.
CODES = ('A01','A02','A03','A04','K01','K02','K03','K04')


def load(folder):
    packet = folder / 'left-full.buf'
    with packet.open('rb') as handle:
        magic, n, m, stride, fibres, weave = struct.unpack('<6I',handle.read(24))
    if (magic,stride)!=(0x32504f54,52) or m%3 or packet.stat().st_size!=24+n*stride+4*m+fibres*512+weave:
        raise ValueError(f'Invalid generated mesh {packet}')
    layout = np.dtype(dict(names=['p','n','kind','part'],formats=['3<f4','3<f4','u1','u1'],
                           offsets=[0,12,27,34],itemsize=52))
    mesh = np.memmap(packet,mode='r',dtype=layout,offset=24,shape=n)
    tris = np.memmap(packet,mode='r',dtype='<u4',offset=24+n*stride,shape=(m//3,3))
    with np.load(folder/'hair.npz',allow_pickle=False) as f:
        hair = {k:f[k] for k in ('guides','mobile','zone','eye','vertex','guide','t')}
        if 'parent' in f or 'attach' in f:
            hair.update(parent=f['parent'],attach=f['attach'])
        else:
            hair.update(parent=np.full(len(hair['guides']),-1,'<i4'),attach=np.zeros(len(hair['guides']),'<f4'))
    guides = hair['guides']
    v,g,t = (hair[key] for key in ('vertex','guide','t'))
    if (guides.shape!=(len(guides),KNOTS,3) or not 0<len(guides)<=1360 or hair['eye'].shape!=(3,) or
        any(hair[k].shape!=(len(guides),) for k in ('mobile','zone','parent','attach')) or
        hair['parent'].dtype.kind!='i' or (hair['parent'] < -1).any() or (hair['parent']>=np.arange(len(guides))).any() or
        np.min(hair['attach'])<0 or np.max(hair['attach'])>1 or
        ((hair['parent']>=0)&((hair['zone']==5)|(hair['mobile']==0))).any() or
        not len(v) or v.shape!=g.shape or v.shape!=t.shape or v.ndim!=1 or
        v.min()<0 or v.max()>=n or g.min()<0 or g.max()>=len(guides) or
        hair['zone'].min()<0 or hair['zone'].max()>7 or hair['mobile'].min()<0 or hair['mobile'].max()>1 or
        t.min() < -1.e-6 or t.max()>1.000001 or np.any((mesh['part'][v]&1)==0) or
        not all(np.isfinite(a).all() for a in hair.values()) or tris.max()>=n or
        (np.bincount(v,minlength=n)>1).any() or
        np.linalg.norm(np.diff(guides,axis=1),axis=-1).min()<.001):
        raise ValueError(f'Invalid or mismatched guide binding {folder}')
    return mesh,tris,hair


@numba.njit(cache=True)
def raster(vertices,faces,nx,nz):
    # Ray intervals on the actual triangles; do not infer a skull from a
    # fixed radius or a uniform sphere. Close the interior along Y.
    front=np.full((nz,nx),-1.e6,np.float32)
    back=np.full((nz,nx),1.e6,np.float32)
    for ids in faces:
        a,b,c=vertices[ids[0]],vertices[ids[1]],vertices[ids[2]]
        ux=b[0]-a[0];uz=b[2]-a[2];vx=c[0]-a[0];vz=c[2]-a[2]
        det=ux*vz-vx*uz
        if abs(det)<1.e-10:continue
        x0=max(0,int(np.ceil(min(a[0],b[0],c[0]))))
        x1=min(nx-1,int(np.floor(max(a[0],b[0],c[0]))))
        z0=max(0,int(np.ceil(min(a[2],b[2],c[2]))))
        z1=min(nz-1,int(np.floor(max(a[2],b[2],c[2]))))
        for z in range(z0,z1+1):
            for x in range(x0,x1+1):
                u=((x-a[0])*vz-(z-a[2])*vx)/det
                v=((z-a[2])*ux-(x-a[0])*uz)/det
                if u< -1.e-6 or v< -1.e-6 or u+v>1.000001:continue
                y=a[1]+u*(b[1]-a[1])+v*(c[1]-a[1])
                back[z,x]=min(back[z,x],y);front[z,x]=max(front[z,x],y)
    return back,front


# Raster bounds encode exactly the inputs to the expensive distance transform.
# Retain only the most recent pair in an interactive editor process.
_fields={}


def volume(points,triangles,grid,thin=None):
    origin,step,(nx,ny,nz)=grid
    p=np.ascontiguousarray((points-origin)/step,'f')
    lo,hi=raster(p,triangles,nx,nz)
    if thin is not None:
        # Eyelash tubes can be narrower than a ray spacing. Include their
        # vertices so an entire rim cannot disappear between columns.
        a=p[thin]
        x,z=np.rint(a[:,[0,2]]).astype(int).T
        valid=(x>=0)&(x<nx)&(z>=0)&(z<nz)
        ij=(z[valid],x[valid])
        np.maximum.at(hi,ij,a[valid,1]+.5)
        np.minimum.at(lo,ij,a[valid,1]-.5)
    key=hashlib.sha256(lo.tobytes()+hi.tobytes()).digest()
    cached=_fields.get(grid)
    if cached and cached[0]==key:return cached[1]
    y=np.arange(ny,dtype='f')[None,:,None]
    mask=(y>=lo[:,None,:]-.35)&(y<=hi[:,None,:]+.35)
    if not mask.any():
        if grid in SLEEVES:return np.full((nz,ny,nx),32760,'<i2')
        raise ValueError('Empty contact field')
    # Position the zero crossing midway between inside and outside cells.
    d=distance_transform_edt(~mask).astype('f')-distance_transform_edt(mask).astype('f')
    d-=.5*np.sign(d)
    field=np.rint(np.clip(gaussian_filter(d,.57)*step*4,-32760,32760)).astype('<i2')
    field.flags.writeable=False
    _fields[grid]=(key,field)
    return field


def digest(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()


def prepare(folder,out):
    folder=Path(folder)
    out=Path(out)
    if out.resolve() in ((folder/name).resolve() for name in ('hair.npz','left-full.buf','left-head.buf')):
        raise ValueError('Binding output cannot replace a source file')
    mesh,tri,hair=load(folder)
    eye=hair['eye'].astype(float)
    rest=hair['guides'].astype(float)-eye
    p=mesh['p']*1000.-eye
    face=((mesh['part']&3)==0)&(p[:,2]>-156)
    clothing=((mesh['part']&2)!=0)&(p[:,2]>-706)
    head=volume(p,tri[face[tri].all(1)],HEAD,face&(mesh['kind']==6))
    cloth_tri=tri[clothing[tri].all(1)]
    coat=volume(p,cloth_tri,COAT,clothing)
    sleeves=[volume(p,cloth_tri,grid,clothing) for grid in SLEEVES]
    # Estimate cross-sectional radii from the material vertices. Split
    # wisps may be distant from a parent, so use a robust width and cap.
    knot=hair['t']*(KNOTS-1)
    a=np.minimum(knot.astype(int),KNOTS-2)
    index=hair['guide'].astype(int)
    centre=rest[index,a]+(rest[index,a+1]-rest[index,a])*(knot-a)[:,None]
    offset=np.linalg.norm(p[hair['vertex']]-centre,axis=1)
    key=index*KNOTS+np.rint(knot).astype(int)
    order=np.lexsort((offset,key))
    count=np.bincount(key,minlength=len(rest)*KNOTS)
    loc=np.cumsum(count)-count+np.maximum(0,np.ceil(count*.94).astype(int)-1)
    radius=np.where(count,offset[order[loc.clip(max=len(order)-1)]],1.).reshape(len(rest),KNOTS)
    radius=np.clip(radius,.55,23.)
    # Measure a braid across its weight-bearing core. Its oblong lobes
    # are tested separately below; a circumscribing sphere raises it over
    # the jaw and makes the tied brush look weightless.
    radius=np.where((hair['zone']==4)[:,None],np.minimum(radius,16.),radius)
    # Preserve real off-axis material around a wide tip. Inflating its entire
    # cross-section would also lift the opposite side away from the shoulder.
    spread=radius[index,a]*(1.-knot+a)+radius[index,a+1]*(knot-a)
    beyond=(offset>spread+.5)&(centre[:,2]<-32.)
    pick=np.flatnonzero(beyond)
    # At each quarter link retain the outermost vertex along each of 26
    # directions. Store the actual rest vertex and its true binding weight.
    if len(pick):
        key=index[pick]*33+np.rint(knot[pick]*4).astype(int)
        order=np.argsort(key,kind='stable')
        edges=np.r_[0,np.flatnonzero(np.diff(key[order]))+1,len(order)]
        axes=np.indices((3,3,3)).reshape(3,-1)-1
        axes=axes[:,np.any(axes,axis=0)]
        delta=p[hair['vertex'][pick]]-centre[pick]
        selected=[]
        for lo,hi in zip(edges,edges[1:]):
            group=order[lo:hi]
            selected.extend(group[np.argmax(delta[group]@axes,axis=0)])
        pick=pick[np.unique(selected)]
        pick=pick[np.lexsort((knot[pick],index[pick]))]
    if len(pick)>65536:raise ValueError('Too many outer hair samples')
    samples=np.column_stack((knot[pick],p[hair['vertex'][pick]])).astype('<f4')
    counts=np.bincount(index[pick],minlength=len(rest)).astype('<u4')
    links=np.empty(len(rest),dtype=[('parent','<i4'),('attach','<f4')])
    links['parent']=hair['parent']
    links['attach']=hair['attach']
    # Nine samples with a small, deterministic spread in bending properties.
    materials=np.column_stack((hair['zone'],hair['mobile'],np.arange(len(rest))*.61803398875%1,
                               rest.reshape(len(rest),-1),radius))
    out.parent.mkdir(exist_ok=True,parents=True)
    with tempfile.NamedTemporaryFile(dir=out.parent,delete=False) as f:
        temp=Path(f.name)
        try:
            f.write(struct.pack('<2I3f',FORMAT,len(materials),*eye))
            for data in (materials.astype('<f4'),head,coat,*sleeves,counts,links,samples):f.write(data.tobytes())
            f.close()
            temp.replace(out)
        finally:temp.unlink(missing_ok=True)
    return hair


def pivot(hair):
    return [0.,0.,(float(hair['eye'][2])-35.)*.001]


def write_binding(folder,target):
    hair=prepare(folder,target)
    return dict(version=1,guides=len(hair['guides']),knots=KNOTS,pivot=pivot(hair),axis=[0.,0.,1.])


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('target',type=Path)
    args=parser.parse_args()
    print(json.dumps(write_binding(args.folder,args.target),allow_nan=False))
