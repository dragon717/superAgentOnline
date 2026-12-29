"""Read-only outline measurement against the supplied 2172 x 724 A02 boards."""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image

def mask(path, bare):
    a=np.asarray(Image.open(path).convert("RGB"),dtype=np.int32)
    if a.shape!=(724,2172,3):
        raise ValueError("Use the original A02 triptych and the 724 px camera")
    if bare:
        return (a[:,:,0]-a[:,:,2]>9)&(a[:,:,0]>45)
    color=np.median(a[:40,:50,:],axis=(0,1))
    return np.max(np.abs(a-color),axis=2)>30

def report(ref,model,bare):
    a=mask(ref,bare)
    b=mask(model,bare)
    stats={}
    for i,name in enumerate(("front","turn45","side")):
        sl=slice(i*724,(i+1)*724)
        src=a[:,sl];fit=b[:,sl]
        lo,hi=(113,544) if bare else (0,555)
        d=[]
        for row in range(lo,hi):
            px=np.flatnonzero(src[row]);py=np.flatnonzero(fit[row])
            if len(px) and len(py):
                d.extend([int(px[0]-py[0]),int(px[-1]-py[-1])])
        if not d:
            raise ValueError("No matching silhouettes")
        s=src[lo:hi];q=fit[lo:hi]
        stats[name]={"outline_samples":len(d),"mean_abs_px":round(float(np.mean(np.abs(d))),3),
                     "p95_abs_px":round(float(np.percentile(np.abs(d),95)),3),
                     "mask_iou":round(float((s&q).sum()/(s|q).sum()),6)}
    return stats

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("render",type=Path)
    p.add_argument("--hair",action="store_true")
    args=p.parse_args()
    print(json.dumps(report(args.source,args.render,not args.hair),indent=2))
