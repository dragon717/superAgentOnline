"""Coordinates and primitive records for the reusable clothing patterns."""
import numpy as np
from atelier import gl

def local(a):return a.astype(float)@gl.R*1000
def mesh(k,v,f,n,tone=None):
    attrs=dict(POSITION=gl.rot(v*.001),NORMAL=gl.rot(n))
    if tone is not None:
        attrs['COLOR_0']=np.broadcast_to(np.asarray(tone,dtype='f'),v.shape).copy()
    return k,attrs,f.astype('<u4').ravel()
