"""Blender -b -t 3 --factory-startup --python Editor/FieldLight/bake_tide.py
Bake only short-range cavities within an articulated section. No world light,
moving shadow, ground, or adjacent limb is stamped onto the sculpt.
"""
from math import sin, cos, sqrt, pi, exp
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
import struct, zlib, os, sys

root = Path(os.environ.get('AF_GIANT_OUTPUT',Path(__file__).resolve().parents[2])) / 'Art' / 'Tide'
dtype = np.dtype([('p','<f4',3), ('n','<f4',3), ('ink','<u4'), ('ids','u1',4), ('w','u1',4)])
recipe = {
    # Source colour codes identify the original Blender material slots.
    # (perceptual roughness, thin tissue, metalness)
    '938d81 4b5560': (.64,.76,0), '726d63 343e48': (.62,.66,0),
    'aaa397 63707d': (.75,0,0), 'ccc5b3 8f979d': (.80,0,0),
    '888573 586473 cac0aa ada48e': (.84,0,0), 'e4d5b5 d9d3bd': (.42,.085,0),
    'e2c997 b6c6c8': (.51,0,0), '60554c': (.49,0,.87), 'b4854d': (.39,0,.82),
    'e1d3ba': (.72,0,0), 'bd6340 64684a': (.85,.18,0), '595f60': (.83,0,0),
    '473723 17434d f7ad35 77f3e2 fff7d1 1e1b17 0a212a': (.18,0,0),
    '564e43 414b53': (.49,0,0), '473d36 212e3a 5a5347 354554': (.80,0,0)
}
palette={int(token,16):value for keys,value in recipe.items() for token in keys.split()}
count = 32
rays=[Vector((cos(i*2.39996323)*sqrt((i+.5)/count),
              sin(i*2.39996323)*sqrt((i+.5)/count),sqrt(1-(i+.5)/count))) for i in range(count)]

def bake(key):
    raw=(root/(key+'.mesh')).read_bytes()
    tag, version, n, size=struct.unpack_from('<4sIII',raw)
    assert tag==b'TIDE' and version==2 and len(raw)==16+n*36+size*4
    data=np.frombuffer(raw,dtype, n, 16)
    tri=np.frombuffer(raw,'<u4',size,16+n*36).reshape(-1,3)
    pts=data['p'].astype(float)
    group=data['ids'][np.arange(n),np.argmax(data['w'],axis=1)]
    # Avoid baking the head, legs and torso together. Bind each flexible
    # chain as one region so there are no dark joint seams.
    group=np.where(group>=24,24,np.where(group>=8,8+4*((group-8)//4),group))
    out=np.zeros((n,4),dtype='f')
    for k in np.unique(group):
        faces=tri[group[tri[:,0]]==k]
        if not len(faces):continue
        idx,inv=np.unique(faces,return_inverse=True)
        tree=BVHTree.FromPolygons(pts[idx].tolist(),inv.reshape(-1,3).tolist(),all_triangles=True)
        for i in np.flatnonzero(group==k):
            p=Vector(pts[i])
            norm=Vector(data['n'][i]).normalized()
            rough,skin,metal=palette[int(data['ink'][i])&0xffffff]
            rot=norm.to_track_quat('Z','Y')
            base=p+norm*.009
            strength=0.
            for r in rays:
                hit=tree.ray_cast(base,rot @ r,.95)[3]
                if hit is not None:strength+=(1.-hit/.95)**1.2
            if skin:
                thickness=tree.ray_cast(p-norm*.009,-norm,1.2)[3]
                skin*=.21+.79*exp(-3.2*(thickness if thickness is not None else 1.2))
            out[i]=(max(.12,1.-strength/count),rough,skin,metal)
    assert np.isfinite(out).all() and out[:,1].min()>.1
    result=struct.pack('<4sII',b'SRF1',n,zlib.crc32(raw))+np.uint8(out*255+.5).tobytes()
    (root/(key+'.surf')).write_bytes(result)
    print('FIELD_SURFACE',key,n,'ao',np.percentile(out[:,0],[1,25,75]),'tissue',np.count_nonzero(out[:,2]),flush=True)
keys=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['A','B']
if not keys or not set(keys)<=set('AB'):
    raise ValueError('Expected giant keys A and/or B')
for code in keys:bake(code)
