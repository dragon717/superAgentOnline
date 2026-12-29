"""Fine registration against side and front measuring stations; erosion carved
into the actual shell. Neutral landmarks are also supplied to the game rig."""
from forms import *
def register(v,k):
    """Apply the same continuous metric corrections to every layer and bone."""
    a,b,c=np.asarray(v,dtype=float).T
    if k=='A':
        # Widen the saddle over the ribs and narrow the waist of the legs.
        tail=smooth(-10,-21,a)
        waist=smooth(6.9,3.2,c)
        back=smooth(-4,-10,a)
        shift=(-.52*back-.48*(1.-back))*waist
        shift+=.29*smooth(17,24,a)
        a=a+shift
        b=b*(1.+.16*smooth(10.7,15.7,c)*smooth(18.2,16.2,c)*smooth(17.,10.,np.abs(a))
             +.055*smooth(8.,11.4,c)*smooth(16.,14.,c)*smooth(10.,5.,np.abs(a))+.206*tail)
        b-=np.sign(b)*(.34*waist+.53*waist*back)*smooth(.47,3.1,np.abs(b))
        c=c+.29*smooth(1.45,5.,c)*smooth(8.,5.,c)*smooth(8.,3.,np.abs(a))
    else:
        # Keep the wrist wide and the sternum narrower than the forefeet.
        profile=np.interp(a,[-23,-16,-12,-9,-7,-4.6,-2,0,2.2,4.2,6,8,12,15.3],
                          [.91,.69,.68,.73,.85,.90,.767,.77,.84,.86,.86,.882,.876,.893])
        column=smooth(4.7,1.6,c)
        b=b*(profile+(np.where(a>0,.943,.882)-profile)*column)
        b=b*(1.+.118*smooth(10.15,12.8,c))
        c+=.56*smooth(2.8,4.,c)*smooth(6.7,4.5,c)*smooth(4.,.35,np.abs(a))
        # Lower the taper of the tail without flattening its upturned tip.
        c-=(.63+.48*smooth(0.,-12.,a))*smooth(-6.,-12.,a)*smooth(-21.1,-15.3,a)*smooth(2.8,4.85,c)
        a+=.185*smooth(-2.,-6.33,a)*smooth(4.52,1.83,c)
    return np.column_stack((a,b,c))
def quarter(v,f):
    u=f[:,0];w=f[:,1];h=f[:,2]
    edges=np.stack((np.stack((u,w),1),np.stack((w,h),1),np.stack((h,u),1)),1)
    a=edges.min(axis=2).astype('int64');b=edges.max(axis=2)
    codes=a*len(v)+b
    uniq,ix=np.unique(codes.ravel(),return_inverse=True)
    i,j,k=(ix.reshape(-1,3)+len(v)).T
    v2=np.vstack((v, (v[uniq//len(v)]+v[uniq%len(v)])*.5))
    f2=np.vstack((np.array((u,i,k)).T,np.array((i,w,j)).T,np.array((k,j,h)).T,np.array((i,j,k)).T))
    return v2,f2.astype('i')
def finish(m):
    for (tag,material,bone),blocks in m.parts.items():
        for j,(raw,f) in enumerate(blocks):
            v=register(raw,m.name)
            if m.name=='B':
                if bone=='tail':
                    v[:,1]-=.71*smooth(-7.2,-15.,v[:,0])
                if bone=='jaw':
                    # Align the bottom arcade with the rounded lip, and bury
                    # broad root ends so only the projecting teeth read.
                    if material=='tusk':
                        insert=smooth(11.2,12.3,v[:,0])*smooth(5.19,4.72,v[:,2])
                        v[:,0]-=.318*insert;v[:,1]*=1.-.058*insert
                    if tag.startswith('02 下颌'):
                        v[:,2]+=.094*smooth(11.07,12.6,v[:,0])
            else:
                # Maintain enough skin between the load-bearing plates.
                if tag.startswith('05 皮褶'):
                    v[:,1]*=.988
                if bone=='beard':
                    v[:,2]-=.42*smooth(7.06,4.98,v[:,2])
            if material in ('plate','scale','crest','tusk','stone','stone2') and not any(w in tag for w in ['细纹','棱脊','束带','脊线','尾棘','窄脊']):
                a,b,c=v.T
                if len(v)>63 and len(f)<2000 and int(tag[:2]) in (3,5,7,8,9) and np.ptp(v,axis=0).max()>1.22:
                    v,f=quarter(v,f)
                n=normal(v,f);a,b,c=v.T
                d=.19 if m.name=='A' else .131
                seam=np.sin(2.2*a+1.41*b-.76*c+.76*np.sin(5.7*c+.52*b)+.56*np.cos(1.52*a-.21*b))
                tool=np.sin(5.78*a+2.6*b+1.18*c+np.cos(b*3.7+c*.9))
                relief=np.sin(2.12*a+1.51*b+1.8*c)*np.cos(3.6*c+1.3*b)
                pits=(.161*relief+.051*np.sin(9.85*b-8.95*c)*np.sin(11.61*a-4.82*b)+.09*tool)
                pits-=.219*np.maximum(seam,.0)**18*smooth(.13,.81,tool)
                size=0.24 if material in ('stone2','stone','tusk') else 1.
                v+=n*(d*size*pits)[:,None]
            blocks[j]=(np.ascontiguousarray(v,dtype='f'),np.ascontiguousarray(f,dtype='i'))
