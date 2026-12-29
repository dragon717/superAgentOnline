"""Procedural eyebrow and lash follicles on the evaluated AF skin and lid margins."""
from runtime import *
from planes import landmarks
from functools import lru_cache
from scipy.ndimage import map_coordinates,gaussian_filter,distance_transform_edt
from scipy.sparse.csgraph import connected_components
from atelier import adjacent
from portrait import surface_depth

@lru_cache(maxsize=8)
def _rings(n,k):
    j=np.arange(k,dtype=np.int32);a=np.arange(n-1)[:,None]*k+j;b=np.arange(n-1)[:,None]*k+(j+1)%k
    faces=np.stack((a,b,a+k,b,b+k,a+k),-1).reshape(-1,3)
    base=np.stack((j*0+n*k,(j+1)%k,j),1)
    tip=np.stack((j*0+n*k+1,j+(n-1)*k,(j+1)%k+(n-1)*k),1)
    return np.vstack((faces,base,tip))
def filaments(paths,radii,color):
    lines,n,_=paths.shape;k=5
    tangent=unit(np.gradient(paths,axis=1))
    ydir=np.where((abs(tangent[:,0,1])>.82)[:,None],Z,Y)
    wide=np.empty_like(paths);wide[:,0]=unit(np.cross(tangent[:,0],ydir))
    for j in range(1,n):
        w=wide[:,j-1];d=tangent[:,j]
        wide[:,j]=unit(w-d*np.sum(d*w,axis=1,keepdims=True))
    side=np.cross(tangent,wide)
    angle=np.arange(k)*2*PI/k
    direction=wide[:,:,None,:]*np.cos(angle)[None,None,:,None]+side[:,:,None,:]*np.sin(angle)[None,None,:,None]
    t=np.linspace(0,1,n)
    radius=radii[:,None]*(.974-.865*t**1.78)[None,:]
    v=paths[:,:,None,:]+radius[:,:,None,None]*direction
    v=np.concatenate((v.reshape(lines,n*k,3),paths[:,[0,-1]]),axis=1)
    normals=np.concatenate((direction.reshape(lines,n*k,3),-tangent[:,0:1],tangent[:,-1:]),axis=1)
    faces=_rings(n,k)[None,:,:]+np.arange(lines)[:,None,None]*(n*k+2)
    ink=np.broadcast_to(color[:,None,:],v.shape)
    return view(v.reshape(-1,3),faces.reshape(-1,3),ink.reshape(-1,3),6,n=normals.reshape(-1,3))

def lid_strip(src,f,q):
    # AF designates the black upper rail and upper lashes with the same
    # finish. Only retire the small, separate lash solids. Keep both rails.
    mat=src['rgba'][:,3]
    use=(mat==3)|(mat==15)
    t=f[use[f].all(1)]
    ids,faces=np.unique(t,return_inverse=True)
    n,labels=connected_components(adjacent(q[ids],faces.reshape(-1,3)),directed=False)
    rails={};keep=(mat!=21)&(mat!=3)
    for j in range(n):
        which=ids[labels==j]
        a=q[which]
        if np.ptp(a[:,0])<13:continue
        cols=len(np.unique(src['uv'][which,0]))
        assert (len(a)-2)%cols==0
        path=a[:-2].reshape(-1,cols,3).mean(1)
        sign=1 if a[0,0]>0 else -1
        rails[sign,mat[which[0]]==3]=path if abs(path[0,0])<abs(path[-1,0]) else path[::-1]
        keep[which]=True
    if len(rails)!=4:raise ValueError('missing AF lid rails')
    return keep,rails
def point_on(rail,t):
    arc=np.r_[0.,np.linalg.norm(np.diff(rail,axis=0),axis=1).cumsum()]
    return np.column_stack([np.interp(t,arc/arc[-1],p)for p in rail.T])

class Brow:
    def __init__(self,shape,eye,ipd):
        m=shape.m;c=self.c=shape.detail
        self.start=ipd*.5-.674*m.eyeWidth+.5*c.browGap
        self.stop=ipd*.5+.795*m.eyeWidth+c.tailLength
        self.heights=[m.brow[0]*.81+3.33+c.browHead,m.brow[1]*.95+1.14+c.browPeak,
                      m.brow[2]*.88+.72+c.browTail]
        self.peak=c.peakAt;self.eye=eye;self.scar=m.scar
        self.line=PchipInterpolator([0.,self.peak,1.],self.heights)
    def centre(self,u):return self.eye[2]+self.line(np.clip(u,0.,1.))
    def extent(self,u):
        return self.c.browWidth*(.93+.11*bell(u,.209,.28))*(1.-.933*ramp(.54,1.,u))
    def pigment(self,p,skin,colors,tint,base):
        x,y,z=p.T;a=abs(x);u=(a-self.start)/(self.stop-self.start)
        area=ramp(53.,74.,y)*skin
        # The old proxy eyebrow is painted on the coarse mesh. Lift it back
        # to bare skin before applying the new follicles and soft root shadow.
        dz=z-self.eye[2]
        restore=ramp(4.,12.,a)*ramp(65.,53.,a)*ramp(6.3,10.8,dz)*ramp(33.,24.,dz)*area
        colors[:]+=restore[:,None]*(tint-colors)
        d=z-self.centre(u)
        band=bell(d,.0,self.extent(u)*.487+.21)*ramp(-.02,.082,u)*ramp(1.02,.923,u)
        pigment=area*band*self.c.browFill*.814
        if self.scar:
            nick=ramp(2.2,.9,abs(x-(28.+.19*(dz-17))))*ramp(2.,11.,dz)*ramp(32.,23.,dz)
            pigment*=1.-nick;colors[:]+=nick[:,None]*area[:,None]*.62*(rgb('c38b77')-colors)
        colors[:]+=pigment[:,None]*(base-colors)
    def paths(self,sgn,sample,base,seed):
        c=self.c;count=312
        rng=np.random.default_rng(seed)
        u=(np.arange(count)+rng.uniform(.03,.97,count))/count
        # Use the same follicle positions at every density, so changing the
        # count never scrambles the surviving hairs.
        u*=.972
        row=rng.uniform(-1,1,count)
        width=self.extent(u)
        root=(self.stop-self.start)*u+self.start
        height=self.centre(u)+row*.488*width
        head=ramp(.196,.007,u);tail=ramp(.64,.99,u)
        t=np.linspace(0,1,11)[None,:]
        reach=(5.37+1.42*tail-4.27*head)*rng.uniform(.69,1.19,count)
        reach=np.minimum(reach,np.maximum(.45,self.stop-root+.46))
        rise=width*(.51*head-row*c.browFlow*.591-.095*tail)+rng.normal(0,.321,count)
        along=root[:,None]+t*reach[:,None]
        f=(along-self.start)/(self.stop-self.start)
        z=height[:,None]+(self.centre(f)-self.centre(u)[:,None])*.883
        z+=rise[:,None]*t+(.208+.165*head[:,None])*(np.sin(t*PI))
        y=sample(along*sgn,z)-.12+.33*ramp(0.,.247,t)+.296*np.sin(PI*t)
        paths=np.stack((along*sgn,y,z),axis=-1)
        active=rng.random(count)<c.browFill*(.94+.06*(1.-head))
        if self.scar and sgn>0:
            nick=28.+.19*(z-self.eye[2]-17.)
            active&=~(abs(along-nick)<.66).any(1)
        color=rng.uniform(.82,1.39,(count,1))*base[None,:]
        width=(.062+.021*(1.-tail))*(1-.21*head)*rng.uniform(.78,1.18,count)
        return paths[active],width[active],color[active]

def eyelashes(rail,side,upper,c,seed):
    rng=np.random.default_rng(seed)
    n=104 if upper else 53
    # Two staggered rows share the true curved lid margin.
    u=(np.arange(n)+rng.uniform(.05,.94,n))/n
    idx=rng.random(n)<c.lashFill
    u=.046+u*.844
    r=point_on(rail,u)
    r[:,1]+=.145+rng.uniform(-.085,.121,n)
    r[:,2]+=rng.uniform(-.10,.073,n)*(1 if upper else -1)
    v=ramp(.12,.79,u)
    length=c.lashUpper if upper else c.lashLower
    length*=((.46+.58*v)*(.91+.09*np.cos((u-.69)*6.)))*rng.uniform(.847,1.072,n)
    # Fan angle is lateral. Curl is the accumulated tangent rotation along
    # the shaft; changing one does not scale the other.
    a=side*np.deg2rad(c.fan*(1.45*v-.29)+rng.normal(0.,3.32,n))
    drift=(np.round(17*u)/17-u)*1.79
    t=np.linspace(.0,1.,12)[None,:]
    sweep=a[:,None]+side*c.bundle*drift[:,None]*t*13.
    beta=(1 if upper else -1)*np.deg2rad((rng.uniform(-6.,6.,n)+(3.8 if upper else 30.))[:,None]+(c.curl if upper else .53*c.curl)*t)
    tangent=np.stack((np.sin(sweep)*np.cos(beta),np.cos(sweep)*np.cos(beta),np.sin(beta)),axis=-1)
    step=(tangent[:,1:]+tangent[:,:-1])*(.5/(t.shape[1]-1))
    path=np.concatenate((r[:,None],r[:,None]+np.cumsum(step,axis=1)*length[:,None,None]),1)
    diam=c.shaft*rng.uniform(.86,1.21,n)*(1. if upper else .84)
    dye=rng.uniform(.68,1.24,(n,1))*np.array([41.,26.,29.])
    return path[idx],diam[idx]*.5,dye[idx]

def root_ink(shape):
    return rgb('372329')*.557+rgb(shape.c.swatch.hair)*.311

def skin_depth(q,f,skin,origin):
    """Front envelope in mm, shared by follicle creation and interactive projection."""
    faces=f[skin[f].all(1)]
    faces=faces[((q[faces,1]>28)&(abs(q[faces,2]-origin[2])<53)).all(1)]
    field=surface_depth(q-origin,faces.astype('i4'),4,87,22,47)
    absent=field<-295.
    if absent.all():raise ValueError('empty eyebrow footprint')
    field=field[tuple(distance_transform_edt(absent,return_indices=True,return_distances=False))]
    field=gaussian_filter(field,.78)
    return field

def prepare(shape,src,f,q,colors):
    c=shape.detail
    keep,rails=lid_strip(src,f,q)
    origin,ipd=landmarks(q,src['rgba'][:,3])
    brow=Brow(shape,origin,ipd)
    tint=rgb(shape.c.swatch.skin);brown=root_ink(shape)
    skin=(src['rgba'][:,3]==0)
    brow.pigment(q,skin,colors,tint,brown)
    field=skin_depth(q,f,skin,origin)
    def depth(x,z):
        return origin[1]+map_coordinates(field,[(z-origin[2]+22)*4.,(x-origin[0]+87)*4.],order=1,mode='nearest')
    all_parts=[];marks={}
    for side in (-1,1):
        head,body,peak,tail=brow.start,brow.start*.61+brow.stop*.39,brow.start*(1-brow.peak)+brow.stop*brow.peak,brow.stop
        strandWidth=lambda pos:(pos-brow.start)/(brow.stop-brow.start)
        if side==1:
            for name,pos in [('head',head),('body',body),('peak',peak),('tail',tail)]:
                h=float(brow.centre(strandWidth(pos)))
                marks[name]=[pos,float(depth(np.array([pos]),np.array([h]))[0]),h]
            for name,upper,t in [('rim',True,.48),('outer',True,.909),('inner',False,.0),('lowerRim',False,.39)]:
                marks[name]=point_on(rails[side,upper],np.array([t]))[0].tolist()
        for index,group in enumerate([brow.paths(side,depth,brown,23027+side),eyelashes(rails[side,True],side,True,c,410+side),
                                      eyelashes(rails[side,False],side,False,c,102+side)]):
            if len(group[0]):
                all_parts.append(filaments(*group))
                if hasattr(shape,'export_tags'):
                    shape.export_tags.append((61+index,len(all_parts[-1][0])))
                if side==1:
                    strips=group[0];line=strips[len(strips)*2//3]
                    for name,t in [[('flow',-1),('follicle',0)],[('upLash',-1),('curl',-2),('fan',-1),('shaft',6),('bundle',-1)],[('loLash',-1)]][index]:
                        marks[name]=line[t].tolist()
    shape.marks=marks
    # Return the cut set separately. Only the old independent sweeps are
    # replaced, so the head, tear line and eyelids keep the original seam.
    return keep,all_parts
