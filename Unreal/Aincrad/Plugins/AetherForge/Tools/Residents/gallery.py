"""Write the scale room from the same AF surfaces used for the game.
Storage coordinates are glTF (+Y up); the expression and guide tables use
AF's eye-local millimetres, +Y forward and +Z up."""
import hashlib,json,struct,sys
from pathlib import Path
import numpy as np
from runtime import CODES,unit,norm
from game_export import build

CLOTHES=('交领工衫与陶匠围裙','信使披肩与邮袋','药师交领长裙','侦察斗篷与护腕',
         '铁匠皮围裙与工具带','果商短马甲与腰篮','卫队板甲与披风','乐师长袍与绣边')
def glspace(a):return a[..., [0,2,1]]*np.array([1.,1.,-1.])
def encode(value):return json.dumps(value,ensure_ascii=False,separators=(',',':'),allow_nan=False).encode('utf-8')
def write_glb(path,code,parts):
    doc=dict(asset=dict(version='2.0',generator='AetherForge'),scene=0,scenes=[dict(name=code,nodes=[])],
             nodes=[],meshes=[],accessors=[],bufferViews=[],materials=[])
    buf=bytearray()
    def put(raw,ix=False,position=False):
        a=np.ascontiguousarray(raw,dtype='<u4' if ix else '<f4')
        view=dict(buffer=0,byteOffset=len(buf),byteLength=a.nbytes,target=34963 if ix else 34962)
        rec=dict(bufferView=len(doc['bufferViews']),componentType=5125 if ix else 5126,
                 count=a.size if ix else len(a),type='SCALAR' if ix else 'VEC3')
        if position:rec.update(min=a.min(axis=0).tolist(),max=a.max(axis=0).tolist())
        buf.extend(a.tobytes());doc['bufferViews'].append(view);doc['accessors'].append(rec)
        return len(doc['accessors'])-1
    for i,p in enumerate(parts):
        if not len(p.v) or not len(p.f) or p.f.max()>=len(p.v):raise ValueError(p.name)
        attrib=dict(POSITION=put(glspace(p.v['p']),position=True),NORMAL=put(glspace(p.v['n'])))
        idx=put(p.f,ix=True)
        pbr=dict(roughnessFactor=.2 if p.material==2 else .7,metallicFactor=.47 if p.material==4 else 0.,
                 baseColorFactor=[.69,.69,.69,1.])
        doc['materials'].append(dict(name=p.name,doubleSided=True,pbrMetallicRoughness=pbr))
        doc['nodes'].append(dict(mesh=i,name=p.name))
        doc['meshes'].append(dict(name=p.name,primitives=[dict(attributes=attrib,indices=idx,material=i)]))
        doc['scenes'][0]['nodes'].append(i)
    doc['buffers']=[{'byteLength':len(buf)}]
    head=encode(doc);head+=b' '*(-len(head)%4)
    with path.open('xb') as stream:
        stream.write(struct.pack('<4sIIII',b'glTF',2,28+len(head)+len(buf),len(head),0x4e4f534a))
        stream.write(head);stream.write(struct.pack('<II',len(buf),0x004e4942));stream.write(buf)
    return path.stat().st_size
def portrait(c,target,byte_count):
    meta=dict(afFrame=c.measure.tolist(),generator='AetherForge',version=2,code=c.code,eye=c.pupil,lip=c.lip,width=c.width,
              origin=glspace(c.eye*.001).tolist(),size=byte_count,parts=[])
    buf=bytearray()
    def put(values):
        buf.extend(b'\0'*(-len(buf)%4));offset=len(buf);buf.extend(np.ascontiguousarray(values).tobytes());return offset
    meta.update(browSurface=put(c.browSurface),rootInk=c.rootInk.tolist())
    for p in c.layers:
        v=p.v
        record=dict(name=p.name,count=len(v),material=p.material,rgb=put(v['rgba'][:,:3]))
        if p.shut is not None:
            record['chart']=put(c.chart[p.source])
            q=p.mm-c.eye
            record['part']=1 if p.material==2 else 2 if p.name=='Head.Brow' else 0 if p.name=='Head' else 3
            record.update(centre=((q.min(0)+q.max(0))*.5).tolist(),data=put(np.column_stack((q,p.shut)).astype('<f4')))
            if p.name=='Head':
                record.update(start=put(glspace(v['p']).astype('<f4')),normals=put(glspace(v['n']).astype('<f4')))
        if p.locks is not None:
            # The packed binding preserves the exact parent of every strand,
            # including stray wisps and all three lobes of a tied braid.
            record['bindings']=put(p.locks)
            mask=p.locks[:,0]>0
            tangent=np.zeros((len(v),3),'f');tangent[:,2]=1.
            k=p.locks[mask,0]-1
            t=p.locks[mask,1].astype(float)*8./65535
            j=np.minimum(7,t.astype(int))
            rows=c.guides[:,3:].reshape(-1,9,3)
            tangent[mask]=unit(rows[k,j+1]-rows[k,j])
            record['tangent']=put(np.rint(np.clip(glspace(tangent),-1.,1.)*127).astype('i1'))
        meta['parts'].append(record)
    meta.update(guideCount=len(c.guides),knots=9,guideOffset=put(c.guides),parentOffset=put(c.branches))
    header=encode(meta);header+=b' '*(-len(header)%4)
    assert len(header)<64000
    target.write_bytes(struct.pack('<I',len(header))+header+buf)

def joints(shape):
    b=shape.b;q={'pelvis':np.array([0.,0.,b.pelvisHeight])}
    for side,mul in [('_l',-1),('_r',1)]:
        for name,x in [('upperarm',b.shoulders*.5),('lowerarm',b.elbow),('hand',b.wrist),('middle_03',b.wrist+b.hand*.88)]:
            q[name+side]=np.array([mul*x,-16.,b.armZ])
        for name,x,y,z in [('thigh',b.thigh,0.,b.pelvisHeight),('calf',b.knee,2.,b.kneeHeight),
                            ('foot',b.ankle,-4.,74.07*b.hand/164.77),('ball',b.ankle,.68*b.hand,27.)]:
            q[name+side]=np.array([mul*x,y,z])
    return q
def bounds(items):
    lo=np.min([glspace(p.mm).min(0) for p in items],axis=0)
    hi=np.max([glspace(p.mm).max(0) for p in items],axis=0)
    return {'min':lo.tolist(),'max':hi.tolist()}
def catalogue(c,preview):
    b=c.shape.b;name=c.shape.c.name;k=c.code
    body=c.parts['Body'].mm
    tip=body[body[:,0].argmax()];span=float(np.ptp(body[:,0]))
    h=float(c.parts['Head'].mm[:,2].max())
    extent=bounds([p for p in c.layers if not p.name.startswith('Outfit.')]);full=bounds(c.layers)
    arm=joints(c.shape)
    wrist=arm['hand_r']
    return dict(id=k,name=name,kind='npc',pose='T',source='AetherForge',glb=k+'.glb',
        previewGlb=k+'.overview.glb',previewTriangles=sum(len(p.f)for p in preview),
        heightMm=h,designMm=round(b.height),topMm=extent['max'][1],spanMm=span,designSpanMm=b.span,
        headMm=c.shape.m.length,headUnits=h/c.shape.m.length,neckMm=b.neck,
        hairMm=max(float(p.mm[:,2].max())for p in c.hair),
        wristMm=glspace(wrist).tolist(),tipMm=glspace(tip).tolist(),handMm=float(norm(tip-wrist)),
        jointsMm={name:glspace(point).tolist()for name,point in arm.items()},
        bodyMeasuresMm={field:getattr(b,field)for field in ('ribs','waist','hip','calf','shoulders','pelvisHeight','kneeHeight','upperArm','forearm')},
        boundsMm=extent,outfitBoundsMm=full,outfitName=CLOTHES[CODES.index(k)])

def make_room(root,c,levels,reducer):
    folder=Path(root)/'residents';folder.mkdir(exist_ok=True,parents=True)
    name=c.code
    size=write_glb(folder/(name+'.glb'),name,c.layers)
    portrait(c,folder/(name+'.face'),size)
    # Sparse transport sweeps retain each hair guide. Keep all extrema on
    # the torso, clothes and accessories to preserve the common metre ruler.
    parts=[reducer.simplify(c.skin[0],16100),*levels[0][0],*levels[1][1]]
    for p in c.outfit:parts.append(reducer.simplify(p,max(180,int(len(p.f)*.12))))
    write_glb(folder/(name+'.overview.glb'),name,parts)
    return catalogue(c,parts)
def publish_role(target,c,levels,reducer):
    from cloth_bind import Map
    entry=make_room(target,c,levels,reducer)
    Map(target,c.code,af=c,record=entry).save()
    return entry

def index(rows):
    ordered=sorted(rows,key=lambda x:(x['id']!='A02',x['id']))
    return encode(dict(version=1,units='m',source='AetherForge',items=ordered))+b'\n'

def publish(base,target):
    target=Path(target)
    if target.exists():raise FileExistsError(target)
    target.mkdir(parents=True)
    rows=[]
    def emit(c,levels,reducer):
        rows.append(publish_role(target,c,levels,reducer))
    build(base,target,emit)
    (target/'residents/index.json').write_bytes(index(rows))
    from form_cache import generate
    generate(target)
if __name__=='__main__':
    publish(Path(sys.argv[1]),Path(sys.argv[2]))
