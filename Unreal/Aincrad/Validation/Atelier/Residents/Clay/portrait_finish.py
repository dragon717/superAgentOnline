"""Linear pigment and fibre parameters of AF hair sweeps."""
import numpy as np
from atelier import CODES,unit
from finish_heads import PALETTE,col,strands

LINEN=['d4b998','ecdbbc','d2dfdf','ceae81','a44333','efdfbc','48465f','b8a1bf']

def groom(v,f,code,key,extract=False):
    i=CODES.index(code);base=col(PALETTE[i][1])
    c=np.tile(base,(len(v),1));uv=None;paths=[];tangent=np.zeros_like(v);tangent[:,2]=1.
    if key.endswith(('Ribbon','Binding')):
        c[:]=col('943528' if code=='A02' else 'ddcab3' if code=='K02' else 'a47435')
        return c,None,paths,tangent
    if key.endswith('Underlay'):return c*.64,None,paths,tangent
    rng=np.random.default_rng(7350+i+sum(map(ord,key)))
    uv=np.zeros((len(v),2),'f')
    # Each stroke is a set of ring sections with two cap vertices.
    ids=np.flatnonzero(f[:,0]>np.maximum.accumulate(f.max(1)).astype('i8').__array__().take(np.maximum(np.arange(len(f))-1,0)))
    breaks=np.r_[0,ids,len(f)]
    for lo,hi in zip(breaks,breaks[1:]):
        a=int(f[lo,0]);end=int(f[lo:hi].max())+1
        cols=int(f[lo,2])-a-1
        if cols<6 or cols>80 or (end-a-2)%cols!=0:continue
        p=v[a:end-2].reshape(-1,cols,3)
        if len(p)<5:continue
        center=p.mean(1)
        along=np.linspace(0,1,len(p))[:,None];across=np.arange(cols)[None,:]*2.*np.pi/cols
        uv[a:end-2,0]=np.broadcast_to(.5+.5*np.cos(across),(len(p),cols)).ravel()
        uv[a:end-2,1]=np.broadcast_to(along,(len(p),cols)).ravel()
        grain=1.+.11*np.sin(across*7.+along*2.6)+.073*np.sin(across*12.+along*4.7)
        value=(.59+.55*np.sin(2.44*along)) * grain * rng.uniform(.81,1.17)
        c[a:end-2]*=value.ravel()[:,None]
        tangent[a:end-2]=unit(np.gradient(p,axis=0)).reshape(-1,3)
        if extract and len(p)>13 and cols>8:
            paths.extend(strands(p,center,50 if cols>=26 else 20,rng))
    return c,uv,paths,tangent
