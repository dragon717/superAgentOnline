"""Produce a checked AFS1 skin from the same AF recipe as the workroom.

Store topology once. The game and film cameras animate a compact pose palette
and solve the actual cloth charts. No per-frame mesh, stage or camera is baked.
"""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import tempfile
import time
import zlib

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[3]
SRC=ROOT/'Source/Aincrad'
OUTPUT=ROOT/'Art/People/Saurian.bin'
LIMIT=16*1024*1024
HEADER=struct.Struct('<4s10I4f')


def recipe_key():
    paths=[*HERE.glob('*.py'),HERE/'ClothBake.cpp',HERE.parent/'Giants/forms.py',
           HERE.parent/'Giants/cards.py',SRC/'Play/AF/TravelerCards.h',
           HERE.parents[1]/'CoreLib/include/af/Coat.h',
           SRC/'Spatial/Space.h',*(SRC/'Wear').glob('*.h'),*(SRC/'Deform').glob('*.h')]
    h=sha256()
    for p in sorted(set(paths)):
        h.update(p.relative_to(ROOT).as_posix().encode()+b'\0'+sha256(p.read_bytes()).digest())
    return h.hexdigest()


def style(tag,tone,dressed):
    # Bits 0..1 carry the AF layer. Bits 2..5 select a material in
    # people::saurian::paint. The two high bits store influence count - 1.
    layer=2 if dressed else 0 if tag in ('Hide','Finger','Toe') else 1
    if tone in ('azure','brass','gilt','copper'):kind=5
    elif tone in ('amber','pupil','light'):kind=1
    elif tone in ('weave','cloth'):kind=2
    elif tone in ('leather','red','russet','welt'):kind=3
    elif tone in ('thread',):kind=4
    elif tone in ('ivory','claw'):kind=6
    else:kind=0
    return layer+kind*4


def encode(card):
    from build import dress,prepare,skin,step
    import numpy as np
    from scipy.spatial.transform import Rotation
    model,rig,surfaces,scale,floor=prepare(card,True)
    drape,cloth=dress(model,rig,surfaces,scale,floor)
    rest=np.array(list(rig.rest.values()))
    base=np.array([0.,0.,floor])
    names=list(rig.rest)
    data=bytearray()
    for k,at in rig.rest.items():
        parent=rig.parent[k]
        data.extend(struct.pack('<3fi',*((at-base)*scale),-1 if not parent else rig.index(parent)))
    count=len(drape.times)
    for standing in (True,False):
        for i in range(count):
            phase=i/(count-1)
            local,world,_=step(rig,phase,settled=standing)
            centre=world['pelvis'][0]-base
            if not standing:centre[1]-=rig.stride*phase
            data.extend(struct.pack('<3f',*(centre*scale)))
            turns=Rotation.from_matrix(np.stack([local[k] for k in names])).as_quat()
            data.extend(np.ascontiguousarray(turns,dtype='<f4').tobytes())
    # Every pin moves with the actual anatomical surface. A wrist guard
    # must never follow another wrist because their names happen to match.
    offsets={};pins=0
    for group,bone,chart,clearance,closed,both in model.charts:
        rows,cols=chart.shape[:2]
        data.extend(struct.pack('<HHIf',cols,rows,int(closed)+2*int(both)+4*int(group=='wrap'),clearance*scale*1000.))
        v=chart.reshape(-1,3)
        ids,weights=skin(v,bone,rig,card)
        assert not weights[:,2:].any()
        offsets.setdefault(group,[]).extend(range(pins,pins+len(v)))
        pins+=len(v)
        for pt,j,w in zip((v-base)*scale,ids,weights):
            data.extend(struct.pack('<3fHHf',*pt,int(j[0]),int(j[1]),float(w[0])))
    for k in list(drape.rig.rest)[len(rest):]:
        group,index,parent=k.split('.')
        data.extend(struct.pack('<HH',rig.index(parent),offsets[group][int(index)]))
    bound=max(np.max(np.abs((v-base)*scale)) for tag,tone,v,*_ in cloth)
    quantum=float(bound)/32760.
    total=0;triangles=[];dressed=False
    for tag,tone,v,f,n,rgb,joints,weights in cloth:
        dressed=dressed or tag=='Wrap'
        q=np.rint((v-base)*(scale/quantum)).astype('<i2')
        # Octahedral coordinates cover both hemispheres. Fold the lower
        # hemisphere explicitly so a downward sole remains downward.
        norm=n/np.abs(n).sum(axis=1,keepdims=True)
        octa=np.where(norm[:,2:]>=0.,norm[:,:2],
                      (1.-np.abs(norm[:,1::-1]))*np.where(norm[:,:2]<0.,-1.,1.))
        o=np.rint(octa*32767.).astype('<i2')
        color=np.rint(np.clip(rgb,0.,255.)).astype('u1')
        # Quantise cumulative weights. The final interval is the exact
        # complement, so a rigidly translated mesh cannot lose weight.
        wt=np.diff(np.rint(np.column_stack([np.zeros(len(v)),np.cumsum(weights.astype(float),axis=1)])*65535.),axis=1)
        assert (wt>=0).all() and (wt.sum(axis=1)==65535).all()
        rank=np.argsort(-wt,axis=1,kind='stable')
        wt=np.take_along_axis(wt,rank,axis=1).astype('<u2')
        ix=np.take_along_axis(joints,rank,axis=1).astype('<u2')
        size=(wt>0).sum(axis=1)
        spec=style(tag,tone,dressed)
        packed=np.zeros((len(v),28),dtype='u1')
        packed[:,:6]=q.view('u1').reshape(len(v),6)
        packed[:,6:10]=o.copy(order='C').view('u1').reshape(len(v),4)
        packed[:,10:13]=color
        packed[:,13]=spec+64*(size-1)
        for j in range(4):
            packed[:,14+j*4:16+j*4]=np.ascontiguousarray(ix[:,j]).view('u1').reshape(-1,2)
            if j<3:packed[:,16+j*4:18+j*4]=np.ascontiguousarray(wt[:,j]).view('u1').reshape(-1,2)
        data.extend(packed[np.arange(28)[None,:]<(12+4*size[:,None])].tobytes())
        triangles.append(f.astype(np.int64).ravel()+total)
        total+=len(v)
    # Successive indices on a sewn ring are usually one or two bytes.
    # Zig-zag LEB128 changes no vertex order, winding or triangle count.
    inds=np.concatenate(triangles)
    assert inds.min()>=0 and inds.max()<total
    delta=np.diff(inds,prepend=0)
    zig=(delta<<1)^(delta>>63)
    assert zig.max()<(1<<21)
    groups=np.column_stack([(zig&127)+128*(zig>=128),((zig>>7)&127)+128*(zig>=16384),zig>>14])
    data.extend(groups[zig[:,None]>=np.array([0,128,16384])].astype('u1').tobytes())
    length=HEADER.size+len(data)
    if length>LIMIT:raise ValueError(f'AFS1 exceeds the character reader budget ({length})')
    header=HEADER.pack(b'AFS1',length,0,total,len(inds),len(rest),len(drape.rig.rest)-len(rest),
                       count,len(model.charts),pins,card.seed,quantum,card.height*.001,rig.stride*scale,rig.cycle)
    result=bytearray(header)+data
    struct.pack_into('<I',result,8,zlib.adler32(memoryview(result)[12:]))
    return result


def write_atomic(path,data):
    path.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent,prefix='.saurian-') as d:
        tmp=Path(d)/path.name
        tmp.write_bytes(data)
        os.replace(tmp,path)


def ensure(dest=OUTPUT,verify=False):
    start=time.perf_counter()
    revision=recipe_key()
    receipt=dest.with_suffix('.af.json')
    if dest.is_symlink() or receipt.is_symlink():raise ValueError('Saurian cache must be local')
    def matching():
        if not dest.is_file() or not receipt.is_file() or not (HEADER.size<dest.stat().st_size<=LIMIT):return False
        try:
            report=json.loads(receipt.read_bytes())
        except (ValueError,UnicodeError):return False
        if not isinstance(report,dict) or report.get('key')!=revision:return False
        with dest.open('rb') as f:
            magic,length=struct.unpack('<4sI',f.read(8))
            if magic!=b'AFS1' or length!=dest.stat().st_size:return False
            f.seek(0)
            return report.get('sha256')==sha256(f.read()).hexdigest()
    cached=matching()
    if not cached:
        if not __debug__:raise RuntimeError("AF skin generation needs assertions")
        if verify:raise RuntimeError('Missing, stale or invalid AF saurian skin')
        from build import Card
        raw=encode(Card(running=True))
        if recipe_key()!=revision:raise RuntimeError('Saurian recipe changed during build')
        write_atomic(dest,raw)
        write_atomic(receipt,(json.dumps(dict(key=revision,sha256=sha256(raw).hexdigest()),sort_keys=True)+'\n').encode())
        if not matching():raise RuntimeError('Saurian skin did not pass read-back')
    print(f"AF saurian {'cached' if cached else 'rebuilt'} {dest.stat().st_size} bytes in {time.perf_counter()-start:.3f}s",flush=True)
    return dest


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--verify',action='store_true',help='Check the generated skin without changing it')
    args=parser.parse_args()
    ensure(verify=args.verify)
