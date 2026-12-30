"""Anatomy and skin weights shared by fitting and animation export."""
import numpy as np
from scipy.spatial import cKDTree
from scipy.interpolate import CubicSpline
from forms import smooth
from specimen import Rig

def skeleton(c):
    r=Rig()
    r.running=c.running
    r.stride=1380. if r.running else 637.
    r.cycle=.72 if r.running else 1.24
    r.joint('pelvis',[0,0,995])
    r.joint('spine',[0,-19,1193],'pelvis')
    r.joint('chest',[0,-25,1455],'spine')
    r.joint('neck',[0,-34,1610],'chest')
    r.joint('head',[0,-26,1777],'neck')
    r.joint('jaw',[0,92,1793],'head')
    r.joint('belt',[0,0,1183],'pelvis')
    for s,suffix in [(-1,'L'),(1,'R')]:
        a='chest'
        for name,point in zip(('upperarm','forearm','hand','digits'),c.arms(s)):
            r.joint(name+suffix,point,a);a=name+suffix
        a='pelvis'
        for name,point in zip(('thigh','calf','foot','toe'),c.legs(s)):
            r.joint(name+suffix,point,a);a=name+suffix
    for j,point in enumerate(c.centreline()):
        r.joint('tail'+str(j),point,'tail'+str(j-1) if j else 'pelvis')
    return r

def skin(p,bone,r,c):
    a,b,h=p.T
    ids=np.zeros((len(p),4),dtype='<u2');wt=np.zeros((len(p),4),dtype='f')
    wt[:,0]=1
    def assign(sel,first,second='',t=0):
        ids[sel,0]=r.index(first)
        if second:
            ids[sel,1]=r.index(second)
            wt[sel,1]=np.clip(t[sel],0.,1.);wt[sel,0]=1.-wt[sel,1]
    if bone=='belt':
        assign(slice(None),'belt')
        for side,suffix in [(1,'R'),(-1,'L')]:
            hem=(h<1120)&(a*side>=0.)
            assign(hem,'belt','thigh'+suffix,smooth(1120.,702.,h)*smooth(11.,119.,abs(a))*.926)
        opening=(h<1060.)&(b< -125.)&(abs(a)<133.)
        assign(opening,'belt','tail0',smooth(1060.,829.,h)*.73)
    elif bone in r.rest:assign(slice(None),bone)
    elif bone=='crest':assign(slice(None),'neck','head',smooth(1660,1820,h))
    elif bone=='tail':
        q=np.linspace(0,7,1600);axis=CubicSpline(np.arange(8),c.centreline())(q)
        u=q[cKDTree(axis).query(p)[1]]
        k=np.minimum(6,np.floor(u).astype(int))
        ids[:,0]=k+r.index('tail0');ids[:,1]=ids[:,0]+1
        wt[:,1]=u-k;wt[:,0]=1-wt[:,1]
    elif bone=='body':
        assign(h<1286,'pelvis','spine',smooth(1040,1280,h))
        assign((h>=1286)&(h<1551),'spine','chest',smooth(1286,1458,h))
        assign((h>=1551)&(h<1690),'chest','neck',smooth(1551,1665,h))
        assign(h>=1690,'neck','head',smooth(1690,1770,h))
        mandible=(h>1680)&(h<1818)&(b>67)
        u=np.clip((b-86)/(47+172*c.muzzle),0,1)
        line=1799-18.7*np.sin(u*np.pi*.45)-4.5*np.sin(u*np.pi*2)
        assign(mandible,'head','jaw',smooth(76,196,b)*smooth(line+7,line-17,h))
        for side,suffix in ((1,'R'),(-1,'L')):
            width=side*a;arm=(width>175*c.chest)&(h>1382)&(h<1700)
            ab=c.arms(side);dist=width
            j,k,l=abs(ab[1][0]),abs(ab[2][0]),abs(ab[3][0])
            assign(arm&(dist<j-88),'chest','upperarm'+suffix,smooth(175*c.chest,300*c.chest,dist))
            assign(arm&(dist>=j-88)&(dist<k-62),'upperarm'+suffix,'forearm'+suffix,smooth(j-88,j+88,dist))
            assign(arm&(dist>=k-62)&(dist<l-16),'forearm'+suffix,'hand'+suffix,smooth(k-62,k+51,dist))
            assign(arm&(dist>=l-16),'hand'+suffix,'digits'+suffix,smooth(l-16,l+51,dist))
            leg=(width>0)&(h<1017)
            assign(leg&(h>691),'pelvis','thigh'+suffix,smooth(1017,848,h))
            assign(leg&(h<=691)&(h>308),'thigh'+suffix,'calf'+suffix,smooth(691,483,h))
            assign(leg&(h<=308)&(h>121),'calf'+suffix,'foot'+suffix,smooth(308,134,h))
            assign(leg&(h<=121),'foot'+suffix,'toe'+suffix,smooth(85,164,b))
    elif bone in ('toe','finger'):
        for side,suffix in [(1,'R'),(-1,'L')]:
            if bone=='toe':
                assign(a*side>=0.,'foot'+suffix,'toe'+suffix,smooth(58.,162.,b))
            else:
                palm=abs(c.arms(side)[3][0]);assign(a*side>=0.,'hand'+suffix,'digits'+suffix,smooth(palm-16,palm+51,abs(a)))
    elif bone in ('calf','wrist'):
        key='forearm' if bone=='wrist' else bone
        assign(a<0,key+'L');assign(a>=0,key+'R')
    else:raise ValueError(bone)
    return ids,wt
