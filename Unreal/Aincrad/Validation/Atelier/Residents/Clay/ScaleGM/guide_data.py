"""Map the sculpted lock sweeps to planted 9-knot guides, without re-meshing."""
import numpy as np

SHORT,LOOSE,TEMPLE,FRINGE,PLAIT,TIED,DETAIL,RIBBON = range(8)
KNOTS=9
def sweeps(v,f):
    # Same topology as hair_sculpt.sweep, including its two end caps.
    breaks=np.r_[0,1+np.flatnonzero(f[1:,0]>np.maximum.accumulate(f.max(1))[:-1]),len(f)]
    for lo,hi in zip(breaks,breaks[1:]):
        start=int(f[lo,0]);end=int(f[lo:hi].max())+1
        cols=int(f[lo,2])-start-1
        if not 6<=cols<=80 or (end-start-2)%cols:continue
        p=v[start:end-2].reshape(-1,cols,3)
        if len(p)<5:continue
        mid=p.mean(1)
        q=np.linspace(0,len(p)-1,KNOTS)
        yield start,len(p),cols,np.column_stack([np.interp(q,np.arange(len(p)),a) for a in mid.T])

def properties(code,name,q):
    # A lock running back into a knot is anchored at both ends. Loose ends
    # and the brush below a plait stay free. Keep ties and the braid in place.
    if name in ('Gather','Tucks','EarFan','Overhang','Chignon','Wrap','Roots') or (
        code in ('A02','A03','K04') and name in ('Accents','Crest','Sweep','Whorl','Drape','Loose','Earline','Sideburn')
    ):return TIED,.64
    if name in ('Hairline','Fringe','Leading','Edge','MarketFringe','Bridge'):return FRINGE,.49
    if name in ('Temple','Sideburn','Earline','EarBack','Lappets','MarketTemple','MarketPart'):return TEMPLE,.67
    if name in ('Length','Cascade','Overfall','HalfTail','Sway','Brush'):return LOOSE,1.
    if name=='Flyaways':
        if code=='A04' and q[0,2]<0 and q[-1,2]<-130:return PLAIT,0.
        if q[-1,2]>60 and code in ('A02','A03','K04'):return TIED,.55
        if q[-1,1]>6 and abs(q[-1,2])<30:return FRINGE,.43
        return DETAIL,.82
    return SHORT,.84

def generate(code,layers,info,put):
    guides=[];bindings=[];children=[];parents=[]
    for rec,v,f in layers:
        name=rec['name'].split('.')[-1]
        if name in ('Underlay','Ribbon','Binding','Plait','Knot','Parted'):continue
        mapping=[]
        for st,rows,cols,q in sweeps(v,f):
            if name in ('Separation','MarketSeparation'):
                children.append((mapping,st,rows,cols,q))
                continue
            zone,mobile=properties(code,name,q)
            if not mobile:continue
            k=len(guides)
            if name!='Flyaways':parents.append(k)
            guides.append([zone,mobile,(k*.61803398875)%1.,*q.ravel()])
            mapping.append((st,rows,cols,k,0.,1.))
        bindings.append((rec,mapping))
    # Fine breakaway strokes are partial sweeps off the main lock. Attaching
    # their roots to the scalp would leave them floating after a large cut.
    # Match entire trajectories, including their departure along the parent.
    P=np.array(guides)[parents,3:].reshape(-1,KNOTS,3)
    fractions=np.linspace(.08,.66,16)
    s=np.linspace(fractions,np.ones_like(fractions),KNOTS).T*(KNOTS-1)
    lo=np.minimum(s.astype(int),KNOTS-2)
    traces=P[:,lo]+(P[:,lo+1]-P[:,lo])*(s-lo)[None,:,:,None]
    for mapping,st,rows,cols,q in children:
        err=traces-q
        dist=np.einsum('abcd,abcd->ab',err,err)
        pi,fi=np.unravel_index(np.argmin(dist),dist.shape)
        k=parents[pi]
        if dist[pi,fi]>KNOTS*30**2:
            # Some loose brush marks are independently planted.
            k=len(guides)
            guides.append([DETAIL,.65,(k*.61803398875)%1.,*q.ravel()])
            start=0.
        else:start=float(fractions[fi])
        mapping.append((st,rows,cols,k,start,1.))
    # Each free tie is a thin front/back shell. Its closed loop and knot
    # stay planted. Use the two surfaces together to find the centre curve.
    for rec,v,f in layers:
        if rec['name']!='Hair.Ribbon':continue
        rows,cols={'A02':(65,11),'K02':(53,9)}[code]
        n=rows*cols;mapping=[]
        hi=np.maximum.accumulate(f.max(1))
        lo=np.minimum.accumulate(f.min(1)[::-1])[::-1]
        limits=np.r_[0,1+np.flatnonzero(hi[:-1]<lo[1:]),len(f)]
        for i,j in zip(limits,limits[1:]):
            first=int(f[i:j].min());end=int(f[i:j].max())+1
            if end-first!=n*2:continue
            assert j-i==4*n-4
            mid=v[first:end].reshape(2,rows,cols,3).mean((0,2))
            params=np.linspace(0,rows-1,KNOTS)
            path=np.column_stack([np.interp(params,np.arange(rows),x) for x in mid.T])
            k=len(guides)
            guides.append([RIBBON,.92,.28+.41*len(mapping),*path.ravel()])
            mapping.append((first,rows,cols,k,0.,1.))
        assert len(mapping)==2
        rec['shell']=True;bindings.append((rec,mapping))
    for rec,m in bindings:
        if not m:continue
        rec['segments']=put(np.array(m,dtype='<f4'))
        rec['segmentCount']=len(m)
    assert 0<len(guides)<=1360
    info.update(guideOffset=put(np.array(guides,dtype='<f4')),guideCount=len(guides),knots=KNOTS,
                sweepCount=sum(len(m) for rec,m in bindings if not rec.get('shell')),
                ribbons=sum(len(m) for rec,m in bindings if rec.get('shell')))
    print(code,len(guides),'guides',info['sweepCount'],'sweeps',end=' ')
