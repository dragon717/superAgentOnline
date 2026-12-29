"""Oriented closed sweeps and thick cloth panels. The control paths are editable in mm."""
from atelier import *
from functools import lru_cache
@lru_cache(maxsize=160)
def grid(n,m,wrap=True,loop=False):
    ids=np.arange(n*m,dtype='i').reshape(n,m)
    if wrap:ids=np.column_stack((ids,ids[:,0]))
    if loop:ids=np.vstack((ids,ids[0]))
    a,b,c,d=ids[:-1,:-1],ids[:-1,1:],ids[1:,1:],ids[1:,:-1]
    return np.stack((a,b,c,a,c,d),axis=-1).reshape(-1,3)
def wrap_faces(k):
    return np.arange(k),np.roll(np.arange(k),-1)
def sweep(m,key,points,cap=True,flip=False):
    points=np.asarray(points);rows,cols,_=points.shape
    v=points.reshape(-1,3)
    f=grid(rows,cols)
    if cap:
        a,b=wrap_faces(cols);end=(rows-1)*cols
        v=np.vstack((v,points[0].mean(0),points[-1].mean(0)))
        f=np.vstack((f,np.stack((b,a,a*0+len(v)-2),1),np.stack((a+end,b+end,a*0+len(v)-1),1)))
    if flip:f=f[:,[0,2,1]]
    m.add(key,v,f)
def shell(m,key,points,thick=2.,wrap=False,front=None,reverse=False):
    """Make an open pattern into a solid with its own return walls."""
    points=np.asarray(points,float);n,k,_=points.shape
    f=grid(n,k,wrap)
    v=points.reshape(-1,3);normals=vnorm(v,f)
    if front is not None:reverse=np.sum(normals.reshape(n,k,3)*front)<0
    if reverse:normals=-normals;f=f[:,[0,2,1]]
    inside=v-normals*thick
    a=np.arange(n*k).reshape(n,k)
    if wrap:
        rim=np.r_[a[0],a[-1][::-1]];nxt=np.r_[np.roll(a[0],-1),np.roll(a[-1][::-1],-1)]
    else:
        rim=np.r_[a[0,:-1],a[:-1,-1],a[-1,:0:-1],a[:0:-1,0]]
        nxt=np.roll(rim,-1)
    if reverse:rim,nxt=nxt,rim
    # Chamfer lighting by sharing the surface with one supporting loop at the lip.
    b=len(v)
    side=np.column_stack((nxt,rim,rim+b,nxt,rim+b,nxt+b)).reshape(-1,3)
    m.add(key,np.vstack((v,inside)),np.vstack((f,f[:,::-1]+b,side)))
def basis(n):
    n=unit(np.asarray(n,dtype='d'))
    a=unit(np.cross(n,Z if abs(n[2])<.9 else X))
    return a,np.cross(n,a),n
def ellipsoid(m,key,c,r,axis=None,steps=28,stacks=16,power=1.):
    u,v,w=(X,Y,Z) if axis is None else axis
    body=np.linspace(-PI/2,PI/2,stacks+1)[1:-1,None]
    a=np.arange(steps)[None,:]*2*PI/steps
    def f(t):return np.sign(t)*np.abs(t)**power
    rows=(np.asarray(c)+(f(np.cos(body)*np.cos(a))*r[0])[...,None]*u+
           (f(np.cos(body)*np.sin(a))*r[1])[...,None]*v+(f(np.sin(body))*r[2])[...,None]*w)
    idx,idy=wrap_faces(steps);j=(stacks-2)*steps;l=j+steps
    t=np.vstack((grid(stacks-1,steps),np.stack((idy,idx,idx*0+l),1),np.stack((idx+j,idy+j,idx*0+l+1),1)))
    pts=np.vstack((rows.reshape(-1,3),np.array(c)-w*r[2],np.array(c)+w*r[2]))
    if np.dot(np.cross(u,v),w)<0:t=t[:,::-1]
    m.add(key,pts,t)
def section(x,count):
    if np.ndim(x)==0:return np.full(count,x,float)
    if len(x)==count:return np.asarray(x)
    return PchipInterpolator(np.linspace(0,1,len(x)),x)(np.linspace(0,1,count))
def axes(path,pole,roll=0.):
    path=np.array(path,dtype=float)
    tangent=unit(np.gradient(path,axis=0))
    if pole is None:pole=basis(tangent[0])[1]
    # Parallel transport the broad axis. Tracking the least rotated local frame
    # avoids a flip on tight waves and the vertical back section of a ponytail.
    s=np.empty_like(tangent);s[0]=np.cross(pole,tangent[0])
    if norm(s[0])<.01:s[0]=basis(tangent[0])[0]
    s[0]=unit(s[0])
    for j in range(1,len(s)):
        t=tangent[j-1]+tangent[j]
        s[j]=s[j-1]-t*(np.dot(t,s[j-1])/max(1.e-8,1.+np.dot(tangent[j],tangent[j-1])))
    s=unit(s)
    b=unit(np.cross(tangent,s))
    a=section(roll,len(s))[:,None]
    return s*np.cos(a)+b*np.sin(a),b*np.cos(a)-s*np.sin(a),tangent
def tube(m,key,path,wide=1.,deep=None,pole=None,roll=0.,cols=12,steps=None,power=1.,ridges=0.,cap=True):
    p=spline(path,steps) if steps else np.asarray(path,dtype=float)
    n=len(p)
    s,b,t=axes(p,pole,roll)
    ang=np.arange(cols)[None,:]*(2*PI/cols)
    u=np.linspace(0,1,n)[:,None]
    def f(x):return np.sign(x)*np.abs(x)**power
    width=section(wide,n);depth=width if deep is None else section(deep,n)
    ridge=1.+ridges*(np.sin(6*ang+u*3.)+.45*np.cos(10*ang+u*4.1))
    points=p[:,None]+(f(np.cos(ang))*width[:,None])[...,None]*s[:,None]+(f(np.sin(ang))*depth[:,None]*ridge)[...,None]*b[:,None]
    sweep(m,key,points,cap)
    return p
def torus(m,key,c,n,r,wire,ellip=1.,steps=42,cols=10,axis=None):
    u,v,w=basis(n) if axis is None else axis
    a=np.arange(steps)*2*PI/steps;b=np.arange(cols)*2*PI/cols
    d=u*np.cos(a)[:,None]+v*np.sin(a)[:,None]*ellip
    p=np.array(c)+d*r
    q=p[:,None]+wire*(unit(d)[:,None]*np.cos(b)[None,:,None]+w*np.sin(b)[None,:,None])
    f=grid(steps,cols,True,True)[:,::-1]
    if np.dot(np.cross(u,v),w)<0:f=f[:,::-1]
    m.add(key,q,f)
def rod(m,key,a,b,r,**kw):tube(m,key,[a,b],r,**kw)
def rounded_box(m,key,c,r,axis=None,power=.21,steps=24):
    ellipsoid(m,key,np.asarray(c),r,axis,steps=steps,stacks=12,power=power)
def path_ring(m,key,path,r,cols=9):
    p=np.asarray(path,float)
    if norm(p[0]-p[-1])<.01:p=p[:-1]
    # Closed spatial tube along seams or jewellery, use parallel frame near vertical direction.
    t=unit(np.roll(p,-1,axis=0)-np.roll(p,1,axis=0))
    e=np.eye(3)[np.argmin(np.max(abs(t),axis=0))]
    s=unit(np.cross(e,t));b=np.cross(t,s)
    a=(np.arange(cols)*2*PI/cols)[None,:,None]
    rows=p[:,None]+(s[:,None]*np.cos(a)+b[:,None]*np.sin(a))*r
    m.add(key,rows,grid(len(p),cols,True,True))
