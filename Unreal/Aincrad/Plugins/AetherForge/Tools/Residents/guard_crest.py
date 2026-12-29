"""K03: the high sweep counterbalances the shorter side of the part."""
import numpy as np
from atelier import ramp, bell, vnorm
from scipy.interpolate import PchipInterpolator

def sculpt(h):
    if h.i!=6:return
    def flow(world):
        p=(world-h.o)/h.scale
        x,y,z=p.T
        wide=ramp(-26.,31.,x)
        a=np.abs(x)
        near=ramp(-75.,23.,y)
        brow=bell(x,-13.,55.)*bell(z,62.,28.)*ramp(-34.,24.,y)
        crown=bell(x,17.,61.)*bell(z,103.,34.)*ramp(-100.,5.,y)
        temple=bell(a,71.,20.)*bell(z,5.,34.)*ramp(-64.,-8.,y)
        back=bell(a,54.,53.)*ramp(-55.,-137.,y)*ramp(30.,-28.,z)
        wing=ramp(55.,96.,a)*bell(y,-49.,52.)*bell(z,61.,48.)
        dx=(-7.*crown+1.*wide*near*bell(z,63.,33.)-np.sign(x)*ramp(86.,137.,a)*11.
            +np.sign(x)*2.*temple+np.sign(x)*3.0*back)
        dy=(-7.0*brow+4.2*temple-2.7*near*ramp(23.,100.,z)-4.*wing+5.*back)
        dz=(-3.4*brow+8.5*crown+wing*(12.*wide-12.)-8.*temple-9.*back
            -6.*ramp(-10.,-62.,x)*ramp(38.,104.,z))
        return h.world(p+np.column_stack([dx,dy,dz]))

    changes={}
    def arc(name,ids,offsets):
        curve=PchipInterpolator(np.linspace(0,1,len(offsets)),offsets)
        for i in ids:changes['Hair.'+name,i]=curve
    # Wide side (wearer's right). Offsets in mm along the root-to-tip arc.
    arc('Leading',[2,3],[[0,0,0],[2,6,5],[-2,5,-7],[-2,5,-8],[-1,10,-11],[-16,14,-7]])
    arc('Leading',[6,7,8,9],[[0,0,0],[4,0,-2],[4,-2,-3],[6,-6,0],[6,-4,0],[8,0,-5]])
    arc('Leading',[10,11],[[0,0,0],[0,1,-4],[-1,-3,-10],[-7,0,-9],[-7,4,-7],[-5,8,-5]])
    arc('Fringe',[4],[[0,0,0],[3,-1,-8],[5,-4,-13],[6,-3,-12],[4,4,-4],[2,0,-2]])
    arc('Fringe',[1],[[0,0,0],[8,0,-6],[6,1,-4],[2,5,-11],[2,2,-8],[0,0,-10]])
    # Distinct overlapping crests. Tuck their planting strokes into the part.
    arc('Leading',[0],[[0,0,0],[-6,3,2],[2,5,2],[8,1,4],[3,16,-6],[-3,13,-6]])
    arc('Leading',[1],[[0,0,0],[-2,4,-3],[5,8,-5],[4,6,-11],[-8,13,-16],[-14,8,-10]])
    arc('Leading',[4],[[0,0,0],[-4,3,7],[-5,11,-1],[-4,12,-6],[3,10,-20],[1,33,-26]])
    arc('Leading',[5],[[0,0,0],[6,2,1],[10,10,-8],[4,14,-6],[8,27,-21],[3,35,-26]])
    arc('Fringe',[0],[[0,0,0],[-4,0,-11],[-8,-1,-18],[-6,3,-13],[2,4,-6],[0,3,0]])
    arc('Fringe',[2],[[0,0,0],[5,-1,-6],[8,-1,-8],[6,1,-6],[-3,3,-7],[-10,5,-7]])
    arc('Fringe',[3],[[0,0,0],[3,-1,-4],[2,1,2],[6,3,6],[6,4,5],[3,1,5]])
    arc('Sweep',[0,1,2,3],[[0,0,0],[4,5,5],[2,17,6],[-6,14,-2],[-5,27,-7],[-3,33,-13]])
    arc('Cowlicks',range(16),[[0,0,0],[0,0,0],[0,0,1],[0,6,-14],[0,11,-35]])
    arc('Roots',range(18),[[0,-4,-7],[0,1,-8],[0,4,-8],[0,5,-9],[4,3,-9]])
    # Disturb the contour at different heights. These fine sweeps stay
    # attached at their original roots and lift independently above the part.
    arc('Flyaways',[1,3],[[0,0,0],[3,0,4],[6,9,9],[1,13,1],[-1,4,-8]])
    arc('Flyaways',[6,8],[[0,0,0],[-2,0,-2],[1,7,2],[3,16,-8],[5,7,-12]])
    arc('Flyaways',[22,24,26],[[0,0,0],[-2,3,6],[2,7,8],[3,14,-3],[-2,8,-8]])
    # Changes follow parent geometry through all descendants, including
    # the shorter offset strokes sprouting from an intermediate wisp.
    inherited={k:v[0] for k,v in h.offsets.items()}
    counts={}
    for key,*_ in h.controls:
        num=counts.get(key,0);counts[key]=num+1
        if key=='Hair.Separation':inherited[key,num]=parent
        else:parent=(key,num)
    def points(k):
        v,f,_=h.model.mesh[k[0]][k[1]]
        return v[:-2].reshape(-1,int(f[0,2])-1,3)
    def inherit(k):
        if k in changes or k not in inherited:return
        mother=inherited[k];inherit(mother)
        if mother not in changes:return
        p=points(k).mean(1)
        base=points(mother).mean(1)
        near=np.argmin(np.sum((base-p[0])**2,axis=-1))/(len(base)-1)
        changes[k]=lambda u:changes[mother](near+u*(1.-near))
    for child in inherited:inherit(child)
    for name,items in h.model.mesh.items():
        for i,(v,f,n) in enumerate(items):
            m=int(f[0,2])-1
            q=flow(v)
            path=changes.get((name,i))
            if path:
                rows=q[:-2].reshape(-1,m,3)
                d=path(np.linspace(0.,1.,len(rows)))
                rows+=d[:,None,:]
                q[-2:]+=d[[0,-1]]
            if name in ('Hair.Roots','Hair.Underlay'):
                # Seat the part gradually across a continuous scalp margin.
                local=(q-h.o)/h.scale
                x,y,z=local.T
                w=ramp(-31.,-4.,y)*ramp(65.,39.,np.abs(x))*ramp(81.,64.,z)
                if name=='Hair.Roots':
                    rows=(len(q)-2)//m
                    w*=np.r_[np.repeat(1.-ramp(.115,.30,np.linspace(0.,1.,rows)),m),1.,0.]
                    x+=w*(-4.2 if i<9 else 4.)
                else:
                    z-=w*9.2
                margin=52.+2.7*bell(x,-13.,13.)-.0049*(x+14.)**2+1.18*np.sin(.31*x+.7)
                rise=z-margin
                if name=='Hair.Roots':
                    y+=w*(h.front(x,z)+np.clip(.87*rise,-11.,24.)-y)
                else:
                    y+=w*(h.front(x,z)+np.clip(.63*rise,-7.,2.1)-y)
                q=h.world(local)
            items[i]=(q,f,vnorm(q,f))
    h.controls=[(key,flow(v),*rest) for key,v,*rest in h.controls]
