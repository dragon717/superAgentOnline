"""Bind AF's actual swept sections to NeDO. Bind poses use world millimetres, Z up."""
from runtime import *
from shape import Shape,read_cards
from grooming import make_hair
sys.path.insert(0,str(CLAY/'ScaleGM'))
import guide_data as gd

def section(axis,frac):
    mid=np.linspace(0,1,len(axis))
    return np.column_stack([np.interp(frac,mid,col) for col in axis.T])

def plait(records,groom,eye):
    """Only the woven lobes and the tie share a rigid section of the braid."""
    rec={a['name']:(a,v,f) for a,v,f in records}
    tag,v,f=rec['Hair.Plait']
    rows=[section(v[st:st+n*d].reshape(n,d,3).mean(1),np.linspace(0,1,120))
          for st,n,d,q in gd.sweeps(v,f)]
    assert len(rows)==3
    main=np.mean(rows,0)
    main[0]=np.median([q[-1]-eye for name,q,*_ in groom.controls if name=='Hair.Combed'],axis=0)
    main[-1]=rec['Hair.Binding'][1].mean(0)
    arc=np.r_[0.,np.cumsum(norm(np.diff(main,axis=0)))]
    lam=arc/arc[-1]
    chain=np.column_stack([np.interp(np.linspace(0,1,gd.KNOTS),lam,x) for x in main.T])
    tree=cKDTree(main)
    def along(points):
        t=lam[tree.query(points)[1]]
        t[t<.032]=0
        return t
    return chain,along

def ancestry(groom):
    """A fine stroke is emitted immediately after its own parent. Keep that
    identity even when two locks cross or three branches overlap at rest."""
    serial={};linked={};parent=None
    for key,*_ in groom.controls:
        n=serial.get(key,0);serial[key]=n+1
        if key in ('Hair.Separation','Hair.MarketSeparation'):
            if parent:linked[key,n]=parent
        else:parent=(key,n)
    return linked

def bind(path,shape,groom,count,vertices=None):
    eye=np.array([0.,shape.socket,shape.eye])
    records=[];mid=count
    for key in groom.model.mesh:
        p,tri,n=groom.model.combined([key])
        records.append((dict(name=key,base=mid,size=len(p)),p-eye,tri))
        mid+=len(p)
    info={};blocks=[]
    def put(a):
        blocks.append(a)
        return len(blocks)-1
    secondary=('Hair.Wisp','Hair.Stray')
    from ornaments import fitting
    gd.generate(shape.c.id,[r for r in records if r[0]['name'] not in secondary and not fitting(r[0]['name'])],info,put)
    src=blocks[info['guideOffset']]
    chains=[];zones=[];mobile=[];parent=[];attach=[]
    vi=[];gi=[];ti=[];order={};queued=[]
    def add(q,zone,response,base=-1,joint=0.):
        assert -1<=base<len(chains) and 0<=joint<=1
        chains.append(q);zones.append(zone);mobile.append(response)
        parent.append(base);attach.append(joint)
        return len(chains)-1
    def link(start,k,parameter):
        vi.append(np.arange(len(parameter))+start);gi.append(np.full(len(parameter),k));ti.append(parameter)
    def cover(start,k,rows,cols,shell=False):
        phase=np.repeat(np.linspace(0,1,rows),cols)
        link(start,k,np.tile(phase,2) if shell else np.r_[phase,0.,1.])
    braid=None
    if any(rec['name']=='Hair.Plait' for rec,v,t in records):
        q,along=plait(records,groom,eye)
        braid=add(q,gd.PLAIT,.66)
    # Keep original guide_data classifications for the main sweeps. Only
    # use its branch match where the generating stroke was not recorded.
    inherited=ancestry(groom)
    source={}
    for rec,v,f in records:
        key=rec['name'];offset=rec['base']
        if fitting(key):continue
        if braid is not None and key in ('Hair.Plait','Hair.Binding'):
            link(offset,braid,along(v) if key=='Hair.Plait' else np.ones(len(v)))
            continue
        if key=='Hair.Ribbon':
            for st,n,d,i,_,_ in blocks[rec['segments']]:
                k=add(src[int(i),3:].reshape(-1,3),gd.RIBBON,.92)
                cover(offset+int(st),k,int(n),int(d),True)
            continue
        if key in ('Hair.Knot','Hair.Binding','Hair.Parted','Hair.Underlay'):continue
        mapping={int(r[0]):r for r in blocks[rec['segments']]} if rec.get('segmentCount') else {}
        for j,(st,n,d,q) in enumerate(gd.sweeps(v,f)):
            if key in ('Hair.Separation','Hair.MarketSeparation',*secondary):
                queued.append((key,j,offset+st,n,d,q,mapping.get(st)))
                continue
            if braid is not None and key=='Hair.Flyaways' and q[0,2]<0 and q[-1,2]<-130:
                link(offset+st,braid,along(v[st:st+n*d+2]))
                continue
            if st not in mapping:continue
            i=int(mapping[st][3]);zone,mob=src[i,:2]
            if braid is not None and key in ('Hair.Banks','Hair.Combed'):zone,mob=gd.TIED,.55
            if braid is not None and key=='Hair.Brush':
                k=add(q,gd.LOOSE,.98,braid,1.)
            else:k=add(q,int(zone),mob)
            order[key,j]=source[i]=k
            cover(offset+st,k,n,d)
    for key,j,base,n,d,q,row in queued:
        k=order.get(inherited.get((key,j)), -1)
        loose=False
        if key in secondary:
            ref,loose=groom.offsets[key,j]
            k=order[ref]
        t0=0.
        if k<0 and row is not None:k=source.get(int(row[3]),-1)
        if k>=0:
            # Closest point on the actual parent polyline, not the nearest
            # knot. The root offset is retained; never collapse it to the axis.
            axis=chains[k]
            steps=np.diff(axis,axis=0)
            u=np.clip(((q[0]-axis[:-1])*steps).sum(1)/np.maximum(1.e-8,(steps*steps).sum(1)),0.,1.)
            gap=norm(axis[:-1]+u[:,None]*steps-q[0])
            index=int(np.argmin(gap))
            t0=(index+u[index])/(len(axis)-1)
            if gap[index]>30:raise ValueError(f'{key} {j} parent gap {gap[index]:.2f}')
        child=add(q,gd.LOOSE if loose else gd.DETAIL,.98,k,t0)
        order[key,j]=child
        cover(base,child,n,d)
    vertex=np.concatenate(vi).astype('<u4');guide=np.concatenate(gi).astype('<u4')
    u=np.concatenate(ti).astype('<f4')
    g=np.array(chains)+eye
    v=read(path/'left-full.buf')[0] if vertices is None else vertices
    assert len(v)==mid and (v['part'][vertex]&1).all()
    assert np.unique(vertex).size==len(vertex) and vertex.max()<len(v)
    assert np.isfinite(g).all() and 0<=u.min()<=u.max()<=1.
    assert guide.max()<len(g)<=1360 and np.all(np.bincount(guide,minlength=len(g))>0)
    assert min(mobile)>=0 and max(mobile)<=1
    for rec,p,_ in records:
        geom=v['p'][rec['base']:rec['base']+len(p)]*1000
        assert np.max(abs(geom-(p+eye)))<.001,rec['name']
    tmp=path/'hair.next.npz'
    np.savez(tmp,guides=g.astype('<f4'),zone=np.asarray(zones,'u1'),mobile=np.asarray(mobile,'<f4'),
             vertex=vertex,guide=guide,t=u,eye=eye.astype('<f4'),
             parent=np.asarray(parent,'<i4'),attach=np.asarray(attach,'<f4'))
    tmp.replace(path/'hair.npz')
    print('NeDO',len(g),'branches',sum(i>=0 for i in parent),'vertices',len(vertex),'of',len(v)-count,
          'zones',np.bincount(zones,minlength=8),flush=True)
if __name__=='__main__':
    folder=Path(sys.argv[1]);db=read_cards()
    for name in sys.argv[2:] or CODES:
        path=folder/name;shape=Shape(getattr(db,name));V,T=read(path/'left-head.buf')
        layers,groom=make_hair(shape,V,T)
        V,T=read(path/'left-full.buf')
        bind(path,shape,groom,len(V)-sum(len(a[0]) for a in layers))
