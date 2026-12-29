"""Seat the existing hairstyle curve library directly on AetherForge's generated head."""
from shape import *
from hair_shapes import style
from locks import split
from portrait_finish import groom
styles=('bob','pony','chignon','braid','crop','wave','swept','long')
def scalp(shape,V,T):
    # Preserve only the skin-cap triangles around the skull, in mm.
    v,f=select(V,T,(V['rgba'][:,3]==1)&(V['p'][:,2]*1000>shape.chin-12))
    m=shape.m
    origin=np.array([0.,shape.socket,shape.eye])
    scale=np.array([m.breadth/140.19,m.depth/188.,(shape.b.height-shape.eye)/103.64])
    return (v['p'].astype('d')*1000.,f.astype('i4'),origin,scale)
def make_hair(shape,V,T):
    i=styles.index(shape.c.style)
    sample=scalp(shape,V,T)
    h=split(style(i,surface=sample))
    if i==6:
        from guard_crest import sculpt
        sculpt(h)
    from ornaments import fitting,mount,settle,METALS
    settle(h)
    from wisps import finish
    finish(h)
    mount(h,sample)
    layers=[]
    for key in h.model.mesh:
        v,f,n=h.model.combined([key])
        if fitting(key):
            layers.append(view(v,f,rgb(METALS[key.split('.')[-1]]),5,1,n))
            continue
        data,*_=groom(v,f,CODES[i],key)
        colors=np.clip(np.where(data<.0031308,data*12.92,1.055*np.power(np.clip(data,0,None),1/2.4)-.055)*255,0,255)
        decor=key.endswith(('Ribbon','Binding'))
        if not decor:
            colors*=rgb(shape.c.swatch.hair)/rgb(PALETTE[i][1])
        layers.append(view(v,f,colors,5 if decor else 3,1,n))
    return layers,h

def dress_fibres(v, f, binding):
    """Encode swept-hair material coordinates on the in-memory upload copy.

    The original mesh and NeDO binding are untouched. Hair never uses the
    four int16 cloth weights. Zero retains the old path on unmarked surfaces.
    """
    owner=np.full(len(v),-1,dtype=np.int32)
    ids=binding['vertex']
    owner[ids]=binding['guide']
    zones=binding['zone']
    roots=binding['parent'] if 'parent' in binding else np.full(len(zones),-1)
    marked=((v['part']&1)!=0)&(v['rgba'][:,3]==3)&(owner>=0)
    faces=f.reshape(-1,3)
    faces=faces[marked[faces[:,0]]]
    if not len(faces):return
    # Each connected stroke consists of rings and two end caps. Use
    # connectivity for the three braid lobes sharing a single guide.
    bounds=np.r_[0,1+np.flatnonzero(faces[1:,0]>np.maximum.accumulate(faces.max(1))[:-1]),len(faces)]
    for lo,hi in zip(bounds,bounds[1:]):
        a=int(faces[lo,0]);end=int(faces[lo:hi].max())+1
        cols=int(faces[lo,2])-a-1
        if not 6<=cols<=80 or (end-a-2)%cols or end-a-2<5*cols:continue
        k=owner[a]
        if not marked[a:end].all() or not (owner[a:end]==k).all():continue
        points=v['p'][a:end-2].reshape(-1,cols,3)
        tangent=np.gradient(points,axis=0).reshape(-1,3)
        # Octahedral packing of the tangent uses the first two channels.
        q=tangent/np.maximum(np.abs(tangent).sum(1,keepdims=True),1.e-12)
        back=q[:,2]<0.
        q[back,:2]=(1.-np.abs(q[back,1::-1]))*np.where(q[back,:2]<0.,-1.,1.)
        weights=v['weights']
        weights[a:end-2,:2]=np.rint(np.clip(q[:,:2],-1.,1.)*32760.)
        perimeter=norm(np.roll(points,-1,axis=1)-points).sum(1).max()*1000.
        threads=int(np.clip(round(perimeter/.38),6,235))
        # 8 bits for section angle and 8 for the circumference's fibre count.
        angle=(np.rint(np.arange(cols)*256./cols).astype('i4')+k*137)%256
        rings=weights[a:end-2].reshape(-1,cols,4)
        rings[:,:,2]=(threads*256+angle).astype('<u2').view('<i2')
        # Along-curve coordinate in 12 bits; the top bits select the
        # coverage of a tied bank, hanging lock, fringe, wisp or plait.
        zone=int(zones[k])
        family=(6 if zone==4 else 5 if perimeter<4.8 else 4 if roots[k]>=0 or zone==6
                else 3 if zone in (2,3) else 2 if zone==1 else 1)
        rings[:,:,3]=(family*4096+np.rint(np.linspace(0,4095,len(rings)))).astype('<i2')[:,None]
        weights[end-2]=weights[a];weights[end-1]=weights[end-3]

if __name__=='__main__':
    cards=read_cards()
    dest=Path(sys.argv[1])
    for key in (sys.argv[2:] or CODES):
        person=Shape(getattr(cards,key));d=dest/key
        V,T=read(d/'left-head.buf');layers,h=make_hair(person,V,T)
        hair=join(layers)
        print(key,len(hair[0]),len(hair[1]),h.model.mesh.keys(),hair[0]['p'].max(axis=0),len(h.controls),flush=True)
        write(d/'locks.buf',[hair])
        write(d/'left-full.buf',[(V,T),hair])
