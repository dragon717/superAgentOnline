"""Split the outside of the broadest existing locks into shorter terminal fibres.

These are small tapering 3-D strokes. Their parent guide is the very lock
on which each fibre was constructed, including at an overlapping part.
"""
import numpy as np
from locks import along,append,cross_section
from atelier import norm,unit,PI,ramp

def finish(h):
    # Only use main strokes which already emitted at least one attached
    # wisp. A solid top knot, a clasp and an underlay never become guides.
    parents=list(dict.fromkeys(parent for (key,_),(parent,loose) in h.offsets.items()
                              if key=='Hair.Wisp'))
    # Braid lobes share one tied guide. Add shallow grooves and twists to
    # their surfaces instead of growing independent free tips at the tie.
    if 'Hair.Plait' in h.model.mesh:
        from atelier import vnorm
        for i,(v,f,n) in enumerate(h.model.mesh['Hair.Plait']):
            k=int(f[0,2])-1
            grid=v[:-2].reshape(-1,k,3)
            center=grid.mean(1,keepdims=True)
            u=np.linspace(0,1,len(grid))[:,None]
            a=np.arange(k)[None,:]*2*PI/k
            wave=(.035*np.cos(a*9.+u*6.)+.019*np.sin(a*14.-u*9.))*ramp(.0,.095,u)*ramp(1.,.885,u)
            grid+=(grid-center)*wave[...,None]
            h.model.mesh['Hair.Plait'][i]=(v,f,vnorm(v,f))
    limit=18 if h.i==1 else 256
    made=0
    for key,j in parents:
        v,f,_=h.model.mesh[key][j]
        cols=int(f[0,2])-1
        patch=v[:-2].reshape(-1,cols,3)
        line,wide,tall=cross_section(patch)
        reach=norm(np.diff(line,axis=0)).sum()
        if reach<56. or np.max(norm(wide))<3.6:continue
        rng=np.random.default_rng([4177,h.i,j,*key.encode('ascii')])
        strands=1 if reach>233. else 3 if h.i in (0,3) else 2
        for k in range(strands):
            if made>=limit:return
            t=np.linspace(0.,1.,18 if reach<150. else 25)
            a=rng.uniform(.085,.38)
            u=a+(rng.uniform(.828,1.)-a)*t
            # Draw a continuous filament along a real outer edge. It has
            # little lift at the root and loses thickness toward its tip.
            sign=-1. if (j+k)%2 else 1.
            phase=rng.uniform(0,2*PI)
            angle=.21*np.sin(t*PI*1.55+phase)+(.21 if k!=1 else 1.18)
            axis=along(wide,u);up=along(tall,u)
            radial=sign*(axis*np.cos(angle[:,None])+up*np.sin(angle[:,None]))
            b=along(line,u)
            outward=unit(radial)
            flare=ramp(.03,.66,t)
            height=rng.uniform(.82,4.1 if h.i not in (3,4,5) else 6.4)
            q=b+radial*(.78+.24*flare)[:,None]+outward*(flare*height)[:,None]
            tang=unit(np.gradient(b,axis=0))
            q+=unit(np.cross(tang,outward))*(np.sin(t*PI*2.3+phase)*flare*1.57)[:,None]
            q+=tang*(ramp(.69,1.,t)*rng.uniform(2.,min(12.,.088*reach)))[:,None]
            sz=rng.uniform(.225,.47)*ramp(0.,.18,t)*ramp(1.,.58,t)+.031
            side=unit(np.cross(tang,outward))*sz[:,None]
            append(h,'Hair.Stray',q,side,outward*sz[:,None]*.65,7,(key,j),False)
            made+=1
