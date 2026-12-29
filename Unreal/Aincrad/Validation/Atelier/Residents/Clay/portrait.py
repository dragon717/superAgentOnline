"""Individual cranial volumes, jaw planes and eyelid relief. No face texture.
Positions in mm about the midpoint of the old orbital centres."""
from surfaces import *
from scipy.ndimage import map_coordinates
import numba as nb
# crown breadth, jaw, pointed chin, crown, chin drop, eye spacing, horizontal and
# vertical aperture, lateral tilt, nose projection, lip width, arch, brow attitude.
SCULPT=[
 (1.079,.931,.88,127,80,33.3,1.17,1.54,1.6,15.8,.855,4.3, .8),
 (1.110,.975,.91,128,76,34.0,1.19,1.57,-.45,13.8,.930,5.4,-1.4),
 (1.033,.915,.84,130,85,32.6,1.15,1.43,2.3,16.7,.775,4.9,  .7),
 (1.067,.985,.85,128,86,34.5,1.13,1.32,2.65,16.1,.93, 2.2, 1.3),
 (1.028,1.012,.97,135,90,35.3,1.154,1.41,1.7,17.4,.932,2.55, 2.9),
 (1.061,.929,.82,136,84,34.2,1.20,1.49,-.9,15.0,1.013,4.7,  .3),
 (1.001,.947,.87,137,95,33.8,1.17,1.27,3.1,17.6,.835,2.1, 5.3),
 (1.023,.905,.85,136,91,33.2,1.209,1.31,2.0,17.3,.967,5.6, 2.8)]
DROP=[99.6,95.3,101.2,106.4,125.8,118.7,128.2,115.6]
MOUTH=[57.1,54.7,57.4,61.4,68.2,65.3,70.6,64.7]
MOUTHTO=[47.3,44.6,49.5,48.7,53.1,47.2,54.,51.3]
TIP=[28.3,28.4,28.8,30.1,35.7,33.8,36.3,33.7]
BASE=[29,29.7,28.3,30.5,31.3,30.4,30.9,29.8]
JAWNECK=[.766,.731,.735,.815,.809,.745,.787,.727]
def head_form(p,source):
    i=p.i
    breadth,jaw,taper,crown,chin,spacing,ex,ez,tilt,tip,lip,arch,att=SCULPT[i]
    dx,y,z=(source-p.center).T
    x=abs(dx);sign=np.sign(dx)
    base=BASE[i];male=i>=4
    # Respace the cranium in front of the neck. A shared deformation below
    # the ears keeps the original fitted clavicle seam perfectly coincident.
    lo=DROP[i];tongue=MOUTH[i];top=p.height-p.center[2]
    f=ramp(-lo-55,-lo+14,z)
    front=ramp(-76,-16,y)
    nape=ramp(-lo-99,-lo-39,z)*ramp(-lo+45,-lo-6,z)*ramp(108,55,x)
    neck=(JAWNECK[i]-1)*nape
    qx=x*(1.+neck);qy=y+neck*(y+(.885*p.center[1]))
    qz=z.copy()
    # The occiput and temples are independent from the cheek falloff.
    upper=ramp(-54,20,z)
    width=mix(1.,breadth,upper)+(.025 if not male else .005)*bell(z,-25,29)
    jawweight=ramp(-21,-lo*.77,z)*ramp(-lo-4,-lo+13,z)*ramp(-124,-38,y)
    angle=ramp(-47,-lo*.87,z)*ramp(-98,-16,y)
    width*=1.+.40*(jaw-1.)*jawweight+.32*(taper-1.)*angle
    width*=1.+[.073,.107,.042,.105,.087,.128,.072,.056][i]*bell(z,-.57*lo,.26*lo)*front
    width*=1.-.065*ramp(58,83,x)*ramp(15,-11,z)
    hx=x*width
    hy=y.copy()
    # A broader dome and a smaller ear, with its helix retained.
    hy+=ramp(-60,-151,y)*[1,-3,-3,2,6,4,7,1][i]
    hy+=4.1*bell(z,56,40)*ramp(-16,9,y)
    hy-=4.05*bell(z,17,21)*front*bell(x,12,36)
    hy+=1.2*bell(z,-25,36)*bell(x,36,27)*front
    hy+=.15*bell(z,-50,31)*bell(x,26,25)*front
    # Nose bridge and the turn under the tip use different fields. Bring the
    # alae in without drawing out the columella or erasing the nose base.
    section=ramp(24,8,x)*ramp(6,17,y)*ramp(14,-9,z)*ramp(-tongue+2,-tongue+16,z)
    bridge=bell(x,0,10.5)*bell(z,-10,20)*front
    tipfield=bell(z,-TIP[i],10.7)*bell(x,0,7.4)*front
    nasal=ramp(-tongue+3,-tongue+17,z)*ramp(16,0,z)*ramp(27,8,x)*front
    hx*=1.-(.35+(.06 if not male else .025))*nasal
    hy-=section*((.32 if male else .3)*np.maximum(0,y-19)+3.9*ramp(3,14,x))
    hy-=3.17*bridge
    hy+=tipfield*(tip-(17.8 if male else 16.8)+1.55)
    # Close, shallower lips. Keep the sculpted edge loops and Cupid's bow.
    mouth=bell(z,-tongue,14)*ramp(35,17,x)*front
    hx*=1.+(lip-1.)*mouth
    hy-=mouth*((y-(20.3 if male else 19.9))*.53+1.05)
    hy+=front*bell(z,-.84*lo,.205*lo)*bell(x,0,27)*[2.5,2.1,3.3,4.1,4.6,2.7,5.5,3.6][i]
    # Neck to chin, lip, nose, orbit and crown are keyed independently.
    tz=[-lo-40,-lo,-tongue-14,-tongue,-tongue+13,-TIP[i],-14,0,23,62,top,top+30]
    tc=-MOUTHTO[i]
    vz=[-chin-47,-chin,tc-7.8,tc,tc+8.4,tc*.566,-12.,0,26,73,crown,crown+32]
    hz=PchipInterpolator(tz,vz)(np.clip(z,tz[0],tz[-1]))
    hz=mix(z,hz,ramp(-lo-37,-lo+15,z))
    hz+=ramp(8,22,x)*mouth*[1.1,-.61,.84,.96,.36,.41,.45,1.11][i]
    # Eye patches move with the bony cavity. Each lid and its orbital plate
    # receive the same nonlinear mapping, including the lateral canthus.
    window=ramp(-43,-9,y)*ramp(2,13,x)*ramp(70,43,x)*ramp(53,10,abs(z+1))
    archzone=bell(x,base,21)*ramp(-42,3,y)
    hx=mix(hx,spacing+(x-base)*ex,window)
    openup=PchipInterpolator([-64.,-37.,-18.,-8.,-1.,7.,18.,40.,72.],
        [0.,-1.75,-4.65,-(ez-1.)*6.,.7,(ez-1.)*7.+1.0,4.,1.5,0.])
    hz+=window*(openup(np.clip(z,-64,72))+(tilt*.70-1.81)*(x-base)/16.+.42)
    hz+=front*ramp(5,37,x)*ramp(-lo*.25,-lo*.83,z)*ramp(-lo-12,-lo+8,z)*.9
    hy+=window*(1.6-.001*(x-base)**2)
    hy-=archzone*bell(z,19,10)*(1.9 if i in (1,2,5,7) else 1.18)
    # Preserve more tissue beneath rounder eyes and recess angular outer brows.
    hy+=bell(z,-13,13)*bell(x,base,25)*front*(1.0 if i in (1,5) else .34)
    # Restore the zygoma into the buccal and jaw planes. A continuous curve
    # beneath both eyes avoids a horizontal break at the lower lid.
    fz=np.clip(hz/chin,-1.,.52)
    line=PchipInterpolator([-1,-.86,-.65,-.55,-.43,-.29,-.14,0,.21,.36,.52],
                            [10,18.7,20.4,21.4,20.6,19.5,18.5,16.3,19.5,21.9,21.9])(fz)
    yform=line-(.0030+.0051*ramp(-.27,-.93,fz))*hx*hx-.00000072*hx**4
    support=ramp(72,52,x)*ramp(-46,10,y)*ramp(-1.,-.85,fz)*ramp(.02,-.23,fz)
    support*=1.-.89*bell(x,0,12)*bell(z,-TIP[i],17)
    support*=1.-.64*bell(x,0,18)*bell(z,-tongue,8)
    hy=mix(hy,yform,support*.76)
    hy-=.8*bell(x,0,16)*bell(z,-lo*.84,19)*front
    # Keep the jaw corner above the chin. Narrow the nape below it.
    hz+=ramp(-8,-74,y)*ramp(8,41,x)*bell(z,-.79*lo,.33*lo)*(6. if male else 4.)
    hx*=1.+ramp(8,32,x)*ramp(-63,3,y)*bell(z,-.74*lo,.232*lo)*[.112,.129,.081,.154,.156,.142,.085,.043][i]
    # Recess the outer alae and blend the sides of the nose into the cheek.
    ridge=ramp(0.,8.,x)*ramp(25,12,x)*ramp(-3,23,y)*bell(z,-TIP[i]-4,11)
    hy=mix(hy,19.65+.05*x,ridge*.86)
    hy-=1.1*bell(x,0,6.)*bell(z,-TIP[i]-10,6)*front
    hy+=bell(x,0,17)*bell(z,-tongue,7.4)*front*.5
    hy+=bell(x,0,13)*front*bell(z,-.87*lo,10)*1.4
    qx=mix(qx,hx,f);qy=mix(qy,hy,f);qz=mix(qz,hz,ramp(-lo-61,-lo+2,z))
    # Lower the eye line, grow the crown, preserve the original standing height.
    offset=crown-top
    qz-=offset*ramp(-275,-lo-3,z)
    # Slight rearward placement restrains the forward lean of the study heads.
    qy-=(5.0 if not male else 8.)*ramp(-234,-lo+23,z)
    neck2=ramp(-lo+67,-lo+5,z)*ramp(-lo-116,-lo-32,z)*ramp(-9,-67,y)*ramp(85,57,x)
    qx*=1.-(.218 if male else .18)*neck2
    qy-=neck2*(qy+.85*p.center[1])*.13
    # Distinct mandibular lines and planes under the chin, viewed in profile.
    path=ramp(-lo-15,-lo+16,z)*ramp(-.28*lo,-.81*lo,z)
    qz+=ramp(13,-66,y)*path*[6,5,7,6,8,6,9,8][i]
    qy+=bell(x,0,24)*bell(z,-.9*lo,18)*front*[1.6,.2,2.3,2.1,2.5,1.,4.,1.8][i]
    qy+=bell(z,-TIP[i],17)*bell(x,0,6.2)*front*[.1,.1,-.7,1.02,.7,-.5,.37,-.9][i]
    qx*=1.+bell(z,-lo*.50,33)*bell(x,54,21)*[.006,-.020,-.053,.015,.027,.018,-.028,-.022][i]
    # Broaden the arc between the angle of the jaw and the chin without
    # flattening the cheekbone. Keep the nape below the ear insertion.
    hinge=ramp(-113,-52,y)*ramp(20,-6,y)*bell(z,-lo*.695,lo*.25)
    qx+=ramp(2.,36.,x)*hinge*[4.4,3.6,4.8,5.45,5.65,4.35,5.58,4.45][i]
    qx*=1.+ramp(-72,-18,y)*bell(z,-lo*.805,lo*.20)*[.068,.047,.128,.065,.104,.081,.078,.119][i]
    qz-=ramp(-3,-65,y)*bell(z,-lo*.67,lo*.292)*[5.,5.,4.,5.5,7.,6.,6.,6.][i]
    qz-=ramp(-74,-155,y)*bell(z,-lo*.785,lo*.395)*(12. if male else 9.)
    qy+=ramp(10,24,y)*bell(x,0,18)*(
        1.45*bell(z,-tongue+6.,5.1)+1.1*bell(z,-tongue-7.2,4.3)-1.15*bell(z,-tongue-14,4.6))
    # Resting palpebral folds and cheeks follow the approved portraits.
    # Feather a curved inner corner into the nasal root; never stretch an iris by itself.
    inner=bell(x,15,8.)*bell(z,-2.,7.8)*front
    qx+=inner*[.7,.88,.95,.52,.61,.35,.77,.19][i]
    qz+=inner*.65
    qz-=bell(z,6,7.1)*bell(x,base,23)*front*[.42,.73,.78,.41,.63,.29,.73,.69][i]
    qy+=bell(z,-16.,20.)*bell(x,42,24)*front*[.85,1.13,.37,1.04,.7,1.38,.4,.78][i]
    qy-=bell(z,1.,18.)*bell(x,0.,14.)*front*[.61,.85,.52,.24,.49,.65,.15,.55][i]
    # Slightly larger visible iris arc on neutral gaze, less taper at the inner corner.
    qz+=window*bell(x,14,7.3)*[1.65,1.,1.2,1.2,.73,1.1,.79,.9][i]
    return np.stack((sign*qx,qy,qz),axis=1)+p.center
@nb.njit(cache=True)
def surface_depth(q,t,scale,radius,below,above):
    width=2*radius*scale+1;height=(above+below)*scale+1
    image=np.full((height,width),-300.,dtype=np.float64)
    for j in range(t.shape[0]):
        a,b,c=q[t[j,0]],q[t[j,1]],q[t[j,2]]
        if max(a[1],b[1],c[1])< -79.:continue
        x1=(a[0]+radius)*scale;z1=(a[2]+below)*scale
        x2=(b[0]+radius)*scale;z2=(b[2]+below)*scale
        x3=(c[0]+radius)*scale;z3=(c[2]+below)*scale
        lo=max(0,int(np.ceil(min(x1,x2,x3))))
        hi=min(width-1,int(np.floor(max(x1,x2,x3))))
        bot=max(0,int(np.ceil(min(z1,z2,z3))))
        top=min(height-1,int(np.floor(max(z1,z2,z3))))
        det=(x2-x1)*(z3-z1)-(z2-z1)*(x3-x1)
        if abs(det)<1.e-10:continue
        for k in range(bot,top+1):
            for l in range(lo,hi+1):
                w=((l-x1)*(z3-z1)-(k-z1)*(x3-x1))/det
                v=((k-z1)*(x2-x1)-(l-x1)*(z2-z1))/det
                if w>=-1.e-6 and v>=-1.e-6 and w+v<=1.000001:
                    image[k,l]=max(image[k,l],a[1]+w*(b[1]-a[1])+v*(c[1]-a[1]))
    return image
def location(p):
    crown=SCULPT[p.i][3]
    return np.r_[p.center[0],p.center[1]-(5 if p.i<4 else 8),p.height-crown]
def eyes(m,p,h,tri):
    i=p.i
    center=location(p)
    breadth,jaw,taper,crown,chin,spacing,ex,ez,tilt,tip,lip,arch,att=SCULPT[i]
    density=6
    skin=surface_depth(h-center,tri,density,82,41,50)
    def depth(x,z):
        return map_coordinates(skin,[(z+41)*density,(x+82)*density],order=1,mode='nearest')
    for side in (-1,1):
        # The sphere is sampled from the resident's own original globe.
        # Subdivide before adding a shallow sculpted limbus and inset pupil.
        slot=3 if side<0 else 4
        v,t,_=clean(p.head.v,p.head.f[p.head.slot==slot])
        origin=(v.min(0)+v.max(0))*.5
        for k in range(2):
            a=t.ravel();b=t[:,[1,2,0]].ravel()
            edge,rev=np.unique(np.minimum(a,b)*len(v)+np.maximum(a,b),return_inverse=True)
            midpoint=(v[edge//len(v)]+v[edge%len(v)])*.5
            ids=(len(v)+rev).reshape(-1,3)
            t=np.r_[np.stack((t,ids,ids[:,[2,0,1]]),2).reshape(-1,3),ids]
            v=np.vstack((v,midpoint))
        q=head_form(p,v)-center
        # The iris is volume on the globe. It is visible even under one untextured clay.
        rr=[10.15,11.1,9.7,9.3,9.05,10.24,8.75,9.3][i]
        iris=spacing-1.15
        r=np.hypot((q[:,0]-side*iris)*1.045,q[:,2]+(1.07 if i<4 else 2.15))
        mod= .26*bell(r,rr-1.1,.59)-.84*bell(r,rr,.63)-1.55*ramp(5.2,3.75,r)-.35*bell(r,4.4,.5)
        # The corneal edge must stay behind the lower lid. Locally taper the
        # globe under the skin, while retaining the full closed corneal surface.
        inset=ramp(-4.8,-13.0,q[:,2])*ramp(0.,9.,q[:,1])
        q[:,1]+=mod*ramp(5.,9.,q[:,1])-inset*[1.9,3.4,1.9,1.6,1.86,3.1,1.65,1.88][i]
        q=smooth(q,t,2,.28)
        m.add('Head.Globe'+('L' if side<0 else 'R'),q+center,t)
        orb=surface_depth(q,t,density,82,41,50)
        visible=(orb>skin+.015)&(orb>0.3)
        for top in [True,False]:
            x=[];z=[]
            for k in range(int((spacing-25)*density),int((spacing+26)*density)):
                match=np.where(visible[:,82*density+k*side])[0]
                if len(match)<3:continue
                x.append(k*side/density);z.append((match[-1] if top else match[0])/density-41)
            if len(x)<25:raise RuntimeError((i,side,'eye hidden'))
            # Extract the longest continuous eyelid branch.
            j=np.argmax(np.abs(np.diff(z)))
            if abs(z[j]-z[j+1])>4:
                if j>len(z)/2:x,z=x[:j+1],z[:j+1]
                else:x,z=x[j+1:],z[j+1:]
            x=np.array(x);z=gaussian_filter1d(z,2.0)
            samples=np.linspace(0,1,len(x))
            shift=(.25 if top else -.12)
            y=map_coordinates(orb,[(z+41)*density,(x+82)*density],order=1)
            y=np.maximum(y,depth(x,z+shift))
            y=gaussian_filter1d(np.maximum(y,1.3),2.5)
            arc=np.column_stack((x,y+.05,z+shift))
            if top:
                tails=([2.08,2.2,2.,1.88,1.6,1.69,1.54,1.78][i])*np.sin(PI*samples)**.45*(.55+samples*.77)+.10
                tube(m,'Head.Lid',arc+center+Y*.24,tails,tails*.84,pole=Y,cols=12)
                for j in range(2 if i<4 else 1):
                    at=arc[round(len(arc)*(.905-.061*j))]
                    tube(m,'Head.Lid',np.array([at,at+[side*2,1.3,.86],at+[side*(3.9-j*.7),1.9,2.4-j*.7]])+center,
                         [.55,.46,.045],[.52,.34,.05],pole=Y,steps=9,cols=8)
            else:
                tw=np.sin(PI*samples)**.7*(.29+.31*samples**2)+.06
                tube(m,'Head.Lid',arc+center+Y*.065,tw,tw*.66,pole=Y,cols=9)
        u=np.linspace(0,1,63)
        eyebrow_height=[17.4,18.8,17.1,16.8,16.0,18.2,14.2,17.9][i]
        x=(spacing+np.interp(u,[0,1],[-19,23]))*side
        z=eyebrow_height + arch*np.sin(PI*(u**1.19)) + att*(u-.35)*1.2 - u**4*1.6
        y=gaussian_filter1d(depth(x,z),1.)
        half=[1.78,1.82,1.49,2.1,2.72,2.03,2.38,1.73][i]
        t=(np.sin(PI*u)**.45*(1.29-.78*u)+.045)*half
        tube(m,'Head.Brow',center+np.column_stack((x,y+.16,z)),t,.73*t,pole=Y,cols=12)
def face_mesh(p):
    v=head_form(p,p.head.v)
    d=p.head.v-p.center
    x=np.abs(d[:,0]);z=d[:,2];y=d[:,1]
    # Relax the cheek planes and small alar details into an animation sculpt,
    # preserving the eye margins, the mouth seam, ears and shoulder interface.
    mask=ramp(-92,-13,y)*ramp(72,52,x)*ramp(83,42,z)*ramp(-DROP[p.i]-5,-DROP[p.i]+16,z)
    orbit=ramp(20,7,abs(z))*ramp(1,13,x)*ramp(60,42,x)
    lip=ramp(17,3,abs(z+MOUTH[p.i]))*ramp(34,17,x)
    nose=ramp(18,4,x)*ramp(24,6,abs(z+TIP[p.i]))
    factor=mask*(1-np.maximum.reduce([orbit,lip,.72*nose]))
    tri=p.head.f[p.head.slot==0]
    v=smooth(v,tri,21,.43,factor[:,None])
    # Relax in local geodesic neighbourhoods for the high-density nose region.
    def relax(q,width,mask,magnitude):
        group=np.intersect1d(np.flatnonzero(mask>.001),np.unique(tri))
        pts=q[np.unique(tri)];tree=cKDTree(pts)
        ids=tree.query(q[group],k=128)[1]
        delta=pts[ids]-q[group,None]
        wt=np.exp(-np.sum(delta*delta,axis=2)/width**2)
        q[group]+=np.sum(delta*wt[...,None],axis=1)*((magnitude*mask[group])/np.maximum(1.e-10,wt.sum(axis=1)))[:,None]
    nasal=ramp(19,8,x)*bell(z,-TIP[p.i]-4,11)*ramp(15,24,y)*ramp(1.,6.,x)
    v=smooth(v,tri,26,.47,nasal[:,None])
    cheek=ramp(76,53,x)*ramp(5,28,x)*ramp(7,-19,z)*ramp(-DROP[p.i],-DROP[p.i]+20,z)*ramp(-57,-20,y)
    cheek*=1.-ramp(28,13,x)*bell(z,-MOUTH[p.i],10)
    v=smooth(v,tri,29,.48,cheek[:,None])
    relax(v,3.3,nasal,.81)
    # Smooth broad planes with distance-weighted local tangent planes. The native
    # topology is much denser around the nose, eyelid folds and mouth corners.
    indices=np.unique(tri)
    wide=(ramp(9,22,x)*ramp(84,59,x)*ramp(-77,-26,y)*ramp(1,-18,z)
        *ramp(-DROP[p.i]-4,-DROP[p.i]+12,z)*(1-ramp(32,15,x)*bell(z,-MOUTH[p.i],13)))
    ids=np.intersect1d(np.flatnonzero(wide>.01),indices)
    for _ in range(3):
        tree=cKDTree(v[indices]);a=v[ids]
        dist,j=tree.query(a,k=144)
        j=indices[j];n=vnorm(v,tri)
        delta=v[j]-a[:,None]
        weights=np.exp(-(dist/8.)**2)*np.clip((n[j]*n[ids,None]).sum(-1),0.,1.)**2
        # Approximate the signed displacement along the local normal only.
        step=((delta*n[ids,None]).sum(-1)*weights).sum(1)/np.maximum(weights.sum(1),1e-8)
        v[ids]+=n[ids]*(wide[ids]*step*.88)[:,None]
    # Fair the neck insertions and the infraorbital plane on the connected
    # surface. The tip of each ear, eye rim and midline profile stay fixed.
    nape=ramp(-46,-116,y)*ramp(5,-58,z)*ramp(-187,-119,z)*(1-ramp(53,71,x)*ramp(-67,-35,z))
    smooth_cheek=ramp(13,32,x)*ramp(70,51,x)*ramp(-47,-7,y)*ramp(-6,-21,z)*ramp(-.94*DROP[p.i],-.62*DROP[p.i],z)
    v=smooth(v,tri,42,.48,np.maximum(nape*.81,smooth_cheek*.77)[:,None])
    # Maintain the lid margin without leaving a furrow into the zygoma.
    q=v-location(p);r=abs(q[:,0])
    key=ramp(19.,35.,r)*ramp(69.,50.,r)*ramp(-19.,5.,q[:,1])*ramp(-7.,-16.,q[:,2])*ramp(-44.,-29.,q[:,2])
    target=18.6-.0019*(q[:,2]+28.)**2-.0029*r**2-.00000085*r**4
    v[:,1]+=(target-q[:,1])*key*.77
    v=smooth(v,tri,9,.37,key[:,None])
    # Ease the angular transition below the temporal ridge.
    plane=bell(z,-DROP[p.i]*.58,DROP[p.i]*.30)*ramp(21,45,x)*ramp(-109,-55,y)*ramp(-4,-18,z)
    v=smooth(v,tri,18,.39,plane[:,None])
    # Bring opposing inner lip rows into contact using their own sagittal crease.
    c=location(p)
    region=surface_depth(v-c,tri,12,32,74,1)
    mid=round((74-MOUTHTO[p.i])*12)
    local=region[mid-37:mid+39]
    invalid=local<5.
    xa=np.arange(local.shape[1])/12.-32
    if invalid.any():
        a=np.argmax(invalid,axis=0);b=len(local)-1-np.argmax(invalid[::-1],axis=0)
        gap=np.where(invalid.any(0),(b-a+1)/12,0.)
        band=(a+b)*.5
        slit=(mid-37+band)/12.-74
        use=gap>0
        target=np.interp(v[:,0]-c[0],xa[use],gaussian_filter1d(slit[use],3.))
        thickness=np.interp(v[:,0]-c[0],xa,gaussian_filter1d(gap,5.))
        height=v[:,2]-c[2]-target
        lipmask=ramp(31,16,x)*ramp(6,17,y)*ramp(5.7,1.,abs(height))
        v[:,2]-=lipmask*np.tanh(height/.14)*np.minimum(np.abs(height)*.97,thickness*.63+.088)
    # Only read displacements solved from this exact vertex array.
    import hashlib
    path=W/'Build'/'Skin'/p.code
    signature=hashlib.sha256(v.tobytes()+tri.tobytes()).hexdigest()
    if os.getenv('PREPARE_SKIN')=='1':
        path.parent.mkdir(parents=True,exist_ok=True)
        np.savez(path.with_suffix('.npz'),v=v,f=tri,o=location(p),input_hash=signature)
    elif path.with_suffix('.delta.npz').exists():
        fit=np.load(path.with_suffix('.delta.npz'))
        if str(fit['input_hash'])!=signature:raise ValueError('Recompute contacts for '+p.code)
        v[fit['ids']]+=fit['delta']
    return v,tri
