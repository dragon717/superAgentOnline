"""Retarget the original occupational patterns to the new neutral T-pose.
Each wearable is a separate Outfit.* part. No tool, garment, or boot changes
the anatomical measurement layer. Local convention: millimetres, +Y front.
"""
import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.interpolate import PchipInterpolator
from atelier import Model,gl,unit,norm,ramp,bell,vnorm,X,Y,Z,PI
from surfaces import sweep,path_ring,ellipsoid,tube,grid,shell
from resident_scale import intersection
from resident_builds import mesh

def export(key,v,f,tone,n=None):
    f=f.reshape(-1,3)
    if n is None:n=vnorm(v,f)
    return mesh('Outfit.'+key,v,f,n,tone)

# Shell, contrast woven panel, vest/coat, trim and footwear values in grey.
GREY=[(.63,.34,.29,.82,.25),(.88,.48,.31,.82,.26),(.91,.47,.32,.74,.29),
      (.68,.30,.23,.69,.19),(.47,.31,.24,.62,.21),(.84,.43,.29,.8,.24),
      (.34,.32,.21,.70,.23),(.68,.4,.22,.79,.17)]

class Patterns:
    def __init__(self,build,parts):
        self.b=build;self.i=i=build.i
        self.code=build.code
        self.src={k:(a,t) for k,a,t in parts}
        self.shirt,self.middle,self.dark,self.light,self.boot=GREY[i]
        self.s=build.sz;self.el=build.el[0]+build.shift*.55;self.cx=build.wr[0]-31.
        self.torso=build.hip+[183,178,194,179,115,141,141,163][i]
        self.pull=Model(i);self.tones={}
    def band(self,key,sg,start,stop,thick,tone,ridges=0.):
        m=self.pull;b=self.b
        station=np.linspace(start,stop,15)
        rings=[]
        angle=np.linspace(0,2*PI,56,endpoint=False)*sg
        ray=np.stack([np.cos(angle),np.sin(angle)],1)
        for i,axis in enumerate(station):
            cut=intersection(self.tunicV,self.tunicF,sg*axis,0)
            if not len(cut):raise ValueError((self.code,key,axis))
            yz=cut[:,1:]-b.sh[1:]
            polar=np.arctan2(yz[:,1],yz[:,0]);rho=np.linalg.norm(yz,axis=1)
            order=np.argsort(polar);v=np.interp(angle,polar[order],rho[order],period=2*PI)
            v=gaussian_filter1d(v,1.25,mode='wrap')+thick
            v+=ridges*np.sin(angle*6.+(axis-start)*.03)
            rr=ray*v[:,None]+b.sh[1:]
            rings.append(np.c_[np.full(len(rr),sg*axis),rr])
        rings=np.array(rings)
        # Closed inner return. Keep rolled edging and cuff buttons separate.
        inner=rings.copy();inner[:,:,1:]=b.sh[1:]+(rings[:,:,1:]-b.sh[1:])*.96
        hull=np.concatenate([rings,inner[::-1]],axis=0)
        f=grid(len(hull),len(angle),True,True)
        dots=((vnorm(hull.reshape(-1,3),f).reshape(hull.shape)[:10,:,1:])*(hull[:10,:,1:]-b.sh[1:])).sum()
        if dots<0:f=f[:,::-1]
        m.add(key,hull,f)
        self.tones[key]=tone
        for ring in (rings[0],rings[-1]):path_ring(m,'CuffBinding',ring,1.92,8)
        self.tones['CuffBinding']=self.light
        if key in ('Vambrace','PlateCuff'):
            for ring in (rings[3],rings[-4]):
                edge=ring[np.argmax(ring[:,1])]
                ellipsoid(m,'Rivets',edge+[0,1,0],[4.3,2.6,4.3],steps=10,stacks=6)
                self.tones['Rivets']=.90
    def pauldrons(self):
        # Overlapping lames sit above each horizontal upper arm. The armpit
        # remains open. The rolled edges and paired rivets follow their plates.
        b=self.b
        for sg in (1,-1):
            for j,(left,span,r0,r1) in enumerate([(135,147,127,133),(261,73,120,106),(320,76,102,85)]):
                a=np.linspace(-1.89,1.87,55)[None,:]
                u=np.linspace(0,1,23)[:,None]
                r=r0+u*(r1-r0)+np.sin(u*PI)*(13.5 if j==0 else 7.)
                w=left+span*u+np.cos(a)*(11 if j else 17)+np.sin(a)*4
                dy=r*np.sin(a)*(1+.07*np.cos(u*PI))
                dz=r*np.cos(a)+3.*np.cos(3*a)
                if j==0:dz+=12.*bell(a,0,.48)*np.sin(u*PI)
                centre=self.s+3.
                patch=np.stack(np.broadcast_arrays(w*sg,b.sh[1]+dy,centre+dz),axis=2)
                guide=patch.copy();guide[:,:,0]=0;guide[:,:,1]-=b.sh[1];guide[:,:,2]-=centre
                shell(self.pull,'ShoulderPlate',patch,5.2,front=guide)
                for q in [patch[-1],patch[:,0],patch[:,-1]]:
                    tube(self.pull,'PlateEdge',q,2.66,pole=X+Y,cols=8)
                tube(self.pull,'PlateInset',patch[-4],1.92,pole=X,cols=8)
                for idx in [4,14,39,49]:
                    v=patch[-3,idx];n=unit(guide[-3,idx])
                    ellipsoid(self.pull,'Rivets',v+1.9*n,[4.2,4.2,4.2],steps=12,stacks=8)
        self.tones.update(ShoulderPlate=.63,PlateEdge=.94,PlateInset=.29,Rivets=.84)
    def sleeves(self):
        i=self.i
        for sg in [1,-1]:
            bound=self.cx-7
            if i in (2,7):
                self.band('Cuff',sg,bound-23,bound,4.7,self.dark,1.)
                self.band('Ribbon',sg,bound-58,bound-46,4.,self.middle)
            elif i in (1,3,4,6) and (i!=1 or sg<0):
                zone=110 if i==1 else 145 if i==3 else 155 if i==4 else 191
                self.band('PlateCuff' if i==6 else 'Vambrace',sg,bound-zone,bound,6.6,.58 if i==6 else self.dark)
                for k in range(2 if i!=6 else 3):
                    mid=bound-zone*(k+1)/(3 if i!=6 else 4)
                    self.band('Straps',sg,mid-6,mid+6,10.,.38 if i==6 else .19)
            else:
                self.band('Cuff',sg,bound-39,bound,4.,self.middle,1.)
                self.band('Ribbon',sg,self.el-4,self.el+24,5.2,self.shirt*.82,1.3)
        if i==6:self.pauldrons()
        for key in self.pull.mesh:
            p,f,n=self.pull.combined([key])
            yield export(key,p,f,self.tones[key],n)
