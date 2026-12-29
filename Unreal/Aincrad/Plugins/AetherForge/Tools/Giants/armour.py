"""Carved stone defences. Each scute has a root, undercut, lip, raised ridge
and a chipped polygonal edge. Plates overlap in the actual mesh, not a texture."""
from anatomy import *
from scipy.ndimage import median_filter,gaussian_filter,maximum_filter,distance_transform_edt,map_coordinates
def tile(m,name,fn,material='plate',bone='body',seed=1,stone=True,short=False,width=1.,grooves=True):
    # t fore-to-aft or proximal-to-distal, u across, h along local surface normal.
    # Irregular fracture, not a sinusoidal outline. An offset cutting plane is
    # used on every 3rd rim. Edge thickness remains visible from underneath.
    rng=np.random.default_rng(abs(23713*int(seed)+7))
    if stone:
        pts=[[.06,-.48],[.23,-.91],[.53,-1.],[.683,-.96],[.88,-.78],[.92,-.51],[.925,-.276],[1.05,.05],
          [.944,.31],[.936,.56],[.89,.8],[.69,1.],[.35,.981],[.129,.73],[.012,.42],[.014,-.164]]
    else:
        pts=[[.018,-.38],[.18,-.81],[.42,-1.03],[.621,-.94],[.89,-.574],[.86,-.48],[1.072,0.],
             [.914,.32],[.836,.363],[.722,.7],[.54,.96],[.44,1.03],[.24,.89],[.133,.7],[.02,.34]]
    pts=np.array(pts,dtype=float)
    pts[:,0]+=rng.uniform(-.051,.051,len(pts));pts[:,1]+=rng.uniform(-.067,.067,len(pts))
    center=np.array((.44,0.))
    if not short:
        pp=[]
        for i,v in enumerate(pts):
            pp.append(v);w=pts[(i+1)%len(pts)]
            if i%4==seed%4:
                pp.extend([blend(v,w,.41),blend(blend(v,w,.51),center,rng.uniform(.064,.124)),blend(v,w,.65)])
        pts=np.array(pp)
    def panel(t,u):
        return ((.27 if stone else .196)+(.54 if stone else .626)*t+.34*(1.-np.abs(u))
                +.088*np.sin(t*11+seed)*np.sin(5*u+seed)-.04*np.sin(16*u+2*t+seed))
    def art(t,u,d):
        return fn(t,u,(panel(t,u)+d)*width)
    layers=[]
    for s,d in [(.62,-1.35),(.92,-.73),(.985,-.54),(1.,-.188),(.97,-.073),(.93,0.),(.75,.017),(.41,.053),(.12,.092)]:
        q=pts*s+center*(1.-s)
        layers.append(art(q[:,0],q[:,1],d))
    g=np.array(layers);ic,n=g.shape[:2];f=[]
    for j in range(ic-1):
        for k in range(n):
            a=j*n+k;b=j*n+(k+1)%n;c=b+n;d=a+n;f.extend([[a,b,c],[a,c,d]])
    v=np.vstack([g.reshape(-1,3),g[0].mean(0),g[-1].mean(0)])
    for k in range(n):
        a,b=k,(k+1)%n;f.extend([[b,a,len(v)-2],[a+n*(ic-1),b+n*(ic-1),len(v)-1]])
    m.add(name,v,np.array(f),material,bone)
    if grooves:
        # One sharp median arris split toward the outer edge. The raised edge
        # and narrow channel have a real return rather than coplanar lines.
        def furrow(a,b,col,r):
            u=np.linspace(0,1,8);path=blend(np.array(a),np.array(b),u[:,None])
            path[:,1]+=.012*np.sin(u*18.72+rng.random()*4.11)
            m.path(name+' · 棱脊',art(path[:,0],path[:,1],.006),
                    [.004*width,r*width,.009*width],col,bone,n=5)
        if not stone:
            furrow([.24,.035],[.925,.016],'rim',.035)
            furrow([.35,.117],[.87,.085],'seam',.018)
        elif seed%3!=1:
            u=rng.uniform(-.42,.51)
            furrow([.87,u],[.62,u+.21],'seam',.018)
            furrow([.62,u+.21],[.4,u+.13],'seam',.016)

def mantle(m):
    a=m.name=='A'
    # A long central saddle loads the axial spine. Below, flaring courses of
    # split rock overlap each other, with the flank visible between limbs.
    if a:
        stations=[-14.25,-11.38,-7.86,-4.17,-.33,3.86,7.53,10.85]
        for row in range(3):
            for side in [-1,1]:
                if row==0 and side==-1:continue
                for j,center in enumerate(stations):
                    if row==2 and j>=7:continue
                    even=j%2==0
                    ax=center+(row%2)*.78
                    scale=np.interp(ax,[-15,-12,-7,4,9,12],[.75,.89,1.012,1.,.96,.74])
                    span=np.interp(ax,[-15,-11,-6,4,8,12],[1.96,2.45,2.61,2.56,2.18,1.96])
                    def place(t,u,h):
                        if row==0:
                            d=ax+(t-.5)*(-4.09);p=u*.713
                        else:
                            d=ax+u*span-.84*t-.22*t*t
                            p=side*((.288 if row==1 else .813)+t*(.923 if row==1 else .82)+.034*np.cos(u*3.2+center))
                        w=np.clip(1.-(abs(d)/19.6)**3.58,.24,1.)**.55
                        # The upper lip sits well above the course below it.
                        rt=(.99*w+.01)*(7.65 if row==2 else 7.94)
                        q=9.18+(.98*w+.02)*6.24*np.cos(p)-.0122*np.minimum(d+6.,0.)**2
                        rr=rt*np.sin(p)
                        n=unit(np.stack((d*.014,np.sin(p),np.cos(p)*1.07),-1))
                        return np.stack((d,rr,q),-1)+n*(h+(t-.32)*(.46 if row else .09)+(-.02 if row==1 else -.087))[...,None]
                    if row and j==0:scale*=.76
                    tile(m,'07 肩背 / 叠岩·'+str(3-row),place,'plate' if (j+row)%3 else 'scale','body',seed=71*side+5*j+row,
                         stone=True,width=(.83 if row==0 else 1.08)*scale)
        # Neck shield covers the forehead base, with the ears free below it.
        for k in range(4):
            for side in [-1,1]:
                def neck(t,u,h):
                    d=10.2+k*1.41+t*3.04
                    phi=side*(.403+u*.447)
                    y0=3.78*np.sin(phi)*(1.0-.05*k)
                    z0=10.66+3.41*np.cos(phi)-.245*t-.094*k
                    n=unit(np.stack((t*.35,np.sin(phi),np.cos(phi)),-1))
                    return np.stack((d,y0,z0),-1)+n*h[...,None]
                tile(m,'07 颈甲 / 楔石',neck,'plate','head' if k>1 else 'body',seed=k*7+side,stone=True,width=.84)
    else:
        for row in range(4):
            for side in (-1.,1.):
                for j in range(9):
                    center=6.38-j*1.47+(.42 if row%2==0 else -.21)
                    length=3.49-.46*np.cos(row+.74*j)
                    phi=.318+row*.461
                    def reef(t,u,h):
                        d=center+1.74-length*t
                        p=side*(phi+u*(.49 if row==0 else .41)+t*.061)
                        widen=3.16+.73*np.exp(-((d-3.66)/2.68)**2)+.26*np.exp(-((d+4.5)/2.18)**2)
                        taper=np.clip(1.-(abs(d)/11.06)**4,.25,1.)**.42
                        roll=3.31+.44*np.exp(-((d-3.55)/2.16)**2)-.3*np.exp(-((d+1.21)/2.)**2)
                        z0=6.37+roll*taper*np.cos(p)
                        y0=widen*taper*np.sin(p)
                        n=unit(np.stack((-.16*t,np.sin(p),np.cos(p)),-1))
                        # Neck ridge and lateral shoulders throw off a broken
                        # grazing highlight; the flexible flanks keep gaps.
                        return np.stack((d,y0,z0),-1)+n*(h+.43*t*t+.23*(1.-row/3.))[...,None]
                    tile(m,'07 肋部 / 逆刃·'+str(row+1),reef,'plate' if (row+2*j)%3==0 else 'scale','body',
                      seed=55*j+int(side)*11+row,stone=False,width=(.776 if row<2 else .68)*(1.-.023*j),grooves=row<3)
        # Large unbroken scapular blades distinguish the shoulder from the elbow.
        for side in (-1.,1.):
            for j in range(3):
                start=P(6.45-j*.52,side*(2.54+j*.25),9.46-.89*j)
                def scap(t,u,h):
                    return start+np.stack((-3.75*t-.87*u,side*(2.08*t+.21*u),-.23*t+1.43*u),-1)+P(-.15,side*.94,.39)*h[...,None]
                tile(m,'07 护颈 / 肩刃',scap,'plate','body',seed=11*j+int(side),stone=False,width=.65)
def bracers(m):
    """A load bearing shoulder -> elbow -> wrist -> splayed toes.
    The centre and lateral directions follow the actual bent limb."""
    large=m.name=='A'
    for j in range(4):
        side=1 if not j%2 else -1
        g,k,h,f=stance(m.name,j);sign=1. if j<2 else -1.
        key='leg%d'%j
        nodes=np.vstack([g+z*.98,g,k,h,f+z*.26])[::-1]
        curve=PchipInterpolator(nodes[:,2],nodes[:,:2],extrapolate=True)
        # Measure a cylindrical envelope on the *actual* bent limb: z and
        # radial angle. This keeps the wrist armour outside the muscle across
        # both staggered poses, not just on the side we sculpted first.
        vert=next(v for (title,_,bind),li in m.parts.items() if bind=='soft' for v,_ in li)
        vert=vert[(vert[:,2]<g[2]+1.18)&(vert[:,1]*side>.38)]
        rel=vert[:,:2]-curve(np.minimum(vert[:,2],g[2]+.92))
        def nominal(zz):
            if large:
                return np.interp(zz,[0.,1.,1.9,2.68,3.5,4.56,6.55,8.16,10.2,11.9],[2.63,2.54,2.32,2.13,2.13,2.27,2.486,2.72,2.88,2.61])
            return np.interp(zz,[0.,1.,1.61,2.33,3.42,4.78,5.75,6.57,7.51,8.92],[1.55,1.48,1.23,1.17,1.33,1.52,1.75,1.92,1.98,1.47])
        rr=np.linalg.norm(rel,axis=1)
        mask=(rr<nominal(vert[:,2])+.81)
        phi=np.arctan2(rel[mask,1]*side,rel[mask,0])
        field=np.zeros((160,144))
        np.maximum.at(field,((vert[mask,2]*12).astype(int),np.floor((phi+pi)/(2*pi)*144).astype(int)%144),rr[mask])
        field=maximum_filter(field,(4,5),mode=('nearest','wrap'))
        field=field[tuple(distance_transform_edt(field==0.,return_distances=False,return_indices=True))]
        field=gaussian_filter(field,(2.92,3.11),mode=('nearest','wrap'))
        def place(zz,angle,growth):
            # Width is based on the actual load-bearing section. The crest
            # follows the elbow; no unarticulated sleeve covers the ankle.
            if large:
                rad=np.interp(zz,[0.,1.,1.9,2.68,3.5,4.56,6.55,8.16,10.2,11.9],[2.63,2.43,2.15,1.96,1.96,2.22,2.486,2.72,2.88,2.61])
            else:
                rad=np.interp(zz,[0.,1.,1.61,2.33,3.42,4.78,5.75,6.57,7.51,8.92],[1.55,1.48,1.23,1.17,1.33,1.52,1.75,1.92,1.98,1.47])
            basis=curve(np.minimum(zz,g[2]+.95));c=np.cos(angle);d=np.sin(angle)*side
            from_mesh=map_coordinates(field,[zz*12,(angle+pi)/(2*pi)*144],order=1,mode='grid-wrap')
            rad=np.maximum(nominal(zz)-.09,np.minimum(from_mesh,nominal(zz)+.63))
            return np.stack([basis[...,0]+(rad+growth)*c,basis[...,1]+(rad+growth)*d,zz],-1)
        if large:
            # Broad shield-shaped plates, exposed elbow fold, then a separate wrist guard.
            for r,(zz,span) in enumerate([(11.53,3.16),(9.59,2.62),(4.91,1.07),(3.01,.98)]):
                for col in range(-1,4):
                    angle=col*.83+.13*r
                    if col in (2,):continue
                    def surface(t,u,h):
                        return place(zz-t*span+.21*np.sin(angle)-.11*np.sin(3.*u),angle+u*.56,h-.12+.35*t)
                    tile(m,'05 腿甲 / 承重盾·'+str(r),surface,'plate' if r%2==0 else 'scale',key,seed=r*4+col+11*j,stone=True,width=1.02 if r<2 else .54)
            for level in [3.23,3.42,3.55]:
                ang=np.linspace(0,2*pi,54);w=place(np.zeros(54)+level+.29*np.cos(ang)*sign,ang,.25)
                m.path('05 腕环 / 青铜带',w,.128 if level==3.42 else .061,'bronze',key,n=8,guide=z)
            for r in range(4):
                ang=np.linspace(-.88,3.44,35)
                w=place(5.07+.249*r+.143*np.sin(ang*3.23+r*.77),ang,.06)
                m.path('05 皮褶 / 肘窝',w,[.023,.094,.08,.012],'shade',key,n=7,guide=z)
        else:
            # The tapered leading shield changes angle over the wrist.
            for r,(zz,L) in enumerate([(8.09,2.44),(6.92,2.13),(5.71,1.72),(4.62,1.58),(3.68,1.42),(2.92,1.07)]):
                for col in range(-1,4):
                    angle=col*.85+.037*(r%2)
                    if col in (2,):continue
                    if col==-1 and r<2:continue
                    def blade(t,u,h):
                        return place(zz-t*L+.093*np.cos(u*2.),angle+.543*u+.11*t*sign,h-.05+t*.21)
                    tile(m,'05 腿甲 / 折刃·'+str(r),blade,'plate' if r%2==1 else 'scale',key,seed=r*7+j*5+col,
                          stone=False,width=max(.318,.68-.066*r),grooves=r<5)
            for r in range(2):
                for col in range(-1,3):
                    a=col*1.135
                    def shoe(t,u,h):
                        return place(2.18-.47*r-t*.83,a+u*.73,h-.13+.23*t)
                    tile(m,'06 足甲 / 楔鳞',shoe,'scale',key,seed=a*17+r,stone=False,width=.36,short=True,grooves=False)
            # Strong claws continue along the metacarpals.
            for toe in range(4):
                off=(toe-1.5)*.865
                for r in range(3):
                    q=f+P(.52+r*.445-.17*off*off,off*(.8+r*.125),1.56-r*.115-.167*off*off)
                    def knuckle(t,u,h):
                        return q+np.stack([.7*t,.464*u,-.362*t-.246*u**2],-1)+z*h[...,None]
                    tile(m,'06 足甲 / 指节',knuckle,'plate',key,seed=toe+9*r,stone=False,width=.37,short=True,grooves=False)
