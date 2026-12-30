"""Regenerate the extra scale-room figures on demand.

The two travelers and the reptile have separate dependencies. Reuse a
complete valid group, and only replace a changed file after validation.
"""
from pathlib import Path
import contextlib
import fcntl
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import time

HERE=Path(__file__).resolve().parent
TOOLS=HERE.parent
GAME=TOOLS.parents[2]
CLAY=GAME/'Validation/Atelier/Residents/Clay'
TARGET=GAME/'ScaleGM/actors'
SRC=GAME/'Source/Aincrad'
HEADS=('P01','P02')
FILES={'travelers':tuple(k+t for k in HEADS for t in ('.glb','-view.glb')),
       'creature':('M02.glb','M02-view.glb','M02-rig.glb')}
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def revision(group):
    required=[Path(__file__).resolve(),TOOLS/'Creatures/specimen.py']
    if group=='travelers':
        required.extend([HERE/'Travelers.cpp',TOOLS.parent/'CoreLib/include/af/Coat.h'])
        required.extend(q for q in SRC.rglob('*.h') if 'Intermediate' not in q.parts)
        required.extend([SRC/'Play/Draw.cpp',SRC/'Spatial/Space.cpp'])
        required.extend(GAME/'Art/People'/(key+'.bin') for key in
                        ('AdaFace','AdaHair','SmithHair','Motion','Traveler0','Traveler1',
                         'Traveler0Left','Traveler0Right','Traveler1Left','Traveler1Right'))
    else:
        required.extend((TOOLS/'Creatures').glob('*.py'))
        required.append(TOOLS/'Creatures/ClothBake.cpp')
        required.extend(SRC/'Wear'/f for f in ('Panel.h','Relax.h','Pattern.h','Protection.h'))
        required.extend(SRC/'Deform'/f for f in ('NeDO.h','Weights.h'))
        required.extend([SRC/'Spatial/Space.h',SRC/'Play/AF/TravelerCards.h',
                         TOOLS.parent/'CoreLib/include/af/Coat.h'])
        required.extend(TOOLS/'Giants'/f for f in ('forms.py','cards.py'))
    h=hashlib.sha256()
    for path in sorted(set(required)):
        h.update(path.relative_to(GAME).as_posix().encode()+b'\0')
        h.update(bytes.fromhex(digest(path)))
    return h.hexdigest()

def traveler(folder):
    import numpy as np
    import struct
    sys.path.insert(0,str(TOOLS/'Creatures'))
    from specimen import pack,gl
    exe=folder/'Travelers'
    subprocess.run(['c++','-std=c++17','-O2','-ffp-contract=off','-Wall','-Wextra','-Werror',
        '-DAINCRAD_VISIONOS=1','-I',SRC,'-I',SRC/'Play',HERE/'Travelers.cpp',
        SRC/'Play/Draw.cpp',SRC/'Spatial/Space.cpp',
        '-Wl,-dead_strip' if sys.platform=='darwin' else '-Wl,--gc-sections','-o',exe],check=True)
    subprocess.run([exe,GAME/'Art/People',folder],check=True)
    def surfaces(name):
        raw=(folder/(name+'.afplate')).read_bytes()
        assert raw[:4]==b'AFP1'
        j=4
        while j<len(raw):
            size=struct.unpack_from('<I',raw,j)[0];j+=4
            k=raw[j:j+size].decode('utf-8');j+=size
            n,m=struct.unpack_from('<II',raw,j);j+=8
            a=np.ndarray((n,6),dtype='<f4',buffer=raw,offset=j,strides=(28,4))
            ink=np.ndarray(n,dtype='<u4',buffer=raw,offset=j+24,strides=(28,))
            rgb=(ink[:,None]>>np.array([16,8,0],dtype='u4'))&255
            j+=n*28
            tri=np.frombuffer(raw,'<u4',m,j).reshape(-1,3);j+=m*4
            v=a[:,:3].astype(float)
            normal=a[:,3:].astype(float)
            bad=np.linalg.norm(normal,axis=1)<.01
            normal[bad]=[0,0,1]
            normal/=np.linalg.norm(normal,axis=1)[:,None]
            yield k,k,v,tri,normal,rgb,None,None
        assert j==len(raw)
    def bounds(layers,base):
        v=np.concatenate([gl(q[2]) for q in layers if not q[0].startswith('Outfit.')])
        v=(v-np.array([0.,base,0.]))*1000.
        return dict(min=v.min(0).tolist(),max=v.max(0).tolist())
    rows=[]
    for code in HEADS:
        layers=list(surfaces(code))
        slim=list(surfaces(code+'-view'))
        allParts={part[0]:part[2] for part in layers}
        floor=float(allParts['Body'][:,2].min())
        ext=bounds(layers,floor)
        crown=float(allParts['Head'][:,2].max()-floor)*1000
        span=float(np.ptp(allParts['Hands'][:,0]))*1000
        row=dict(id=code,name={'P01':'桐人','P02':'亚丝娜'}[code],kind='hero',pose='T',
                 glb=code+'.glb',previewGlb=code+'-view.glb',heightMm=crown,topMm=ext['max'][1],
                 spanMm=span,topLabel='含头发最高点',boundsMm=ext,revision='AF · 布衣与原骨架')
        for key,geometry in [('glb',layers),('previewGlb',slim)]:
            box,count=pack(folder/row[key],geometry,None,1.,floor,dict(units='m',stance='T'),skinned=False)
            if key=='glb':
                row.update(outfitBoundsMm=box,triangles=count)
            else:row['previewTriangles']=count
        rows.append(row)
    return rows

def generate(group,folder):
    if group=='travelers':return traveler(folder)
    subprocess.run([sys.executable,'-B',TOOLS/'Creatures/build.py',folder],check=True)
    items=json.loads((folder/'index.json').read_bytes())['items']
    items[0]['rigGlb']='M02-rig.glb'
    return items

def validate(rows,folder):
    sys.path.insert(0,str(CLAY))
    from scale_audit import measure
    for row in rows:
        high,low=[measure(folder/row[key],row)['marksMm'] for key in ('glb','previewGlb')]
        error=max(abs(high[k]-low[k]) for k in high)
        if error>5:raise ValueError((row['id'],'LOD',error))
        row['lodMm']=error

def jsonBytes(obj):
    return (json.dumps(obj,allow_nan=False,sort_keys=True,separators=(',',':'),ensure_ascii=False)+'\n').encode()

def ensure():
    if not __debug__:raise RuntimeError('AF verification needs assertions')
    start=time.monotonic()
    TARGET.mkdir(exist_ok=True,parents=True)
    index=TARGET/'index.json'
    with (TARGET/'.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        prior={}
        with contextlib.suppress(OSError,ValueError,KeyError,TypeError,AttributeError):
            old=json.loads(index.read_bytes())
            if old.pop('checksum')==hashlib.sha256(jsonBytes(old)).hexdigest():
                prior=old['groups']
        records={};rows=[]
        with tempfile.TemporaryDirectory(prefix='.af-',dir=TARGET)as temp:
            staging=Path(temp)
            for group,names in FILES.items():
                key=revision(group)
                entry=prior.get(group,{})
                if entry.get('source')==key and all((TARGET/n).is_file() and not (TARGET/n).is_symlink()
                       and digest(TARGET/n)==entry.get('outputs',{}).get(n) for n in names):
                    records[group]=entry
                else:
                    print('AF scale rebuild',group,flush=True)
                    items=generate(group,staging)
                    validate(items,staging)
                    records[group]=dict(source=key,items=items,outputs={n:digest(staging/n)for n in names})
                rows.extend(records[group]['items'])
            if [r['id'] for r in rows]!=['P01','P02','M02']:raise ValueError('Incomplete AF roster')
            if any(revision(g)!=v['source'] for g,v in records.items()):raise RuntimeError('AF inputs changed')
            for names in FILES.values():
                for name in names:
                    if (staging/name).exists():(staging/name).replace(TARGET/name)
            result=dict(version=1,units='m',groups=records,items=rows)
            result['checksum']=hashlib.sha256(jsonBytes(result)).hexdigest()
            payload=jsonBytes(result)
            if not index.is_file() or payload!=index.read_bytes():
                pending=staging/'pending.json';pending.write_bytes(payload);pending.replace(index)
    print('AF scale verified three figures in %.3f s'%(time.monotonic()-start))
if __name__=='__main__':ensure()
