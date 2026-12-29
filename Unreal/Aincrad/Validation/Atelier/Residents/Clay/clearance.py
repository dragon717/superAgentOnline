"""Fit the hanging groups to the final solid garments in rest space.
The corrected shape is written to each hair mesh. No render-time cutout."""
from portrait import *
from scipy.ndimage import maximum_filter, gaussian_filter
def fit_drape(p,m):
    name={1:'Hair.Tail',2:'Hair.Length',3:'Hair.Plait',7:'Hair.Tail'}.get(p.i)
    if not name:return
    keys=[k for k in m.mesh if k.startswith(('Clothes.','Cover.','Equip.'))]
    obstacle,faces,_=m.combined(keys)
    # The braid crosses the acromion from above. Other lengths lie behind the back.
    axis=2 if p.i==3 else 1
    center=p.joints['upperarm_r'][2]
    def frame(v):
        if axis==2:return np.c_[v[:,0],v[:,2]-center+285,v[:,1]]
        return np.c_[v[:,0],-v[:,1],v[:,2]-center]
    above,below=(390,315) if axis==2 else (323,680)
    side=421
    transformed=frame(obstacle)
    depth=surface_depth(transformed,faces,1,side,below,above)
    depth=maximum_filter(depth,5)
    def sample(values,q):
        x,h,z=q.T
        return map_coordinates(values,[z+below,x+side],order=1,mode='nearest')
    settings=[]
    for it in range(3):
        diff=np.zeros_like(depth)
        for v,t,n in m.mesh[name]:
            coords=frame(v)
            x,h,z=coords.T
            if axis==2:sel=(v[:,2]>center+33.)&(v[:,1]<145.)
            else:sel=(v[:,1]<-20.)&(v[:,2]<center+133.)
            sel&=(abs(x)<side-2)&(z>-below+1)&(z<above-1)
            q=coords[sel]
            required=sample(depth,q)+4.4-q[:,1]
            np.maximum.at(diff,((q[:,2]+below).round().astype(int),(q[:,0]+side).round().astype(int)),required)
        settings.append(round(float(diff.max()),3))
        if diff.max()<.25:break
        widths=[(55,47),(32,27),(16,15)]
        sweep=maximum_filter(diff,widths[it])
        sweep=gaussian_filter(sweep,[s*.33 for s in widths[it]])
        updated=[]
        for v,t,n in m.mesh[name]:
            q=frame(v)
            weight=ramp(center+10.,center+58.,v[:,2])*ramp(157,91,v[:,1]) if axis==2 else ramp(8,-47,v[:,1])*ramp(center+178.,center+91.,v[:,2])
            push=sample(sweep,q)*weight
            v=v.copy()
            v[:,axis]+=push*(1. if axis==2 else -1.)
            updated.append((v,t,vnorm(v,t)))
        m.mesh[name]=updated
    m.report['drape_clearance_passes_mm']=settings
