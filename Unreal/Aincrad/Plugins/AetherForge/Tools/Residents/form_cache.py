"""Extract the existing AF body and its measured joint frame for in-world assembly."""
from pathlib import Path
import json
import struct


NAME = "ResidentForms.bin"
ROLES = ("A01","A02","A03","A04","K01","K02","K03","K04")
LANDMARKS = ("pelvis",) + tuple(f"{key}_{side}" for side in "lr" for key in
    ("upperarm","lowerarm","hand","middle_03","thigh","calf","foot","ball"))


def body(path):
    import numpy as np
    # Produced by gallery.write_glb. The head and hands cannot be selected
    # by a material colour. Body is the connected AF surface below the jaw.
    with path.open('rb') as stream:
        kind,version,total,n,chunk=struct.unpack("<4sIIII",stream.read(20))
        if (kind,version,total,chunk)!=(b"glTF",2,path.stat().st_size,0x4e4f534a):
            raise ValueError(f"Invalid AF overview {path}")
        doc=json.loads(stream.read(n))
        size,kind=struct.unpack("<I4s",stream.read(8))
        raw=stream.read()
        if kind!=b"BIN\0" or size!=len(raw):raise ValueError(f"Missing AF geometry {path}")

    def get(index,vector):
        a=doc["accessors"][index]
        view=doc["bufferViews"][a["bufferView"]]
        expected=(5126,"VEC3") if vector else (5125,"SCALAR")
        if (a['componentType'],a['type'])!=expected or 'byteStride' in view:
            raise ValueError("Unexpected AF mesh layout")
        fmt='<3f' if vector else '<u4'
        return np.frombuffer(raw,dtype=fmt,count=a["count"],offset=view["byteOffset"])

    part,=[m for m in doc["meshes"] if m["name"]=="Body"]
    mesh,=part["primitives"]
    positions=get(mesh["attributes"]["POSITION"],True)
    tris=get(mesh["indices"],False)
    if (not 2000<=len(positions)<65536 or not 0<len(tris)<180000 or len(tris)%3 or
            tris.max()>=len(positions) or not np.isfinite(positions).all()):
        raise ValueError(f"Invalid AF body {path}")
    return positions[:,[0,2,1]].astype('d')*[1000.,-1000.,1000.],tris


def quantize(mm):
    import numpy as np
    # Signed 1/16 mm. Validate before narrowing to avoid wrap on a new card.
    xyz=np.rint(mm*16.)
    if not np.isfinite(xyz).all() or np.max(abs(xyz))>32767:raise ValueError("AF form out of range")
    return xyz.astype('<i2').tobytes()


def generate(folder):
    import numpy as np
    source=folder/'residents'
    rows={r['id']:r for r in json.loads((source/'index.json').read_bytes())['items']}
    if set(rows)!=set(ROLES):raise ValueError("Incomplete resident set")
    data=bytearray(struct.pack('<4sI',b'AFB1',len(ROLES)))
    for i,code in enumerate(ROLES):
        table=rows[code]['jointsMm']
        bind=np.array([table[j] for j in LANDMARKS])[:,[0,2,1]]*[1.,-1.,1.]
        points,idx=body(source/f'{code}.overview.glb')
        data.extend(struct.pack('<III',i,len(points),len(idx)))
        data.extend(quantize(bind))
        data.extend(quantize(points))
        data.extend(idx.astype('<u2').tobytes())
    (folder/NAME).write_bytes(data)


if __name__=='__main__':
    import sys
    generate(Path(sys.argv[1]))
