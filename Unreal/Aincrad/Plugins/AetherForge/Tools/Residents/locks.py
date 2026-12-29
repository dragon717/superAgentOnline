"""Split the free length of an AF lock in the transported cross-section.

The primary volume loses width where the secondary lock emerges. A wisp is
a narrower closed sweep, not a duplicate of the whole clump. A flyaway is
a third taper carried by a wisp. No part of this module animates the mesh.
"""
import numpy as np
from atelier import PI,unit,norm,ramp,vnorm
from surfaces import sweep

# How early a section may separate, and how far to continue the tip.
# An attached bank, a cap or a braided shaft is never cut into loose ends.
FALL={'Cascade','Length','HalfTail','Overfall','Sway','Brush','Lappets'}
CROP={'Nape','Crown','Arc','Whorl','Edge','Sweep','Cowlicks','Leading',
      'Temple','Fringe','Fall','Sidesweep','Bob','Underturn','EarBack','Windswept'}

def along(a,t):
    s=np.clip(t,0.,1.)*(len(a)-1);i=np.minimum(s.astype(int),len(a)-2)
    return a[i]+(a[i+1]-a[i])*(s-i)[:,None]

def cross_section(p):
    # The first and second harmonics recover the original section including
    # its roll, independent of the number and spacing of the control points.
    theta=np.arange(p.shape[1])*2*PI/p.shape[1]
    axis=p.mean(1)
    s=(2*np.cos(theta)[None,:,None]*p).mean(1)
    b=(2*np.sin(theta)[None,:,None]*p).mean(1)
    return axis,s,b

def fit_plait(h):
    """Give a shoulder braid enough arc length to slide around the jaw.

    Move all tied ends as a group. Carry the free tail and the lower tie by
    one translation so neither the ring nor the loose tips stretch.
    """
    if 'Hair.Plait' not in h.model.mesh:return
    root=np.median([q[-1] for key,q,*_ in h.controls if key=='Hair.Combed'],axis=0)
    knot=h.model.combined(['Hair.Binding'])[0].mean(0)
    advance=np.array([5.,20.,-1.])
    fall=np.array([8.,30.,-59.])
    axis=knot-root
    def warp(key,v):
        if key in ('Hair.Brush','Hair.Binding') or (key=='Hair.Separation' and v[0,2]<knot[2]+25.):
            return v+fall
        if key=='Hair.Plait' or (key=='Hair.Flyaways' and v[-1,2]<knot[2]+25.):
            # The braid gains length below the shoulder; keep its cross
            # section intact in the part that bends over the clavicle.
            cols=next((int(f[0,2])-1 for a,f,n in h.model.mesh[key] if v is a),0)
            def weight(mid):
                t=np.clip((mid-root)@axis/np.dot(axis,axis),0.,1.)
                return advance+(fall-advance)*ramp(.12,1.,t)[:,None]
            if cols:
                mid=v[:-2].reshape(-1,cols,3).mean(1)
                off=weight(mid)
                return v+np.vstack((np.repeat(off,cols,axis=0),off[0],off[-1]))
            return v+weight(v)
        if key in ('Hair.Combed','Hair.Banks','Hair.Nape','Hair.Separation'):
            return v+ramp(64.,15.,norm(v-root))[:,None]*advance
        return v
    for key,items in h.model.mesh.items():
        for i,(v,f,n) in enumerate(items):
            q=warp(key,v)
            if q is not v:items[i]=(q,f,vnorm(q,f))
    h.controls=[(key,warp(key,p),w,d,planted) for key,p,w,d,planted in h.controls]

def split(h):
    fit_plait(h)
    h.offsets={}
    for key,items in list(h.model.mesh.items()):
        name=key.split('.')[-1]
        long=name in FALL
        if not long and (name not in CROP or (h.i in (1,2,7) and name not in ('Fringe','Temple'))):continue
        if h.i==3 and name not in ('Brush','Windswept','EarBack','Fringe'):continue
        for j,(v,f,normals) in enumerate(items):
            cols=int(f[0,2])-1
            if cols<14 or (len(v)-2)%cols:continue
            p=v[:-2].reshape(-1,cols,3)
            line,wide,tall=cross_section(p)
            width=norm(wide).max()
            length=norm(np.diff(line,axis=0)).sum()
            if length<49 or width<3.4:continue
            rng=np.random.default_rng([10337,h.i,j,*key.encode('ascii')])
            # Leave some short tufts intact. Split a long bent mass into
            # unequal sections without a comb-tooth pattern at the ends.
            if not long and rng.random()>(.86 if name in ('Leading','Temple','Fringe','Cowlicks') else .48):continue
            strands=2 if long and width>7.1 else 1
            flip=(-1 if rng.random()<.5 else 1)
            u=np.linspace(0.,1.,len(p))
            yield_at=rng.uniform(.09,.21) if long else rng.uniform(.22,.43)
            amount=ramp(yield_at,yield_at+.32,u)
            a=(p-line[:,None])
            extent=(a*unit(wide)[:,None]).sum(-1)[:,:,None]
            partial=(.405 if strands==2 else .217)*amount[:,None,None]
            revised=line[:,None]+a*(1.-.139*partial)-partial*extent*unit(wide)[:,None]
            if strands==1:revised-=.115*amount[:,None,None]*flip*wide[:,None]
            v2=np.vstack((revised.reshape(-1,3),revised[0].mean(0),revised[-1].mean(0)))
            items[j]=(v2,f,vnorm(v2,f))
            for i in range(strands):
                sign=flip*(-1 if i else 1)
                start=yield_at+rng.uniform(-.056,.025)+i*.053
                last=rng.uniform(.876,1.) if i else rng.uniform(.926,1.)
                rows=max(18,round(len(p)*.70));t=np.linspace(0,1,rows)
                k=start+t*(last-start)
                base=along(line,k);ws=along(wide,k);zs=along(tall,k)
                tang=unit(np.gradient(base,axis=0))
                # The outer layer separates earlier. A smaller strand keeps
                # behind the silhouette, then escapes close to the very end.
                spread=ramp(0.,.29+.18*i,t)
                drift=rng.uniform(-.45,.45)+rng.uniform(.12,.43)*np.sin(t*PI*1.66+rng.uniform(0,PI))
                wide_gain=sign*(.125+spread*(.49+.054*np.cos(3*PI*t+i)))
                curve=base+ws*wide_gain[:,None]+zs*(spread*drift)[:,None]
                free=ramp(.44,.99,t)
                distance=min((.033 if long else .043)*length,12.)*rng.uniform(.46,1.13)
                lift=unit(ws)*sign*distance+unit(zs)*rng.uniform(-.59,.59)*distance
                curve+=lift*(free*(.70+.3*t))[:,None]
                curve+=tang*(free*distance*rng.uniform(-.9,1.28))[:,None]
                widthCurve=ramp(0.,.23,t)*.935+.046
                widthCurve*=1.-.987*ramp(.61+.10*i,1.,t)
                # Never collapse rings at the tips. Each swept hair is a
                # closed surface, with its own elliptical end cap.
                a=unit(ws)*np.maximum(.021,norm(ws)*widthCurve*rng.uniform(.294,.421))[:,None]
                b=unit(zs)*np.maximum(.016,norm(zs)*widthCurve*rng.uniform(.44,.74))[:,None]
                index=append(h,'Hair.Wisp',curve,a,b,14 if long else 10,(key,j),long)
                if rng.random()<(.77 if long else .53):
                    at=rng.uniform(.27,.58)
                    f0=np.linspace(0.,1.,max(16,rows//2));s=at+(1-at)*f0
                    root=along(curve,s);axis=unit(along(ws,s));back=unit(along(zs,s))
                    loose=ramp(.03,.86,f0)
                    offset=axis*sign+back*np.sin(1.73*PI*f0[:,None])
                    root+=offset*(loose*min(6.4,.019*length)*rng.uniform(.54,1.36))[:,None]
                    root+=unit(np.gradient(root,axis=0))*(loose*distance*rng.uniform(-1.33,1.16))[:,None]
                    size=(.013+rng.uniform(.19,.54)*(1-ramp(.18,1.,f0)))[:,None]
                    append(h,'Hair.Stray',root,axis*size,back*size*.61,8,('Hair.Wisp',index),False)
    return h

def append(h,key,line,a,b,n,parent,loose):
    t=2.*PI*np.arange(n)/n
    points=line[:,None]+a[:,None]*np.cos(t)[None,:,None]+b[:,None]*np.sin(t)[None,:,None]
    index=len(h.model.mesh.get(key,()))
    sweep(h.model,key,points)
    h.offsets[key,index]=(parent,loose)
    return index
