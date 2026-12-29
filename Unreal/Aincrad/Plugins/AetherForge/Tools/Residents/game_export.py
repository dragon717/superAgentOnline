"""Pack direct AF game surfaces with parent-before-child strand attachment.
No GLB reader or DCC application participates in this build."""
from pathlib import Path
import numpy as np
import struct,json,sys
from runtime import CODES,unit,norm
from parts import Cast
from levels import Reducer,face_level,hair_level
POINT=np.dtype([('xyz','<i2',3),('n','i1',3),('rgb','u1',3),('kind','u1'),
                ('section','u1'),('bind','<u2',2)])
assert POINT.itemsize==18
def piece(stream,c,parts,hair):
    count=0;vertices=[];tri=[]
    for p in parts:
        mm=p.mm-c.eye
        if not np.isfinite(mm).all() or np.max(abs(mm))>=1023.:raise ValueError(p.name)
        v=np.zeros(len(mm),POINT)
        v['xyz']=np.rint(mm*32.)
        normals=unit(p.v['n'].astype('d'))
        normals[norm(normals)<.5]=[0.,0.,1.]
        v['n']=np.rint(normals.clip(-1.,1.)*127)
        v['rgb']=p.v['rgba'][:,:3]
        v['section']=255
        if hair:
            v['kind']=6 if p.material==5 else 5
            v['bind']=p.locks
            if p.section is not None:v['section']=p.section
            if np.any(np.ptp(p.locks[p.f,0],axis=1)):raise ValueError('Mixed guide triangle '+p.name)
        else:
            v['kind']={'Head':0,'Head.GlobeL':1,'Head.GlobeR':2,'Head.Brow':3}.get(p.name,4)
            v['bind']=np.rint(p.shut*1000.).astype('<i2').view('<u2')
        edges=np.diff(v['xyz'][p.f].astype('d'),axis=1)
        t=p.f[norm(np.cross(edges[:,0],edges[:,1]))>0]
        vertices.append(v);tri.append(t+count);count+=len(v)
    vertices=np.concatenate(vertices);tri=np.vstack(tri)
    assert 0<count<65536 and 0<len(tri)<=60000 and tri.max()<count
    if hair:
        refs=np.bincount(vertices['bind'][tri.ravel(),0],minlength=len(c.guides)+1)
        if np.any(refs[1:]==0):raise ValueError(('unbound',c.code,np.flatnonzero(refs[1:]==0)))
    stream.write(struct.pack('<II',count,tri.size));stream.write(vertices.tobytes());stream.write(tri.astype('<u2').tobytes())
    if not hair:
        links=np.concatenate([p.source for p in parts])
        assert len(links)==count
        stream.write(c.chart[links].tobytes())
    return dict(vertices=count,triangles=len(tri))
def eyeCentre(c,k):
    p=c.parts['Head.Globe'+k].mm-c.eye
    return (p.max(0)+p.min(0))*.5
def game(stream,c,reducer):
    s=c.shape;ng=len(c.guides)
    stream.write(struct.pack('<II12fI',CODES.index(c.code),ng,c.pupil,c.lip,c.width,c.chin,
                    *eyeCentre(c,'L'),*eyeCentre(c,'R'),c.optic,s.m.iris*1.045,int(s.c.swatch.iris,16)))
    stream.write(c.measure.tobytes())
    stream.write(c.rootInk.tobytes())
    stream.write(c.browSurface.tobytes())
    stream.write(np.column_stack([c.guides,c.branches]).astype('<f4').tobytes())
    info=dict(code=c.code,guides=ng,linked=int(np.sum(c.branches[:,0]>=0)))
    levels=[]
    for fine,key in [(True,'near'),(False,'far')]:
        face=face_level(c,reducer,fine);hair=hair_level(c,reducer,fine)
        info[key]=dict(face=piece(stream,c,face,False),hair=piece(stream,c,hair,True))
        levels.append((face,hair))
    print(c.code,'AF',ng,'guides',*[sum(p['triangles'] for p in info[k].values())for k in ('near','far')],flush=True)
    return levels,info

def build(root,out,emit=None):
    out=Path(out);out.mkdir(exist_ok=True,parents=True)
    reducer=Reducer(out/'native')
    records=[];tmp=out/'ResidentHeads.part'
    with tmp.open('wb')as stream:
        stream.write(struct.pack('<4sI',b'AFH4',len(CODES)))
        for code in CODES:
            item=Cast(root,code)
            levels,info=game(stream,item,reducer)
            if emit is not None:emit(item,levels,reducer)
            records.append(info)
        if stream.tell()>16*1024*1024:raise ValueError('game actor bundle exceeds budget')
    tmp.replace(out/'ResidentHeads.bin')
    (out/'game.json').write_text(json.dumps(records,ensure_ascii=False,indent=2)+'\n')
    print('AFH4', (out/'ResidentHeads.bin').stat().st_size,'bytes')
if __name__=='__main__':
    build(Path(sys.argv[1]),Path(sys.argv[2]))
