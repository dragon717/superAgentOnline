"""Procedural sculpt tools. Local X is forward, Z is up. All distances in metres.
No image textures or view-dependent shapes. Each closed loft is an editable piece.
"""
from pathlib import Path
from collections import defaultdict
import sys, math, time, json
import numpy as np
from scipy.interpolate import CubicSpline, PchipInterpolator
from scipy.spatial.transform import Rotation
from skimage.measure import marching_cubes
from scipy.ndimage import gaussian_filter
import os
from cards import CARDS
ROOT=Path(os.environ['AF_GIANT_OUTPUT']) if 'AF_GIANT_OUTPUT' in os.environ else None
pi=np.pi
x=np.array((1.,0.,0.))
y=np.array((0.,1.,0.))
z=np.array((0.,0.,1.))
origin=np.zeros(3)
def unit(q):
    q=np.asarray(q,dtype=float);return q/np.maximum(np.linalg.norm(q,axis=-1,keepdims=True),1e-9)
def P(*a):return np.asarray(a,dtype=float)
def blend(a,b,t):return np.array(a)+(np.array(b)-a)*t
def smooth(a,b,t):
    t=np.clip((t-a)/(b-a),0,1);return t*t*(3-2*t)
def skew(v,n=1.):return np.sign(v)*np.abs(v)**n
def rot(rx=0,ry=0,rz=0):return Rotation.from_euler('xyz',(rx,ry,rz)).as_matrix()
def normal(v,t):
    fn=np.cross(v[t[:,1]]-v[t[:,0]],v[t[:,2]]-v[t[:,0]])
    return unit(np.stack([np.bincount(t.ravel(),weights=np.repeat(fn[:,k],3),minlength=len(v)) for k in range(3)],1))
def oriented(v,f):
    if np.einsum('ij,ij->',v[f[:,0]],np.cross(v[f[:,1]],v[f[:,2]]))<0:f=f[:,[0,2,1]]
    return f
class Sculpture:
    def __init__(self,specimen,card=None):
        self.name=specimen;self.card=card if card is not None else CARDS[specimen];self.parts=defaultdict(list)
        self.rng=np.random.default_rng(self.card.seed)
    def add(self,name,v,f,material='skin',bone='body'):
        v=np.ascontiguousarray(v,dtype=np.float32);f=np.ascontiguousarray(f,dtype=np.int32)
        if len(f)==0:return
        if not np.isfinite(v).all():raise ValueError(name)
        f=oriented(v,f)
        self.parts[(name,material,bone)].append((v,f))
    def save(self):
        if ROOT is None:raise RuntimeError('AF_GIANT_OUTPUT is a required destination for giant exports')
        arrays={};items=[];tcount=0
        for i,((name,material,bone),parts) in enumerate(self.parts.items()):
            vs,fs,acc=[],[],0
            for vert,face in parts:
                vs.append(vert);fs.append(face+acc);acc+=len(vert)
            v,f=np.vstack(vs),np.vstack(fs);arrays['v'+str(i)]=v;arrays['f'+str(i)]=f
            items.append([name,material,bone]);tcount+=len(f)
        arrays['parts']=np.array(items)
        target=ROOT/'versions'/(self.name+'-raw.npz')
        np.savez(target,**arrays)
        print(self.name,len(items),'groups',tcount,'triangles',target.stat().st_size,flush=True)
    def lathe(self,name,rings,material='skin',bone='body',cap=True):
        v=np.asarray(rings);m,n=v.shape[:2];v=v.reshape(-1,3)
        a=np.arange((m-1)*n);b=a+(a%n+1)%n-a%n
        f=np.vstack([np.array((a,b,b+n)).T,np.array((a,b+n,a+n)).T])
        if cap:
            p=(m-1)*n;q=np.arange(n);r=(q+1)%n
            f=np.vstack([f,np.array([r,q,np.full(n,len(v))]).T,np.array([p+q,p+r,np.full(n,len(v)+1)]).T])
            v=np.vstack((v,v[:n].mean(0),v[-n:].mean(0)))
        self.add(name,v,f,material,bone)
    def path(self,name,points,radii,material='skin',bone='body',n=12,steps=0,guide=None,facet=1.,flute=0.,rings=0.,rough=0.,warp=None):
        pts=np.atleast_2d(np.array(points,float))
        s=np.linspace(0,1,len(pts));t=np.linspace(0,1,steps or len(pts))
        if len(pts)>2 and steps: pts=CubicSpline(s,pts,axis=0)(t)
        r=np.asarray(radii,float)
        if r.ndim==0:r=np.full((2,2),r)
        elif r.ndim==1:r=np.array([r,r]).T
        if len(r)!=len(pts):r=PchipInterpolator(np.linspace(0,1,len(r)),r,axis=0)(t)
        a=unit(np.gradient(pts,axis=0))
        ref=unit(guide) if guide is not None else (z if abs(a[0,2])<.75 else y)
        b=[]
        for row in a:
            vec=ref-row*np.dot(ref,row)
            if np.linalg.norm(vec)<1e-5:vec=np.cross(row,x if abs(row[0])<.8 else z)
            ref=unit(vec);b.append(ref)
        b=np.array(b);c=np.cross(a,b)
        q=np.arange(n)[None,:]*2*pi/n;T=t[:,None]
        gain=1+flute*(.63*np.sin(7*q+.64*T)+.37*np.cos(13*q-.9*T))
        if rings:gain=gain-rings*(.4+.6*np.cos(T*60+.34*np.sin(3*q)+.21*np.sin(T*41)))**6
        if rough:gain=gain+rough*(np.sin(q*3+T*17)*.43+np.sin(q*9+T*39)*.35+np.cos(q*16-T*48)*.22)
        u=skew(np.cos(q),facet)*gain*r[:,0,None];v=skew(np.sin(q),facet)*gain*r[:,1,None]
        grid=pts[:,None,:]+u[...,None]*b[:,None,:]+v[...,None]*c[:,None,:]
        if warp is not None:grid=warp(grid,T,q)
        self.lathe(name,grid,material,bone)
    def lump(self,name,center,radius,material='skin',bone='body',n=18,m=12,pow=1.,R=None,warp=None):
        q=np.arange(n)[None,:]*2*pi/n;v=np.linspace(-pi*.5+.026,pi*.5-.026,m)[:,None]
        data=np.stack(np.broadcast_arrays(skew(np.cos(q)*np.cos(v),pow),skew(np.sin(q)*np.cos(v),pow),skew(np.sin(v),pow)),2)*radius
        if warp is not None:data=warp(data,v,q)
        if R is not None:data=data@R.T
        self.lathe(name,data+center,material,bone)
    def torus(self,name,center,radii,minor,material,bone,normal_axis=z,n=28,sides=7,ref=None):
        a=unit(normal_axis)
        if ref is None:ref=x if abs(a[0])<.87 else y
        b=unit(np.cross(a,ref));c=unit(np.cross(a,b));w,h=radii
        q=np.arange(n)[:,None]*(2*pi/n);t=np.arange(sides)[None,:]*(2*pi/sides)
        p=np.cos(q)[...,None]*b+np.sin(q)[...,None]*c
        g=center+b*(np.cos(q)*w)[...,None]+c*(np.sin(q)*h)[...,None]+minor*(p*np.cos(t)[...,None]+a*np.sin(t)[...,None])
        self.closed(name,g,material,bone)
    def closed(self,name,g,material,bone):
        k,n=g.shape[:2];a=np.arange(n*k);b=a+(a%n+1)%n-a%n
        f=np.vstack((np.array([a,b,(b+n)%(k*n)]).T,np.array([a,(b+n)%(k*n),(a+n)%(k*n)]).T))
        self.add(name,g.reshape(-1,3),f,material,bone)
    def block(self,name,center,size,material='stone',bone='body',chamfer=.04,R=None,chip=.0):
        # Chamfered voussoir, full volume at the rim. Variations are seeded
        # in physical units so the blocks do not all have identical edges.
        u,v,w=np.array(size)*.5;d=min(chamfer,u*.36,v*.36,w*.36)
        layers=[]
        for level,a in ((-w,d*.73),(-w+d,0),(w-d,0),(w,d*.73)):
            h=u-a;k=v-a;r=d*.86
            layers.append([(xx,yy,level) for xx,yy in ((h-r,k),(-h+r,k),(-h,k-r),(-h,-k+r),(-h+r,-k),(h-r,-k),(h,-k+r),(h,k-r))])
        g=np.array(layers)
        if chip:g+=self.rng.normal(0,d*chip,g.shape)
        if R is not None:g=g@R.T
        self.lathe(name,g+center,material,bone)
    def leaf(self,name,base,tip,wide,normal,width,height,material='plate',bone='body',seed=0,thin=False,kind=0,detail=1.):
        # Convex bevel rolls over a thick, recessed underside. The raised
        # median ridge and broken lip are sculpted in the surface itself.
        a=unit(np.array(tip)-base);b=unit(wide-np.dot(wide,a)*a)
        c=unit(np.cross(a,b));c*=1. if np.dot(c,normal)>0 else -1.
        n=24 if detail>=.9 else 12
        q=np.arange(n)[None,:]*2*pi/n;t=np.linspace(.004,.996,22 if detail>=.9 else 11)[:,None]
        blade=kind==1
        profile=np.array([.36,.89,1.,.91,.63,.23,.008]) if not blade else np.array([.7,.96,.91,.79,.57,.27,.008])
        if kind==2:profile=np.array([.35,.87,.99,1.,.91,.65,.015])
        widthFn=PchipInterpolator(np.linspace(0,1,len(profile)),profile)(t)
        edge=skew(np.cos(q),.79 if blade else .69)
        upper=np.sin(q)>0
        qz=skew(np.sin(q),.63)
        wobble=.044*np.cos(t*17+seed*8)+.035*np.sin(43*t+seed*2)
        profileWidth=widthFn*(1.+wobble)
        X=t+(.027+.029*kind)*np.cos(4.*q+seed)*np.sin(pi*t)*np.sin(2.8*t)
        Y=width*edge*profileWidth+width*.064*np.sin(t*4+seed)*np.sin(pi*t)
        ridge=.13*np.exp(-np.square(edge*4.5))+.11*np.abs(np.sin(8.5*edge+.9*np.sin(t*6.7+seed)))
        stria=.075*np.sin(31*edge+1.9*t+seed)*np.sin(3.84*t+.52)+.031*np.sin(67*edge-t*3)
        Z=height*widthFn*(np.where(upper,.96*qz+ridge+stria,.27*qz)-.18*edge**2)
        Z+=height*(.53*np.sin(pi*t)-.30*t**2)
        if thin:Z*=.55
        if blade:X-=.092*edge*np.sin(t*pi)
        g=base+(np.array(tip)-base)*X[...,None]+b*Y[...,None]+c*Z[...,None]
        self.lathe(name,g,material,bone)
    def strap(self,name,points,width,thick,normal,material='bronze',bone='body',steps=15):
        self.path(name,points,[(thick,width)]*len(points),material,bone,n=10,steps=steps,guide=normal,facet=.36)

class Volume:
    # Local smooth unions of hand-laid muscle masses, finished with a fine
    # isosurface. Distances are metres; all cutters operate in object space.
    def __init__(self,limits,step):
        self.origin=np.array(limits[0],float);self.step=step
        self.f=np.full(tuple(np.ceil((np.array(limits[1])-self.origin)/step).astype(int)+1),50.,np.float32)
    def pad(self,center,radius,k=.5,R=None,carve=False,power=2.):
        center=np.asarray(center,float);r=np.asarray(radius,float)
        ext=(r if R is None else np.abs(R)@r)*(1.+min(1.5,(k+self.step*2.)/min(r)))
        lo=np.maximum(0,((center-ext-self.origin)/self.step).astype(int))
        hi=np.minimum(self.f.shape,((center+ext-self.origin)/self.step).astype(int)+2)
        idx=tuple(slice(a,b) for a,b in zip(lo,hi))
        c=[np.arange(a,b,dtype=np.float32)*np.float32(self.step)+np.float32(o-m) for a,b,o,m in zip(lo,hi,self.origin,center)]
        X,Y,Z=c[0][:,None,None],c[1][None,:,None],c[2][None,None,:]
        if R is not None:
            X,Y,Z=[sum(q*float(mult) for q,mult in zip((X,Y,Z),row) if abs(mult)>1.e-7) for row in R.T]
        if power==2:
            d=np.sqrt((X/float(r[0]))**2+(Y/float(r[1]))**2+(Z/float(r[2]))**2)
        else:d=(np.abs(X/float(r[0]))**power+np.abs(Y/float(r[1]))**power+np.abs(Z/float(r[2]))**power)**(1./power)
        d=(d-1.)*float(min(r))
        a=self.f[idx]
        if carve:
            b=-d;result=np.maximum(a,b)
        else:b=d;result=np.minimum(a,b)
        fade=np.maximum(0.,k-np.abs(a-b))
        self.f[idx]=result+((.25 if carve else -.25)/max(k,.00001))*fade**2
    def muscle(self,a,b,r1,r2,k=.5,**kw):
        a=np.asarray(a);b=np.asarray(b);axis=unit(b-a)
        lateral=unit(np.cross(axis,x if abs(axis[0])<.81 else z));other=np.cross(axis,lateral)
        self.pad((a+b)*.5,(r1,r2,np.linalg.norm(a-b)*.5+min(r1,r2)*.58),k,np.column_stack((lateral,other,axis)),**kw)
    def finish(self,model,name,material,bone,warp=None,sigma=.48):
        if sigma:self.f=gaussian_filter(self.f,sigma)
        for d in range(3):
            if np.any(self.f.take((0,-1),d)<=0):print('CHECK BOUNDS',name,d,flush=True)
        v,f,_,_=marching_cubes(self.f,0,spacing=(self.step,)*3,allow_degenerate=False)
        v=np.asarray(v,dtype=float)+self.origin
        f=oriented(v,f)
        if warp is not None:v=warp(v,normal(v,f))
        model.add(name,v,f,material,bone)
        self.f=None
