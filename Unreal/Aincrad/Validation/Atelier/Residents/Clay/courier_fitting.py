"""Attach A02's rigid satchel fittings in a bag-local frame, in millimetres.
Every supplied vertex and triangle index is retained. No dependency on SciPy
or Blender, so the authoring pass and an editable study can use the same fit.
"""
import numpy as np

def islands(p,faces):
    tri=np.asarray(faces,dtype=np.int64).reshape(-1,3)
    roots=np.arange(len(p))
    while True:
        group=roots[tri]
        lower=group.min(1)
        updated=roots.copy()
        for column in group.T:
            np.minimum.at(updated,column,lower)
        updated=updated[updated]
        if np.array_equal(updated,roots):
            break
        roots=updated
    return [np.flatnonzero(roots==i) for i in np.unique(roots)]

def fit(parts):
    """Return adjusted copies of the four meshes that share these fasteners."""
    case='Outfit.Props.Letter'
    holder='Outfit.Equip.Holder'
    buckle='Outfit.Equip.Buckles'
    studs='Outfit.Equip.Fixings'
    result={name:parts[name][0].astype(float,copy=True) for name in (case,holder,buckle,studs)}
    pieces={k:islands(*parts[k]) for k in result}
    p=result[case]
    shell=max(pieces[case],key=lambda group:np.prod(np.ptp(p[group],axis=0)))
    centre=p[shell].mean(0)
    straps=[p[indices].mean(0) for indices in pieces[case]
            if np.ptp(p[indices,2])>75 and np.linalg.norm(np.ptp(p[indices,:2],axis=0))<35]
    if len(straps)!=2:
        raise ValueError('A02 needs two bag straps')
    straps=np.array(sorted(straps,key=lambda a:a[0]))
    up=np.array([0.,0.,1.])
    across=straps[1]-straps[0];across[2]=0;across/=np.linalg.norm(across)
    normal=np.cross(up,across)
    if np.dot(straps.mean(0)-centre,normal)<0:
        normal*=-1
    basis=np.stack([across,normal,up],axis=1)
    # A clearance measured along the back of the case limits inward travel.
    box=(p[shell]-centre)@basis
    low,high=box.min(0),box.max(0)
    lining=np.concatenate([parts['Outfit.Clothes.'+k][0] for k in ('Overlap','Hem','Sash')])
    local=(lining-centre)@basis
    inner=local[((local[:,[0,2]]>=low[[0,2]])&(local[:,[0,2]]<=high[[0,2]])).all(1)]
    if not len(inner):
        raise ValueError('No skirt support under bag')
    ease=low[1]-inner[:,1].max()
    pull=normal*np.clip(ease-7.,0.,20.)
    result[case]-=pull
    # The two side rings belong to the body of the bag. The belt-side keeper
    # and shoulder strap keep their original attachment to the torso.
    def centre_of(name,group):
        return (result[name][group].mean(0)-centre)@basis
    rings=0
    for ids in pieces[holder]:
        a,b,h=centre_of(holder,ids)
        if abs(a)>55 and abs(b)<18 and 36<h<78:
            result[holder][ids]-=pull
            rings+=1
    if rings!=2:
        raise ValueError('A02 bag ring layout changed')
    # Re-seat the frame, tongue and rivet on each actual leather strip.
    # Broad waist deformation must never be applied to individual rivets.
    found=np.zeros((2,3),int)
    for name in (buckle,studs):
        for ids in pieces[name]:
            a,b,h=centre_of(name,ids)
            if not (b>18 and -32<h<48):
                continue
            side=int(a>0)
            anchor=straps[side]-pull
            xyz=result[name][ids]
            q=(xyz-xyz.mean(0))@basis
            dims=np.maximum(1.e-6,np.ptp(q,axis=0))
            if name==studs:
                # Uniform brass cap, seated into the 3.8 mm facing.
                rad=np.linalg.norm(q,axis=1).max()
                q=q*(3.3/rad)+[0.,4.,30.]
                kind=2
            elif dims[0]>20:
                plane=np.column_stack((q[:,0],q[:,2]))
                q[:,1]-=plane@np.linalg.lstsq(plane,q[:,1],rcond=None)[0]
                q*=np.array([27.7,3.7,29.7])/np.maximum(1.e-5,np.ptp(q,axis=0))
                q+=[0.,4.,-9.]
                kind=0
            else:
                q-=np.outer(q[:,2],q[:,2]@q/max(.0001,np.dot(q[:,2],q[:,2]))*[1,1,0])
                q*=np.array([2.74,2.74,17.55])/np.maximum(1.e-5,np.ptp(q,axis=0))
                q[:,1]-=.063*q[:,2]
                q+=[0.,5.3,-4.775]
                kind=1
            found[side,kind]+=1
            result[name][ids]=anchor+q@basis.T
    if not np.all(found==1):
        raise ValueError('Expected a frame, tongue and rivet on each A02 strap')
    return result
