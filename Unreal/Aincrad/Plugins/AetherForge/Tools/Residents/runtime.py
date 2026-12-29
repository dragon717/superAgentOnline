"""Common units for the resident generator and the independent comparison reader."""
from pathlib import Path
import sys,os,json,struct,hashlib
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.spatial import cKDTree
HERE=Path(__file__).resolve().parent
AF=Path(os.environ.get('AF_PLUGIN',HERE.parents[1])).resolve()
UE=AF.parents[1]
CLAY=UE/'Validation/Atelier/Residents/Clay'
sys.path[:0]=[str(AF/'Tools/CharacterRoom'),str(CLAY)]
from meshes import VIEW,SOURCE,Mesh,skin_visibility
from atelier import CODES,NAMES,unit,vnorm,bell,ramp,norm,X,Y,Z,PI
from likeness import STUDIES
from portrait_fit import PLATES
from finish_heads import PALETTE
from portrait_finish import LINEN

def rgb(col):
    if isinstance(col,str):return np.frombuffer(bytes.fromhex(col),dtype='u1').astype(float)
    return np.asarray(col,float)

def select(v,f,valid):
    # No geometric modification, just a compact vertex map for the selected faces.
    keep=f[valid[f].all(1)];use=np.zeros(len(v),bool);use[keep]=1
    table=np.cumsum(use,dtype='i4')-1
    return v[use],table[keep].astype('<u4')

def native(raw):
    kind,n,m,stride=struct.unpack_from('<4I',raw)
    if (kind,stride)!=(0x31524641,SOURCE.itemsize):raise ValueError('af_character')
    src=np.frombuffer(raw,SOURCE,n,16)
    f=np.frombuffer(raw,'<u4',m,16+n*stride).reshape(-1,3)
    return src,f

def join(items):
    vv=[];tt=[];offset=0
    for v,f in items:
        vv.append(v);tt.append((f+offset).astype('<u4'));offset+=len(v)
    return np.concatenate(vv),np.concatenate(tt)

def view(v,f,colors,tag,flags=0,n=None):
    result=np.zeros(len(v),VIEW)
    result['p']=v*.001;result['n']=vnorm(v,f) if n is None else n
    result['rgba'][:,:3]=np.rint(np.clip(colors,0,255))
    result['rgba'][:,3]=tag;result['part']=flags
    return result,f.astype('<u4')

def write(path,parts,fibres=b''):
    v,f=join(parts)
    assert np.isfinite(v['p']).all() and np.isfinite(v['n']).all()
    assert f.size and f.max()<len(v) and f.min()>=0
    out=Mesh(v,f.reshape(-1),fibres=fibres).packet()
    path.write_bytes(out)
    return dict(vertices=len(v),triangles=len(f),sha256=hashlib.sha256(out).hexdigest())

def read(p):
    b=p.read_bytes();magic,n,m,stride,g,t=struct.unpack_from('<6I',b)
    assert magic==0x32504f54 and stride==VIEW.itemsize and len(b)==24+n*stride+4*m+g*512+t
    return np.frombuffer(b,VIEW,n,24),np.frombuffer(b,'<u4',m,24+n*stride).reshape(-1,3)
