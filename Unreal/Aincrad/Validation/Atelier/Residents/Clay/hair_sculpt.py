"""Generate curves on the caller's AF surface. Coordinates in mm, +Y anterior."""
import json
import struct
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import gaussian_filter, gaussian_filter1d, map_coordinates

from atelier import (CODES, W, Model, PI, X, Y, Z, unit, norm, mix, ramp,
                     bell, polar, spline, gl, vnorm)
from portrait import surface_depth
from surfaces import grid, sweep, wrap_faces, section, axes

CENTRE = np.array([0.,-68.,19.])

def load_arrays(path):
    """Keep original float32 buffers, including the separate grayscale eye marks."""
    with open(path,'rb') as src:
        magic,v,size,jlen,typ=struct.unpack('<4sIIII',src.read(20))
        assert magic==b'glTF' and v==2 and size==path.stat().st_size
        data=json.loads(src.read(jlen))
        src.read(8)
        blob=src.read()
    def unpack(index):
        acc=data['accessors'][index]
        view=data['bufferViews'][acc['bufferView']]
        assert 'byteStride' not in view
        cols={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[acc['type']]
        dt={5126:'<f4',5125:'<u4',5123:'<u2'}[acc['componentType']]
        return np.frombuffer(blob,dt,acc['count']*cols,
            view.get('byteOffset',0)+acc.get('byteOffset',0)).reshape(-1,cols)
    for m in data['meshes']:
        p=m['primitives'][0]
        arrays={k:unpack(idx) for k,idx in p['attributes'].items()}
        yield m['name'],arrays,unpack(p['indices']).ravel()

class Scalp:
    """A polar depth field from the actual closed head surface, with a wrapped meridian."""
    def __init__(self,i,*,surface):
        self.i=i; self.code=CODES[i]
        v,f,self.o,self.scale=surface
        v=(v-self.o)/self.scale
        q=v-CENTRE
        a=np.arctan2(q[:,0],q[:,1])
        t=np.arctan2(norm(q[:,:2]),q[:,2])
        pts=np.c_[a*100,norm(q),t*100]
        seam=np.ptp(a[f],axis=1)>PI
        patch=pts[f[seam]].copy()
        patch[:,:,0]%=200*PI
        extra=np.vstack((patch.reshape(-1,3),patch.reshape(-1,3)-[200*PI,0,0]))
        tri=np.vstack([f[~seam],len(v)+np.arange(len(extra)).reshape(-1,3)])
        r=surface_depth(np.vstack([pts,extra]),tri,2,322,0,255)
        # The polar singularity is wholly inside the crown.
        r[:18]=np.median(r[18][r[18]>0])
        self.field=gaussian_filter(np.where(r>0,np.minimum(121.,r),87.),(1.85,2.2))
        self.face=surface_depth(v,f,4,98,116,123)
    def world(self,q):
        return np.asarray(q)*self.scale+self.o
    def depth(self,a,t):
        a,t=np.broadcast_arrays(a,t)
        a=(a+PI)%(2*PI)-PI
        return map_coordinates(self.field,[np.minimum(t,2.51).ravel()*200.,
            (a.ravel()*100+322)*2],order=1,mode='nearest').reshape(a.shape)
    def ray(self,q):
        u=unit(np.asarray(q)-CENTRE)
        a=np.arctan2(u[...,0],u[...,1])
        t=np.arctan2(norm(u[...,:2]),u[...,2])
        return u,self.depth(a,t)
    def seat(self,q,h=0.):
        d,r=self.ray(q)
        return CENTRE+d*(r+h)[...,None]
    def point(self,a,t,h=0.):
        a,t=np.broadcast_arrays(a,t)
        d=np.sin(t)[...,None]*polar(a)+np.cos(t)[...,None]*Z
        return CENTRE+d*(self.depth(a,t)+h)[...,None]
    def front(self,x,z):
        return map_coordinates(self.face,[(z+116.)*4,(x+98.)*4],order=1,mode='nearest')

def scalar(points,t):
    if np.ndim(points)==0:return np.full_like(t,points)
    return PchipInterpolator(np.linspace(0,1,len(points)),points)(t)

class Sculpt(Scalp):
    def __init__(self,i,*,surface):
        super().__init__(i,surface=surface)
        self.model=Model(i)
        self.rng=np.random.default_rng(122700+i*293)
        self.controls=[]
        self.part=[-20.,-7.,-4.,16.,-14.,-6.,-21.,-12.][i]
    def line(self,a):
        angle=np.abs(a)
        cut=np.interp(angle,[0,.31,.60,.85,1.15,1.36,1.52,1.80,2.,2.26,2.67,PI],
               [1.085,1.084,1.139,1.197,1.363,1.495,1.435,1.505,1.764,2.11,2.31,2.43])
        return cut+.022*np.sin(4*a+self.i*.5)+.009*np.sin(13*a)-.042*bell(a,self.part/73,.19)
    def foundation(self):
        # Low supporting volume. The final edge returns below skin, so the cap
        # can disappear into a changing hairline instead of ending as a brim.
        a=np.linspace(-PI,PI,160,endpoint=False)
        t=np.linspace(0.,1.,56)[1:,None]
        al=a+(1.-t)**2*.13*np.cos(2*a)
        phi=t*self.line(a)[None,:]
        height=7.8+1.6*np.sin(al*3+t*2)*np.sin(phi)+.43*np.cos(19*al+phi*3)*np.sin(phi)
        height=height*(1.-ramp(.71,1.,t))-1.62*ramp(.935,1.,t)
        rows=self.point(al,phi,height)
        top=self.point(0.,0.,7.8)
        rows=np.concatenate([rows,self.point(al[-1],phi[-1],-9.)[None]])
        m=len(a);u,w=wrap_faces(m)
        v=np.vstack([top,rows.reshape(-1,3),CENTRE])
        end=len(v)-1
        tri=np.vstack([np.c_[u*0,w+1,u+1],1+grid(len(rows),m),np.c_[u+end-m,w+end-m,u*0+end]])
        self.model.add('Hair.Underlay',self.world(v),tri)
    def stroke(self,key,controls,width,depth,*,pole=None,roll=0.,profile=None,
               plant=True,follow=.0,clear=0.,detail=1.,split=0,fine=False,steps=None):
        """Editable rail with a variable lenticular cross section. Incised
        planes follow the transported frame, including through free S curves."""
        rng=self.rng
        ctrl=np.asarray(controls,dtype=float).copy()
        if plant:ctrl[0]=self.seat(ctrl[0],-1.75)
        length=norm(np.diff(ctrl,axis=0)).sum()
        n=steps or max(23,min(98,round(length/(3.55 if fine else 3.85))))
        t=np.linspace(0,1,n)
        path=spline(ctrl,n,.78)
        if profile is None:
            profile=[.12,.84,1.,.94,.73,.50,.29,.012]
        amp=scalar(profile,t)
        w=amp*width;d=amp*depth
        if follow:
            direction,r=self.ray(path)
            dr=norm(path-CENTRE)
            mask=ramp(0,.105,t)*ramp(follow+.14,follow,t)
            reach=np.maximum(0.,r+d+clear-dr)*mask
            lift=gaussian_filter1d(reach,max(.66,n*.022))
            path+=direction*(lift*ramp(0,.049,t))[:,None]
        if pole is None:pole=unit(path[0]-CENTRE)
        s,b,tan=axes(path,pole,roll)
        if follow:
            # Orient wide strokes tangent to the skull, avoiding frame flips.
            radial=unit(path-CENTRE)
            wide=unit(np.cross(radial,tan))
            sign=np.where((wide*s).sum(1)>0,1.,-1.)
            weight=ramp(.08,.5,abs((wide*s).sum(1)))*ramp(follow+.1,follow-.32,t)
            s=unit(mix(s,wide*sign[:,None],(.70*weight)[:,None]))
            s=unit(s-tan*(s*tan).sum(1)[:,None])
            b=unit(np.cross(tan,s))
        cols=8 if fine else (40 if width>9 else 26 if width>4 else 14)
        theta=2*PI*np.arange(cols)/cols
        u=np.cos(theta)[None,:];v=np.sin(theta)[None,:]
        phase=rng.uniform(0,2*PI)
        warp=np.sin(t[:,None]*PI*1.34+phase)*.18
        if fine:
            relief=1.
        else:
            # Recesses drift laterally and die before the tip. The broad
            # crown of each strand remains readable from the opposite side.
            relief=1.+detail*(.072*np.cos(9.7*(u+warp)+phase)+.04*np.sin(19.4*(u-warp*.48)))
            for c in (-.49,.23,.76):
                relief-=detail*.122*bell(u,c+warp*.84,.122)
        points=path[:,None]+s[:,None]*(u*w[:,None])[...,None]+b[:,None]*(v*d[:,None]*relief)[...,None]
        # Move whole cross-sections, not individual tips, away from the
        # projected cheek / temple. Preserve the root at the forehead.
        if key not in ('Hair.Cascade','Hair.Nape','Hair.Gather','Hair.Tucks'):
            for _ in range(2):
                px,py,pz=points.transpose(2,0,1)
                face=ramp(-64.,-39.,py)*ramp(51.,33.,pz)*ramp(-120.,-69.,pz)*ramp(81.,66.,abs(px))
                if not np.any(face>.001):break
                normal,radius=self.ray(points)
                pen=(radius+2.35-norm(points-CENTRE))*face
                offset=np.maximum(0,pen.max(1))
                if np.max(offset)<.05:break
                offset=gaussian_filter1d(offset,1.15)*1.16
                out=unit(path-CENTRE)
                slide=out*offset[:,None]
                path+=slide;points+=slide[:,None]
        # Comb the low crossing forelocks back towards the bridge, not out
        # in front of the irises. Carry the whole cross-section and keep a
        # gap for the actual face and for the paired eyelid margins.
        if self.i>=4 and key in ('Hair.Fringe','Hair.Flyaways','Hair.Leading','Hair.Separation','Hair.Hairline'):
            x,y,z=points.transpose(2,0,1).copy()
            impact=ramp(5.,30.,y)*ramp(34.,7.,abs(z))
            central=ramp(36.,21.,abs(x))
            nx=x*(1.-(.44 if self.i==5 else .28)*central*impact)
            drift=ramp(26.,45.,y)*(9.+.85*np.maximum(0.,y-41.))
            recess=y-impact*(drift+.56*np.maximum(y-23.,0.))*central
            near=self.front(nx,z)
            forward=np.maximum(recess,near+3.9+.074*(y-33.))
            points[:,:,1]=np.minimum(y,forward)
            points[:,:,0]=nx
        # Keep the hidden side thick and the visible side softly ridged.
        sweep(self.model,key,self.world(points))
        self.controls.append((key,self.world(ctrl),width,depth,bool(plant)))
        if split:
            # Wisps share the parent tangent at the break and leave with
            # their own curvature and length. No detached fuzz at the roots.
            for j in range(split):
                k=rng.uniform(.12,.53)
                start=round(k*(n-1));frac=np.linspace(0,1,n-start)
                side=(-1. if j%2 else 1.)
                offset=rng.uniform(.53,.84)
                path2=path[start:]+s[start:]*(w[start:]*offset*side)[:,None]
                path2+=b[start:]*(d[start:]*(.25+.52*np.sin(PI*frac)))[:,None]
                path2+=s[start:]*(side*np.sin(PI*frac*.68)*frac**1.35*rng.uniform(3.2,9.1))[:,None]
                path2+=tan[start:]*(frac**2*rng.uniform(-12.,6.))[:,None]
                span=min(width*.145,rng.uniform(.51,1.14))
                if length>70:
                    self.stroke('Hair.Separation',path2[::max(1,len(frac)//8)],span,span*.64,
                         pole=b[start],plant=False,fine=True,steps=max(16,len(frac)))
        return path

def solid_panel(model,key,outer,inner,axis):
    """Join a combed outer grid to its hidden return in the opposite direction."""
    n,m=outer.shape[:2]
    f=grid(n,m,False)
    v=outer.reshape(-1,3)
    tri=v[f]
    if (np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])*axis.reshape(-1,3)[f[:,0]]).sum()<0:
        f=f[:,::-1]
    # Follow the actual oriented boundary, even if a guide reverses the winding.
    edges=np.stack([f,f[:,[1,2,0]]],axis=-1).reshape(-1,2)
    _,j,count=np.unique(np.sort(edges,axis=1),axis=0,return_index=True,return_counts=True)
    a,b=edges[j[count==1]].T
    k=len(v)
    wall=np.column_stack([b,a,a+k,b,a+k,b+k]).reshape(-1,3)
    model.add(key,np.vstack([v,inner.reshape(-1,3)]),np.vstack([f,f[:,::-1]+k,wall]))

def bank(h,key,rails,heights,widths,*,phase=0.,lift=1.,root=True):
    """Loft a solid over ordered guide rails. The grooves are modelled across
    the whole section and flow down to the shared tie or to a free hem."""
    from scipy.interpolate import CubicSpline
    guides=np.array(rails,float)
    n=90
    count=len(widths)
    m=22*count+1
    t=np.linspace(0,1,n)
    s=np.linspace(0,1,m)
    def loft(grid):
        up=CubicSpline(np.linspace(0,1,len(grid)),grid,axis=0,bc_type='natural')(s)
        return CubicSpline(np.linspace(0,1,grid.shape[1]),up,axis=1,bc_type='natural')(t).swapaxes(0,1)
    target=loft(guides)
    height=loft(np.array(heights,float))
    r,rad=h.ray(target)
    # Vary the width of the valleys continuously down the head. The ridges
    # fan out from a shallow parting and disappear into the hairline.
    S=s[None,:];T=t[:,None]
    edge=np.cumsum(np.r_[0.,widths]);edge/=edge[-1]
    p=S+np.sin(PI*S)*np.sin(PI*T)*(.014*np.sin(9*T+phase)+.013*np.sin(11*S-4*T+phase))
    warp=PchipInterpolator(edge,np.arange(count+1))(p)
    wave=np.sin(warp*PI)**2
    ridge=(.73*wave**.58+.24*np.sin(warp*PI*2.+phase+T*1.44)**2+.03)
    scallop=(2.95+.8*np.sin(26*S+phase)+.57*np.cos(42*S-3*T))*ridge
    scallop+=.21*np.cos(PI*warp*7.1+T*2.)
    scallop-=.61*bell(np.sin(warp*PI),0.,.175)
    scale=ramp(0.,.105,T)*ramp(1.,.806,T)*ramp(0,.049,S)*ramp(1.,.946,S)
    rr=rad+height+scale*scallop*lift
    outer=CENTRE+r*rr[...,None]
    inner=CENTRE+r*(rad-3.5)[...,None]
    solid_panel(h.model,key,h.world(outer),h.world(inner),r)
    # Sampling the same surface for small details removes tangles through
    # the parting. A lifted rail crosses only a single adjacent crest.
    def path(bias,start=0.,end=1.,swing=0.,alt=0.):
        un=np.linspace(start,end,n)
        across=np.clip(bias+swing*np.sin(PI*un)*np.sin(5*un+phase),.008,.992)
        k=np.clip(np.interp(across,edge,np.arange(count+1)),0,count)
        pos=np.interp(k,np.arange(count+1),edge)
        coords=[un*(n-1),pos*(m-1)]
        q=np.column_stack([map_coordinates(outer[:,:,j],coords,order=1) for j in range(3)])
        q+=unit(q-CENTRE)*np.broadcast_to(np.asarray(alt),un.shape)[:,None]
        return q
    return path
