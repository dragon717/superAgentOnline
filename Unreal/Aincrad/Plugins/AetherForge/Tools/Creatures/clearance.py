"""Fit the outer cloth to the range occupied by this animal over a stride."""
import numpy as np
from scipy.ndimage import maximum_filter, gaussian_filter, map_coordinates
from rigging import skeleton,skin
from walk import step


def envelope(x,y,h,pitch,clearance):
    # Conservatively sample an outer surface at the requested physical pitch.
    low=np.array([x.min(),y.min()])
    uv=(np.vstack((x,y))-low[:,None])/pitch
    size=np.ceil(uv.max(1)).astype(int)+1
    out=np.zeros(tuple(size))
    np.maximum.at(out,tuple(np.rint(uv).astype(int)),h)
    support=maximum_filter(out,size=5,mode='nearest')
    soft=gaussian_filter(support,1.3,mode='nearest')
    profile=np.maximum(soft,out)+clearance
    def sample(a,b):
        q=np.stack(np.broadcast_arrays(a,b))
        coords=(q-low.reshape([2]+[1]*(q.ndim-1)))/pitch
        return map_coordinates(profile,coords.reshape(2,-1),order=1,mode='constant',cval=0.).reshape(q.shape[1:])
    return sample


class Clearance:
    def __init__(self,card,surface):
        rig=skeleton(card)
        rest=np.asarray(list(rig.rest.values()))
        # Restrict measurement to the trunk and upper legs. The arms
        # cross this plane when walking but sit outside the sling.
        a,b,h=surface.T
        patch=surface[(h>468)&(h<1675)&(abs(a)<np.where(h>1360,249*card.chest,295))]
        index,weight=skin(patch,'body',rig,card)
        belt=rig.index('belt');chest=rig.index('chest')
        lower=(patch[:,2]<1294)
        upper=patch[:,2]>1160
        hip=[];ribs=[]
        limbs={}
        for side,label in [(-1,'L'),(1,'R')]:
            _,elbow,wrist,hand=card.arms(side)
            mask=(side*a>abs(elbow[0])-95.)&(h>1410.)&(h<1695.)
            limbs['wrist',side]=(surface[mask],rig.index('forearm'+label),[])
            mask=(side*a>56.)&(h>42.)&(h<650.)&(b<217.)
            limbs['shin',side]=(surface[mask],rig.index('calf'+label),[])
        bindings={name:skin(v,'body',rig,card) for name,(v,_,_) in limbs.items()}
        for phase in np.arange(24)/24.:
            world=step(rig,phase)[1]
            rot=np.array([world[key][1] for key in rig.rest])
            shift=np.array([world[key][0] for key in rig.rest])-np.einsum('kij,kj->ki',rot,rest)
            def apply(p,bone):return np.einsum('kij,kj->ki',rot[bone],p)+shift[bone]
            visible=sum(apply(patch,index[:,k])*weight[:,k,None] for k in (0,1))
            ribs.append((visible[upper]-shift[chest])@rot[chest])
            for name,(vertices,base,frames) in limbs.items():
                ids,w=bindings[name]
                moved=sum(apply(vertices,ids[:,k])*w[:,k,None] for k in (0,1))
                frames.append((moved-shift[base])@rot[base])
            # Pull a posed surface back through the coat's blend of belt,
            # moving thigh and base of the tail. The paper is fitted in
            # those coordinates, not to the bind-pose body alone.
            actual=visible[lower]
            q=patch[lower].astype(float)
            for _ in range(4):
                ids,w=skin(q,'belt',rig,card)
                estimate=apply(q,ids[:,0])*w[:,0,None]+apply(q,ids[:,1])*w[:,1,None]
                q+=(actual-estimate)@rot[belt]
            hip.append(q)
        self.limbs={name:np.vstack(data[2]) for name,data in limbs.items()}
        a,b,h=np.vstack(ribs).T
        self.front=[]
        for side in (-1.,1.):
            region=(side*b>0.)&(h<1668)
            self.front.append(envelope(a[region],h[region],b[region]*side,3.5,12.))
        shoulder=(a<-68.)&(h>1450)
        self.shoulder=envelope(a[shoulder],b[shoulder],h[shoulder],4.,12.)
        flank=(a>90.)&(h>1170.)&(h<1370.)
        self.side=envelope(b[flank],h[flank],a[flank],4.,14.)
        a,b,h=np.vstack(hip).T
        angle=np.arctan2(a,b)
        r=np.hypot(a,b)
        near=np.abs(angle)>np.pi-.23
        az=np.r_[angle,angle[near]-2*np.pi*np.sign(angle[near])]
        self.body=envelope(az*213.,np.r_[h,h[near]],np.r_[r,r[near]],6.,15.)

    def waist(self,points):
        x,y,z=points.T
        support=self.body(np.arctan2(x,y)*213.,z)
        gain=np.maximum(1.,support/np.hypot(x,y))
        return np.column_stack((x*gain,y*gain,z))

    def wrap(self,surface,h,layer):
        a,b,z=np.moveaxis(surface,-1,0)
        r=np.maximum(.01,np.hypot(a,b))
        az=np.arctan2(a,b)
        minimum=self.body(az*213.,z)+np.maximum(0.,layer-2.)*.85
        gain=np.maximum(0.,minimum-r)*np.clip((1160.-z)/58.,0.,1.)
        return surface+np.stack([gain*a/r,gain*b/r,np.zeros_like(z)],axis=-1)


    def section(self,limb,side,start,end):
        # Express the measured skin about the same sloping axis as the cuff.
        pts=self.limbs[limb,side]
        fore=limb=='wrist'
        axis=0 if fore else 2
        along=(pts[:,axis]-start[axis])/(end[axis]-start[axis])
        local=pts-start-along[:,None]*(end-start)
        a,b=(local[:,2],local[:,1]) if fore else (local[:,0],local[:,1])
        theta=np.arctan2(a,b);radius=np.hypot(a,b)
        near=np.abs(theta)>np.pi-.34
        az=np.r_[theta,theta[near]-2*np.pi*np.sign(theta[near])]
        length=abs(end[axis]-start[axis])
        scale=62. if fore else 94.
        profile=envelope(az*scale,np.r_[along,along[near]]*length,
                         np.r_[radius,radius[near]],3.65 if fore else 4.75,13.)
        def fit(point,extra):
            t=(point[...,axis]-start[axis])/(end[axis]-start[axis])
            centre=start+t[...,None]*(end-start)
            x,y,z=np.moveaxis(point-centre,-1,0)
            a=z if fore else x
            r=np.maximum(.1,np.hypot(a,y));angle=np.arctan2(a,y)
            clearance=profile(angle*scale,t*length)
            width=np.maximum(0.,clearance-r)+extra
            return point+(point-centre)*(width/r)[...,None]
        return fit
