"""Derive AF blink displacements directly from the generated cornea and lid margins."""
import numpy as np
from scipy.ndimage import gaussian_filter1d,map_coordinates
from atelier import ramp
from portrait import surface_depth

def closure(rows,eye,code):
    # The cornea intersects the closed skin surface. Find both true visible
    # margins at each x to seat lids, waterline and lash fans on the same arc.
    out={};res=7;radius=62;offset=29
    def depth(k):
        v,t=rows[k];return surface_depth(v,t,res,radius,offset,33)
    skin=depth('Head')
    for key in ['Head','Head.Lash','Head.LashTips','Head.Waterline']:
        out[key]=np.zeros((len(rows[key][0]),2),'f')
    for k,side in [('Head.GlobeL',-1),('Head.GlobeR',1)]:
        globe=depth(k);mask=(globe>skin+.002)&(globe>0.)
        cols=np.flatnonzero(mask.sum(0)>4)
        assert len(cols)>90,(code,k,'no eye opening')
        roof=gaussian_filter1d((len(mask)-1-mask[::-1,cols].argmax(0))/res-offset,3.)
        floor=gaussian_filter1d(mask[:,cols].argmax(0)/res-offset,3.)
        xc=cols/res-radius
        for name,delta in out.items():
            x,y,z=rows[name][0].T
            band=ramp(xc[0]-3,xc[0]+1.4,x)*ramp(xc[-1]+3,xc[-1]-1.4,x)*ramp(-1.,8.,y)*ramp(24.,13.,abs(z))
            upper=np.interp(x,xc,roof);lower=np.interp(x,xc,floor)
            closed=lower+(upper-lower)*.25
            if name=='Head':
                a=np.clip((z-lower)/np.maximum(.5,upper-lower),0.,1.)
                dz=(closed-(lower+a*(upper-lower)))*band
                zz=z+dz
                cap=map_coordinates(globe,[(zz+offset)*res,(x+radius)*res],order=1,mode='nearest')
                dy=np.clip(cap+.11-y,0.,5.2)*band
            else:
                dz=(closed-(lower if name.endswith('Waterline') else upper))*band
                cap=map_coordinates(globe,[(z+dz+offset)*res,(x+radius)*res],order=1,mode='nearest')
                dy=np.maximum(0.,np.minimum(2.,cap+.54-y))*band
            delta+=np.c_[dy,dz]
    return out
