"""Evaluate the AF T-pose and bind the native cut in metre space (+Y forward)."""
from dataclasses import dataclass
from functools import lru_cache
from fields import GEOMETRY
from pathlib import Path
import json,struct,subprocess,tempfile
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import map_coordinates

VIEW=np.dtype([('p','3<f4'),('n','3<f4'),('rgba','4u1'),('expr','3<i2'),('part','u1'),('cavity','u1'),
               ('indices','4<u2'),('weights','4<i2')])
SOURCE=np.dtype([('p','3<f4'),('n','3<f4'),('uv','2<f4'),('rgba','4u1'),('expr','3<f4')])
assert VIEW.itemsize==52 and SOURCE.itemsize==48
W,H,CW,CH=9,16,17,19
MAIN=4*W*H
CAPE=1+MAIN+4*130

@dataclass
class Mesh:
    v: np.ndarray
    faces: np.ndarray
    rig: bytes|None=None
    fibres: bytes=b''
    weave: bytes=b''
    solver: Path|None=None
    def packet(self):
        return b''.join((struct.pack('<6I',0x32504f54,len(self.v),self.faces.size,VIEW.itemsize,len(self.fibres)//512,len(self.weave)),
                         self.v.tobytes(),self.faces.tobytes(),self.fibres,self.weave))

def skin_visibility(v,height):
    """Rest-space accessibility of the skin, for all AF tiers.

    Aggregate surfels at 1.55 mm spacing so denser triangle grids do not appear
    darker. Nearby samples above the tangent plane block some indirect light.
    Resolve from the four nearest surfels to suppress grid-shaped artifacts.
    """
    selected=(v['rgba'][:,3]==1)&(v['p'][:,2]>(height-247)*.001)
    ids=np.flatnonzero(selected)
    if len(ids)<96:return
    # Clothing, arm span and hair edits often leave the head unchanged.
    # Use the exact float32 surface as the cache key. A fresh shape, normal
    # or vertex order invalidates the cached visibility automatically.
    v['cavity'][ids]=_accessibility(v['p'][ids].tobytes(),v['n'][ids].tobytes())

@lru_cache(maxsize=4)
def _accessibility(position_bytes,normal_bytes):
    points=np.frombuffer(position_bytes,'<f4').reshape(-1,3)*1000
    dirs=np.frombuffer(normal_bytes,'<f4').reshape(-1,3)
    cell=np.floor((points-points.min(0))/1.55).astype('i8')
    key=cell[:,0]+(cell[:,1]<<16)+(cell[:,2]<<32)
    _,members,count=np.unique(key,return_inverse=True,return_counts=True)
    def average(x):
        return np.column_stack([np.bincount(members,weights=q)/count for q in x.T]).astype('f')
    p=average(points);norm=average(dirs)
    norm/=np.maximum(1.e-6,np.linalg.norm(norm,axis=1))[:,None]
    tree=cKDTree(p)
    out=np.zeros(len(p),'f')
    for i in range(0,len(p),3072):
        c=p[i:i+3072]
        distance,near=tree.query(c,k=min(67,len(p)))
        d=distance[:,1:].astype('f')
        rays=p[near[:,1:]]-c[:,None,:]
        cosine=np.einsum("nkj,nj->nk",rays,norm[i:i+len(c)])/np.maximum(.01,d)
        weight=np.maximum(0,1-d*.09)
        blocked=(np.clip(cosine-.077,0,1)*weight).sum(1)
        out[i:i+len(c)]=np.clip(3.24*blocked/np.maximum(5.,weight.sum(1)),0,1)
    visibility=np.empty(len(points),dtype=np.uint8)
    for i in range(0,len(points),32768):
        sl=slice(i,i+32768)
        d,nearest=tree.query(points[sl],k=4)
        k=1/(.62+d*d)
        visibility[sl]=np.rint(255*(k*out[nearest]).sum(1)/k.sum(1)).astype('u1')

    visibility.flags.writeable=False
    return visibility

def grid(src,key):
    rows=src[src['rgba'][:,3]==key]
    cols=len(np.unique(rows['uv'][:,0]))
    n=len(np.unique(rows['uv'][:,1]))
    assert len(rows)==n*cols*2
    return rows['p'].reshape(2,n,cols,3).mean(0)

def sample(a,v,u,wrap):
    coords=np.broadcast_arrays(v*(len(a)-1),u*(a.shape[1]-int(not wrap)))
    return np.stack([map_coordinates(a[:,:,j],coords,order=1,mode='grid-wrap' if wrap else 'nearest') for j in range(3)],-1)

def bind_figure(root,src,vert,settings,layered=False,*,template=None):
    # Start from the registered collision supports and pressure rings only.
    # Rebuild every hem and cape pin and their metric lengths for this cut.
    # The AF scale room writes the first 4206 floats of the carrier
    # directly from the current AF body. Rebuild the sampled outer layers.
    rig=(np.fromfile(root/'cloth/A02.rig',dtype='<f4',count=4206) if template is None
         else np.asarray(template,dtype='<f4').copy())
    if len(rig)!=4206 or rig[0]!=2602 or rig[2]!=1:raise ValueError('rebuild AF carrier')
    height=settings.get('height-mm',1623.)
    span=settings.get('span-mm',1622.)
    hip=height*settings.get('hip-ratio',.529)
    frame=settings.get('frame',1.)
    def remap(q):
        z=q[...,2]*1000.
        q[...,2]=np.interp(z,[0,74,858.49,1235,1623],[0,74,hip,height-388,height])*.001
        q[...,0]*=frame
    remap(rig[3:6])
    arms=rig[6:24].reshape(2,3,3)
    arms[:,:,2]=(height-317.32)*.001
    shoulder=117.57*frame;wrist=span/2-164.75
    arms[:,:,0]=np.array([-1.,1.])[:,None]*np.array([shoulder,shoulder+(wrist-shoulder)*.5204,wrist])*.001
    legs=rig[24:88].reshape(8,8)
    remap(legs[:,:3]);remap(legs[:,3:6])
    legs[:,6:]*=frame
    # The T-pose piece metadata (UV and layer id) comes from the generator,
    # so binding does not depend on hard-coded tessellation counts.
    skirt=grid(src,33);cape=grid(src,46)
    panels=[]
    for panel in range(4):
        u=(np.linspace(0,1,W)+panel%2)*.25
        u=(.25+(-1 if panel<2 else 1)*u)%1.
        panels.append(sample(skirt,np.linspace(0,1,H)[:,None],u[None,:],True))
    hem=np.array(panels).reshape(-1,3)
    back=sample(cape,np.linspace(0,1,CH)[:,None],np.linspace(1,0,CW)[None,:],False).reshape(-1,3)
    upper=src['p'][src['rgba'][:,3]==41]
    gap=cKDTree(upper).query(hem)[0]
    offset=88
    rig[offset:offset+MAIN*4]=np.column_stack((hem,np.clip((gap-9)*.72,0,115))).ravel()*.001
    offset+=MAIN*4
    rig[offset:offset+CW*CH*3]=back.ravel()*.001
    # The neutral wind trial has no waist cinch. The band geometry follows
    # body size, but no unrelated band motion is transferred to the skirt.
    offset+=CW*CH*3
    for j in range(5):
        section=rig[offset+1:offset+169].reshape(24,7)
        remap(section[:,:3]);offset+=169
    # A sewn patch and its lining share pattern coordinates. Inverse
    # distance in world space jumps across adjacent folds and seams.
    def attach(mask,base,cols,rows,u,v):
        x=np.clip(u,0,1)*(cols-1);y=np.clip(v,0,1)*(rows-1)
        i=np.minimum(x.astype(np.int32),cols-2);j=np.minimum(y.astype(np.int32),rows-2)
        a=(base+j*cols+i)[:,None]
        vert['indices'][mask]=a+np.array([0,1,cols,cols+1])
        dx=x-i;dy=y-j
        w=np.column_stack(((1-dx)*(1-dy),dx*(1-dy),(1-dx)*dy,dx*dy))
        # Cumulative rounding gives an exact partition of the 32000 units.
        vert['weights'][mask]=np.diff(np.rint(np.cumsum(w,axis=1)*32000),axis=1,prepend=0)
    def panel(mask,u,v):
        delta=(u+.25)%1.-.5
        t=np.abs(delta)*4
        back=(t>=1).astype(np.int32)
        piece=(delta>0).astype(np.int32)*2+back
        attach(mask,1+piece*W*H,W,H,t-back,v)

    mat=src['rgba'][:,3]
    body=mat==33
    panel(body,*src['uv'][body].T)
    overlap=mat==47
    u,v=src['uv'][overlap].astype(float).T
    panel(overlap,(.245+u*2.41+.064*np.sin(2.93*v))/(2*np.pi),v*(.811+.041*np.sin(5*u)))

    # Project sewn hems and embroidery into the rest grid. Work on the
    # two-dimensional parameterization so the entire trim follows one fold.
    trim=np.isin(mat,[48,49])
    pts=src['p'][trim]
    nrow,ncol=skirt.shape[:2]
    _,idx=cKDTree(skirt.reshape(-1,3)).query(pts)
    x=(idx%ncol).astype(float);y=(idx//ncol).astype(float)
    for _ in range(4):
        i=np.floor(x).astype(int)%ncol;j=np.minimum(y.astype(int),nrow-2)
        dx=(x-np.floor(x))[:,None];dy=(y-j)[:,None]
        left=skirt[j,i];across=skirt[j,(i+1)%ncol]-left
        down=skirt[j+1,i]-left
        twist=skirt[j+1,(i+1)%ncol]-left-down-across
        d=pts-(left+dx*across+dy*down+dx*dy*twist)
        ux=across+dy*twist;uy=down+dx*twist
        def dot(a,b):return np.einsum('ij,ij->i',a,b)
        xx=dot(ux,ux);yy=dot(uy,uy);xy=dot(ux,uy)
        a=dot(d,ux);b=dot(d,uy);det=np.maximum(1.e-8,xx*yy-xy*xy)
        x+=(a*yy-b*xy)/det
        y=np.clip(y+(b*xx-a*xy)/det,0,nrow-1)
    panel(trim,x/ncol,y/(nrow-1))
    for code in (46,50,51):
        mask=mat==code
        u,v=src['uv'][mask].astype(float).T
        if code==50:u=(src['p'][mask,0]<0).astype(float)
        if code==51:u,v=v,np.ones_like(v)
        attach(mask,CAPE,CW,CH,1-u,v)
    assert vert['indices'].max()<1540
    if not layered:
        rig[0]=2601
        return rig.tobytes()

    # Include the final hip and satchel supports and the two shell walls.
    # All distances in the contact payload are metres.
    rig[0]=2602
    garment=np.isin(mat,[33,47,48,49])
    v=vert[garment]
    samples=np.column_stack((src['p'][garment]*.001,v['indices'].astype('i4')-1,v['weights']))
    if np.any(v['indices']<1) or np.any(v['indices']>MAIN) or np.any(v['weights'].sum(1)!=32000):
        raise ValueError('bad body binding')
    bag=bag_frame(src,mat)
    hem_height=src['p'][mat==8,2].min()*.001
    header=np.asarray([len(upper),len(samples),*bag,hem_height],'<f4')
    return b''.join((rig.tobytes(),header.tobytes(),(upper*.001).astype('<f4').tobytes(),samples.astype('<f4').tobytes()))

def bag_frame(src,mat,*,with_range=False):
    # Only the deep leather gusset spans both the width and height of the
    # satchel. Derive its bearing plane from the actual rotated part.
    leather=mat==35
    edges=np.flatnonzero(np.diff(np.r_[False,leather,False])).reshape(-1,2)
    for start,end in edges:
        pts=src['p'][start:end].astype(float)*.001
        size=np.ptp(pts,axis=0)
        if not (.1<size[2]<.235 and size[0]>.09 and pts[:,1].mean()>.08):continue
        _,axes=np.linalg.eigh(np.cov(pts.T))
        normal=axes[:,0]
        if normal@pts.mean(0)<0:normal=-normal
        right=np.cross(normal,[0.,0.,1.])
        right/=np.linalg.norm(right)
        up=np.cross(right,normal)
        local=pts@np.column_stack((right,normal,up))
        planes=np.concatenate((normal,right,up,local.min(0),local.max(0)))
        if with_range:
            # Figure.cpp emits the gusset followed by the flap, keeper,
            # letter and seal as a single attached group.
            end=np.flatnonzero(~np.isin(mat[start:],[34,35,36,37,38,40]))
            return planes,slice(start,start+int(end[0]) if len(end) else len(mat))
        return planes
    raise ValueError('missing satchel support')

def generated(binary,root,full,settings=None,tier='preview',motion=True):
    opts=settings or {}
    args=[str(binary),'--out','-','--wear','full' if full else 'base','--hair','on' if opts.get('hair',int(full)) else 'off','--tier',tier]
    for k in (*GEOMETRY,'seed'):
        if k in opts:args.extend(['--'+k,str(opts[k])])
    raw=subprocess.run(args,capture_output=True,check=True,timeout=15).stdout
    magic,n,nt,width=struct.unpack_from('<4I',raw)
    if magic!=0x31524641 or width!=SOURCE.itemsize or len(raw)<16+n*width+nt*4+12:raise ValueError('mesh buffer')
    src=np.frombuffer(raw,SOURCE,n,16)
    v=np.zeros(n,VIEW)
    v['p']=src['p']*.001;v['n']=src['n'];v['rgba']=src['rgba']
    v['expr']=np.rint(src['expr']*1000).astype('<i2')
    m=src['rgba'][:,3]
    kind=np.full(n,5,'u1')
    for k,ids in [(1,[0,13,14,15,43]),(2,[4,5,6,7]),(3,[1,2,16,17]),(4,[9,20,24,25,36,42,48,51]),(6,[3,21]),(7,[28,34,35,37,44])]:
        kind[np.isin(m,ids)]=k
    # Unclothed body studies are neutral, untextured technical forms.
    if not full:
        kind[(src['p'][:,2] < opts.get('height-mm',1623.)-263) & (kind==1)]=8
    v['rgba'][:,3]=kind
    v['part'][kind==3]|=1
    # Material 43 is fingernail keratin and belongs to the skin layer.
    v['part'][(m>=29)&(m!=43)]|=2
    v['part'][np.isin(m,[8,18,32,33,46,47,49])]|=4
    # High bits identify inspection layers without borrowing cloth node IDs.
    # The low bits still mean hair, clothing and woven material respectively.
    if full:
        v['part'][np.isin(m,[46,50,51])]|=8    # long rear cape and piping
        v['part'][m==33]|=16                    # main skirt
        v['part'][m==41]|=32                    # hose
        v['part'][np.isin(m,[47,48,49])]|=64   # overlay and hem
        v['part'][m==32]|=128                   # outer bodice
    skin_visibility(v,opts.get('height-mm',1623.))
    solver=Path(binary).parent/'af_cloth'
    if not (full and motion and solver.is_file()):solver=None
    rig=bind_figure(root,src,v,opts,solver is not None) if full and motion else None
    # Packed root-to-tip coordinates. The renderer generates camera-facing
    # microribbons in the vertex shader. Only the studio tier needs head hair.
    off=16+n*width+nt*4
    magic,count,steps=struct.unpack_from('<III',raw,off)
    assert magic==0x31474641 and steps==32
    guide=np.frombuffer(raw,dtype=[('mat','<u2'),('dye','<u2'),('point','<f4',(32,4))],offset=off+12,count=count)
    weave=raw[off+12+guide.nbytes:]
    if len(weave)!=(256*256*4 if full else 0):raise ValueError('Twill tile size')
    if tier=='preview':guide=guide[(guide['mat']==21)|(guide['mat']==3)|(np.arange(count)%4==0)]
    points=guide['point'].copy()
    points*=np.array([-.01,-.01,.01,.01],dtype='f')
    points[:,:,1]+=.0029
    points[:,:,2]+=.001*(opts.get('height-mm',1623.)-397.1045)
    # Sign encodes facial vs scalp strand; lighting uses the guide tangent.
    points[(guide['mat']==3)|(guide['mat']==21),:,3]*=-1
    return Mesh(v,np.frombuffer(raw,'<u4',nt,16+n*width),rig,points.tobytes(),weave,solver)

def simulate(root,mesh,wind=1.85):
    if not mesh.rig:raise ValueError('No worn garment')
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as scratch:
        rig=Path(scratch)/'fit.rig';rig.write_bytes(mesh.rig)
        proc=subprocess.run([str(mesh.solver or root/'cloth/ScaleCloth'),str(rig),'0',str(wind),'1'],
                            stdin=subprocess.DEVNULL,capture_output=True,timeout=12,check=True)
    header,stream=proc.stdout.split(b'\n',1)
    meta=json.loads(header);assert meta['mainAccepted']>0 and meta['nodes']==1540 and meta['frames']==121
    if max(meta[k] for k in ('bodyMm','seamMm','pinMm','contactMm'))>.5:raise ValueError('Invalid constraint residual')
    raw=np.frombuffer(stream,'<f4').reshape(121,1540,3)
    data=np.zeros((121,1540,4),'<f4')
    data[:,:,:3]=raw[:,:,[0,2,1]]*[1,-1,1]
    if mesh.solver is not None and not meta.get('layerSamples'):raise ValueError('missing contact solve')
    if mesh.weave and mesh.solver is None:
        # Bind the covered upper return of the long cape to the yoke.
        # Only the cloth below the actual short hem can stream backwards.
        rest=np.frombuffer(mesh.rig,'<f4',CW*CH*3,(88+MAIN*4)*4).reshape(CH,CW,3)
        short=mesh.v['p'][(mesh.v['part']&7)==4]
        if len(short):
            drop=short[:,2].min()-rest[:,:,2]
            ease=np.clip((drop+.005)/.115,0.,1.)
            data[:,CAPE:CAPE+CW*CH,:3]*=(ease*ease*(3-2*ease)).reshape(1,CW*CH,1)
    assert np.isfinite(data).all() and not np.any(data[0])
    return meta,data
