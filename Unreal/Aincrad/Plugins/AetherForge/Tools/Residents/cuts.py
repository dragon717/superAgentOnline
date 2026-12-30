"""Dimensions, dyes and drapes fitted to the same AF mannequin.
All offsets in anatomical space. No image data enters a mesh or a shader.
"""
from dataclasses import dataclass
import numpy as np
from runtime import PI,bell,ramp,unit,rgb,X,Y,Z,norm,vnorm
from surfaces import shell,path_ring,ellipsoid,tube,torus,rounded_box
from atelier import polar

@dataclass(frozen=True)
class Cut:
    roll:float             # fraction of the distance from elbow to wrist
    hem:float              # length from belt to tunic hem, mm
    boot:float             # height of the top cuff
    trouser:float          # additional ease around the thigh
    sleeve:str
    breeches:str
    boot_dye:str
    body:str
    binding:str
    wearing:float
    design:float
    armscye:float
    allowance:float
    cap_ease:float
    facing:float
    opening:float

def read_patterns():
    """Read the same literal cuts as the animated game, in millimetres."""
    from cards import SOURCE
    import json,re
    result={}
    source=SOURCE.with_name('ResidentWear.inl')
    for raw in source.read_text(encoding='utf-8').splitlines():
        line=raw.strip()
        if not line or line.startswith('//'):continue
        if not line.startswith('AF_CUT(') or not line.endswith(')'):raise ValueError(line)
        name,*fields=json.loads('['+line[7:-1]+']')
        cut=Cut(*fields)
        if (name in result or not 0<=cut.roll<=1 or not 0<cut.hem<1600 or
                not 80<cut.boot<750 or not 0<=cut.trouser<80 or
                not (cut.wearing>=0 and cut.design>=0 and 100<cut.armscye<320 and cut.allowance>0 and
                     0<=cut.cap_ease<50 and cut.facing>0 and cut.opening>0) or
                any(not re.fullmatch('[0-9a-f]{6}',c) for c in fields[4:9])):
            raise ValueError(line)
        result[name]=cut
    return result

PATTERN=read_patterns()

def native_cut(shape,src,q,material):
    """Recut whole native panels. The courier's angular UVs and satchel
    stay on the exact source indices used to simulate her coat."""
    b=shape.b;design=shape.c.pattern;k=PATTERN[design]
    p=src['p'];x,y,z=p.T
    a=np.abs(x)
    # One eased last for welt, vamp and sole. A bare foot has an independent
    # toe splay. Enclose it between the insole and the upper on both sides.
    shoe=np.isin(material,[32,34,35,36,37,42,44])&(z<410)
    if shoe.any():
        s=np.sign(x[shoe]);center=b.ankle+.09*y[shoe]
        xx,yy,zz=q[shoe].T
        m=material[shoe];h=z[shoe]
        broad=ramp(99.,31.,h)*(.21+.16*bell(y[shoe],49.,78.))
        outsole=(m==44)|(m==37)
        bulge=np.where(outsole,.045,0.)
        xx=s*(center+(s*xx-center)*(1.+broad+bulge))
        yy+=ramp(91.,24.,h)*(yy-70.)*.022
        # The lower lining meets the sole even under the curved arch.
        zz=np.where(outsole,np.maximum(-1.15,zz*1.26-4.2),zz)
        zz-=np.where((m==35)&(h<39),ramp(37.,7.,h)*5.,0.)
        high=np.maximum(zz-94.,0.)/155.
        t=np.clip(high,0.,1.)
        ankle=(b.ankle+(b.knee-b.ankle)*t*.57)
        ease=1.+.052*t+.03*bell(zz,137.,42.)+.193*ramp(260.,406.,k.boot)*bell(zz,181.,72.)
        xx=s*(ankle+(s*xx-ankle)*ease)
        yy=-6.+(yy+6.)*ease
        zz+=high*(k.boot-249.)
        q[shoe]=np.column_stack([xx,yy,zz])
    trouser=material==41
    if np.any(trouser):
        sx=np.sign(x[trouser]);vx,vy,vz=q[trouser].T
        axis=np.interp(vz,[0,b.kneeHeight,b.pelvisHeight],[b.ankle,b.knee,b.thigh])
        dx=vx*sx-axis;dy=vy-np.interp(vz,[0,b.kneeHeight,b.pelvisHeight],[-4.,4.,14.])
        r=np.hypot(dx,dy);u=np.arctan2(dy,dx)
        extent=b.pelvisHeight-b.kneeHeight
        elbow=(vz-b.kneeHeight)/extent
        leg=ramp(k.boot-19.,k.boot+39.,vz)*ramp(.93,.52,elbow)
        ankle=bell(vz,k.boot+21.,52.)
        folds=(np.sin(vz*.117+1.6*np.cos(3*u)+sx*.61)+.57*np.sin(vz*.075-u*2.+sx))*(1.65+2.8*bell(vz,b.kneeHeight,76.))
        extra=(k.trouser*(.63+ankle*.52)+folds+2.05*np.cos(8*u+.012*vz))*leg
        add=np.maximum(-1.35,extra)/np.maximum(1.,r)
        # The medial wall keeps room for the opposite leg and gusset.
        q[trouser,0]=sx*(axis+dx+np.maximum(-.52*np.abs(vx),dx*add))
        q[trouser,1]=vy+add*dy
        tuck=ramp(k.boot+11.,k.boot-57.,vz)
        q[trouser,0]-=sx*dx*.167*tuck
        q[trouser,1]-=dy*.19*tuck
    sleeve=(material==31)&(a>154)&(z>1194.)
    if design=='postCape':
        sleeve|=np.isin(material,[32,34,35,36,37,42])&(a>=293)&(z>1194)
    if k.roll<1.:
        xx,yy,zz=q[sleeve].T
        start=b.shoulders*.5+23.
        target=b.elbow+k.roll*(b.wrist-b.elbow)
        u=np.clip((np.abs(xx)-start)/(b.wrist-start),0.,1.02)
        # Keep the unrolled sleeve full at the elbow.
        v=u-.225*np.sin(PI*u)
        xx=np.sign(xx)*(abs(xx)+(target-b.wrist)*v)
        theta=np.arctan2(zz-b.armZ,yy+16.)
        gain=1.+ramp(.2,.68,u)*(.105+.048*np.sin(theta*6+8.*u)+.043*np.cos(theta*4-23.*u))
        # After foreshortening the shoulder seam still sits on the upper
        # arm. Preserve the actual biceps allowance at its new station.
        radius=np.maximum(np.hypot(yy+16.,zz-b.armZ),1.)
        clearance=(.53*max(b.upperArm)+13.)+(3.1*np.sin(7.2*theta+u*4.1)+.9*np.sin(19.*u))
        floor=1.+ramp(158.,193.,abs(xx))*(clearance/radius-1.)
        gain+=np.maximum(0.,floor-gain)*ramp(177.,213.,abs(xx))
        if design!='postCape':
            cap=.5*b.forearm[0]+14.
            gather=ramp(.62,.825,u)
            gain+=gather*(cap/radius-gain)
        q[sleeve]=np.column_stack([xx,(yy+16.)*gain-16.,b.armZ+(zz-b.armZ)*gain])
    elif design in ('brocade','botanical'):
        xx,yy,zz=q[sleeve].T
        t=np.clip((abs(xx)-b.shoulders*.5-33.)/(b.wrist-b.shoulders*.5-33.),0.,1.)
        if design=='brocade':
            puff=ramp(.02,.44,t)*ramp(1.,.8,t)
            angle=np.arctan2(zz-b.armZ,yy+16.)
            flare=(.29+.153*np.sin(6.*angle+t*3.1)+.05*np.cos(13.*angle-t*5.))*puff
            q[sleeve,1]=-16.+(yy+16.)*(1.+flare)
            q[sleeve,2]=b.armZ+(zz-b.armZ)*(1.+flare+.35*puff)-25*puff
    if design=='postCape':
        skirt=np.isin(material,[33,47,48,49])
        belt=float(shape.height(1014.))
        below=np.maximum(0,belt-q[skirt,2])
        q[skirt,2]+=.64*below
        # Preserve the dorsal allowance when moving the former knee seam
        # to the widest point of the pelvis. Keep the satchel face clear.
        rear=ramp(14.,-87.,q[skirt,1])
        q[skirt,1]+=(rear*-.126-.064*(1.-rear))*ramp(16.,239.,below)*abs(q[skirt,1])
        q[skirt,0]*=1.-.034*ramp(33.,381.,below)
        seat_bag(src,q,material,skirt)
        cape=np.isin(material,[46,50,51])
        below=np.maximum(0.,b.armZ-q[cape,2])
        progress=np.clip(below/648.,0.,1.)
        latitude=np.minimum(1.,np.abs(q[cape,0])/207.)
        q[cape,2]+=.683*below+58.*latitude**2*progress**2
        depth=q[cape,1].copy()
        centre=-116.-61.*np.sin(progress*1.53)+75.*latitude**2+6.*np.sin(q[cape,0]*.053+progress*.93)
        # Offset both faces of the cape together, retaining its wall
        # thickness rather than collapsing the two sides of a folded shell.
        q[cape,1]=.28*depth+.72*centre
        q[cape,1]-=13.*ramp(.41,1.,progress)
        q[cape,1]-=16.*ramp(40.,260.,below)
        q[cape,0]*=1.-.083*ramp(45.,403.,below)
        # Narrow the front edge of the postal tabard into a single point.
        q[skirt,2]+=10.*np.cos(q[skirt,0]*.036)*ramp(140.,408.,np.maximum(0.,belt-q[skirt,2])*2.5)
    return q

def fit_shell(shape,src,q,m,mannequin):
    # A sleeve shortened at the elbow or an ankle boot extended to the calf
    # now covers a different section of the body. Measure the naked support in
    # a cylindrical chart, not the circumference at the former seam.
    from scipy.spatial import cKDTree
    b=shape.b
    under=mannequin['p'].astype(float)*1000.
    high=PATTERN[shape.c.pattern].boot
    def chart(v,leg):
        x,y,z=v.T
        if leg:
            station=z;u=abs(x)-np.interp(z,[0.,b.kneeHeight],[b.ankle,b.knee])
            v=y-np.interp(z,[0.,b.kneeHeight],[-5.,1.])
            radial=np.column_stack([u*np.sign(x),v,z*0])
        else:
            station=abs(x);u=y+16.;v=z-b.armZ
            radial=np.column_stack([x*0,u,v])
        theta=np.arctan2(u,v)
        return np.column_stack([station,47.*np.sin(theta),47.*np.cos(theta)]),np.hypot(u,v),unit(radial)
    for leg in (True,False):
        x,y,z=under.T
        if leg:
            base=(z>61.)&(z<high+82.)
            chosen=np.isin(m,[32,34,35,36,37,42,44])&(src['p'][:,2]<401.)&(q[:,2]>90.)
        else:
            inside=np.abs(x)>b.shoulders*.5+8.
            base=inside&(abs(z-b.armZ)<108.)
            chosen=(m==31)&(abs(q[:,0])>b.shoulders*.5+3.)&(abs(q[:,2]-b.armZ)<110.)
        if not chosen.any():continue
        ref,rad,_=chart(under[base],leg)
        measured,r,n=chart(q[chosen],leg)
        near=cKDTree(ref).query(measured,k=10)[1]
        support=np.max(rad[near],axis=1)
        if leg:
            clearance=np.where(m[chosen]==34,5.,np.where(m[chosen]==35,7.2,9.2))
            gain=ramp(95.,180.,measured[:,0])
        else:
            clearance=np.full(len(r),7.3)
            gain=ramp(b.shoulders*.5+3.,b.shoulders*.5+39.,measured[:,0])
            gain*=ramp(99.,74.,np.abs(q[chosen,2]-b.armZ))
        desired=clearance+support
        delta=np.logaddexp(0.,(desired-r)*.65)/.65
        q[chosen]+=n*(np.minimum(17.,delta)*gain)[:,None]

def seat_bag(src,q,m,skirt):
    """Remount the full satchel on the recut coat's actual support plane."""
    from meshes import bag_frame
    projection,pack=bag_frame({'p':q},m,with_range=True)
    normal,right,up,low,high=projection.reshape(5,3)
    outer=q[skirt]*.001
    local=outer@np.stack([right,normal,up],axis=1)
    covered=(local[:,0]>low[0]-.009)&(local[:,0]<high[0]+.009)
    covered&=(local[:,2]>low[2]-.009)&(local[:,2]<high[2]+.009)
    if not covered.any():raise ValueError('Unseated bag')
    delta=float(np.max(local[covered,1])-low[1]+.010)
    if abs(delta)>.066:raise ValueError('Check shoulder strap length')
    # The original bag tilt and height are retained. The strap acquires
    # the same translation only near the last fastening.
    shift=normal*np.array([1.,1.,0.])
    shift*=delta*1000./np.dot(shift,normal)
    q[pack]+=shift
    strap=((m==35)|(m==37))&(np.arange(len(m))<pack.start)&(src['p'][:,2]>911.)
    amount=ramp(1114.,953.,q[strap,2])*ramp(52.,123.,q[strap,0])*ramp(32.,125.,q[strap,1])
    q[strap]+=shift*amount[:,None]

def dye(shape,src,q,m,colors):
    k=PATTERN[shape.c.pattern]
    x,y,z=src['p'].T
    u,v,h=q.T
    lower=z<420.
    colors[m==31]=rgb(k.sleeve)
    if shape.c.pattern=='postCape':
        colors[np.isin(m,[34,35,36,37,42])&(abs(x)>290.)&(z>1180.)]=rgb('d9bea2')
    colors[m==41]=rgb(k.breeches)
    dark=rgb(k.boot_dye)
    colors[(m==35)&lower]=dark
    colors[(m==34)&lower]=dark*1.16
    colors[(m==32)&lower]=dark*.82
    colors[(m==37)&lower]=dark*1.26
    colors[(m==44)&lower]=dark*.62
    colors[(m==42)&lower]=rgb(k.binding)*.75
    ink=rgb(k.body)
    if shape.c.pattern=='postCape':
        upper=(m==32)&(z>=420.)&(abs(x)<252)
        colors[upper]=ink
        colors[np.isin(m,[33,47,49])]=ink*.95
        colors[np.isin(m,[8,46])]=rgb('8e342f')
        colors[np.isin(m,[50,51])]=rgb('cc965b')
    if shape.c.pattern=='plate':
        colors[(m==32)&lower]=rgb('697281')
        colors[(m==37)&lower]=rgb('8f8884')
    bands=lower&np.isin(m,[32,34,35,36,37,42,44])
    wear=bell(h,20,24)*ramp(82.,192.,v)
    colors[bands]*=(.98+.105*np.sin(.077*h[bands]+.06*u[bands])+.19*wear[bands])[:,None]
    fibers=np.isin(m,[31,41])
    stitch=.036*np.sin(u*.113-h*.068)+.025*np.cos(h*.41+v*.079)
    colors[fibers]*=(.969+stitch[fibers])[:,None]
    return colors

def hem(d,a,t,shift,end):
    """Follow the same pattern when generating its cloth lattice and seams."""
    a,t=np.broadcast_arrays(a,t);i=d.i
    design=d.shape.c.pattern
    k=PATTERN[design]
    # The pinner and pressure bands are defined at t=0, including when
    # a short cut is made from the template of a longer, closed skirt.
    length=k.hem if end is None else (539. if design=='crossApron' else 565.)
    if i==0 and end is not None:t=t/.69
    c=np.cos(a);s=np.sin(a)
    drop=t*length
    z=d.belt+6.-drop
    z+=t*t*(7*np.cos(3*a+i)+4.*np.cos(7*a+.69*i))
    if i==3:z+=t**2*(53*c-29*np.sin(a))
    if i==5:z+=t**3*(40.*c**6-9.*np.sin(3*a))
    if i==6:z+=t**3*(35.*c+24.*abs(s)+36.*c**26)
    if i==7:z+=t**2*(47.*c+11.*np.sin(a))
    if i==2:z+=t**2*18*np.cos(2*a+.55)
    anchor=d.radius(a,d.belt-8.)
    support=d.radius(a,np.maximum(d.belt-260.,np.minimum(z,d.belt-5.)))
    scale=d.scale
    widths=[202,198,206,196,203,194,212,211]
    depths=[151,152,157,151,175,150,173,163]
    base=1./np.sqrt((s/(widths[i]*scale))**2+(c/(depths[i]*scale))**2)
    weight=ramp(27.,205.,drop)
    natural=anchor+(base-anchor)*weight
    surface=np.maximum(natural,support+4.)
    release=ramp(186.,299.,drop)
    surface+=(np.maximum(support,base)-surface)*release
    fall=ramp(202.,max(276.,length),drop)
    rim=fall*[21.,15.,58.,23.,24.,7.,15.,68.][i]
    pleats=(np.sin((14+i)*a+.84*t+.63*np.sin(4*a+i))+.38*np.sin(29.*a-1.4*t+.43*i))*(.63+.26*t)
    r=surface+rim*(.78+.26*s*s)+ramp(12.,286.,drop)*pleats*[3.,5.,10.,3.,3.6,4.,6.,11.][i]
    r+=shift+8.8+3.2*bell(drop,35.,38.)*ramp(-.54,-.87,c)
    # An apron has room to bridge both pant legs, including the inner gusset.
    if i in (0,4) and end is not None:
        r=np.maximum(r,141.+63.*ramp(0.,135.,drop)+shift)
    return polar(a)*r[...,None]+d.yd*Y+z[...,None]*Z

def rolled(d):
    """Compressed sleeves with independently turned, irregular linen folds."""
    i=d.i;b=d.shape.b;k=PATTERN[d.shape.c.pattern]
    if k.roll>=1:return
    end=b.elbow+k.roll*(b.wrist-b.elbow)
    for sign in (-1,1):
        for j in range(3):
            angle=np.linspace(0,2*PI,64,endpoint=False)[None,:]
            t=np.linspace(0,1,9)[:,None]
            at=(end-85+28*j+34*t)+6*np.sin(angle*2+.88*j)+3*np.sin(angle*5+t*.74)
            a=.5*max(b.upperArm)+29.+6.*np.sin(t*PI)+3.4*np.cos(7*angle+1.8*t+.62*j)-3.2*j
            rr=np.stack(np.broadcast_arrays(sign*at,-16.+a*np.cos(angle),b.armZ+a*np.sin(angle)-5.*t),-1)
            shell(d.m,'Clothes.Roll',rr,4.6,wrap=True,front=np.stack(np.broadcast_arrays(angle*0,np.cos(angle),np.sin(angle)),-1))
            if j==2:path_ring(d.m,'Clothes.RollEdge',rr[-1],1.9)
        if i in (3,4):
            q=np.linspace(0,1,29)[:,None]
            a=np.linspace(0,2*PI,48,endpoint=False)[None,:]
            at=b.wrist-162.+153*q+7.*np.cos(a)
            radius=(b.forearm[0]*.5+8.)*(1.21-.34*q+.05*np.sin(4*q*PI+.6*np.sin(a)))
            def guard(u,r):
                return np.stack(np.broadcast_arrays(sign*u,-16.+r*np.cos(a),b.armZ+r*np.sin(a)),-1)
            grid=guard(at,radius)
            shell(d.m,'Clothes.Vambrace',grid,4.5,wrap=True,front=np.stack(np.broadcast_arrays(a*0,np.cos(a),np.sin(a)),-1))
            for u in (.11,.45,.87):
                index=int(u*(len(q)-1))
                line=guard(at[index],radius[index]+3.5)[0]
                path_ring(d.m,'Clothes.Straps',line,5.4)
                ellipsoid(d.m,'Equip.Rivets',line[0]+Y*4.,[4.,3.,4.],steps=10,stacks=8)

def adapt(d):
    m=d.m
    for key,layers in m.mesh.items():
        for index,(v,f,n) in enumerate(layers):
            q=v.copy();x,y,z=q.T
            # Cape panels and both turned edges now share their own cut.
            if key=='Clothes.Apron' and d.i in (0,4):
                fall=ramp(d.belt-80.,d.belt-410.,z)
                q[:,1]-=fall*(22.-12.*ramp(20.,100.,abs(x)))
                q[:,2]+=fall*(25.*np.cos(x*.012)-25.)
            elif key=='Equip.Tie' and d.i==0:
                face=d.at(0.,d.belt-2.,d.belt_ease+6.45)[1]
                anchor=d.at(PI,d.belt-2.,d.belt_ease+6.45)[1]
                q[:,1]=anchor-(y-face)-ramp(d.belt+9.,d.belt-108.,z)*41.
                q[:,2]+=ramp(d.belt-25.,d.belt-114.,z)*9.
            elif key in ('Outfit.ShoulderPlate','Outfit.PlateInset','Outfit.PlateEdge') and d.i==6:
                q[:,2]=d.s+(z-d.s)*.91
                q[:,1]=-16.+(y+16.)*.93
            elif key=='Equip.Greaves' and d.i==6:
                q[:,2]+=116.
                q[:,0]+=np.sign(x)*(.185*(abs(x)-d.shape.b.ankle))
                q[:,1]*=1.13
            if not np.array_equal(q,v):layers[index]=(q,f,vnorm(q,f))

def pattern_tone(d,key,p):
    k=PATTERN[d.shape.c.pattern];i=d.i
    if key in ('Roll','RollEdge'):return rgb('e7cfb1' if key=='Roll' else 'ac8764'),5
    if key in ('Hem','Tunic','Bib','Strap','Apron','Faulds','Cape','Shawl','Overlap','Lapels','Belt','Edge','Neck','Sash','Tie','Yoke'):
        shade=k.body
        if key in ('Strap','Apron','Belt','Bib','Tie') and i in (0,4):shade='644335' if not i else '4f352c'
        if key in ('Belt','Strap') and i not in (0,2,4,7):shade='543b30'
        if key in ('Neck','Lapels') and i in (0,4,5,7):shade=['255054','','','','6d2734','e9d8c4','','624456'][i]
        if key=='Edge':shade=k.binding
        if key in ('Apron','Bib') and i==0:shade='654434'
        if i==2:shade={'Overlap':'465976','Hem':'aab7b6','Sash':'3c4e70','Belt':'425676','Strap':'526784','Neck':'bcc8c2'}.get(key,shade)
        if i==3:shade={'Shawl':'294137','Cape':'5f2730','Sash':'624034','Neck':'5e2524'}.get(key,shade)
        if i==6:shade={'Faulds':'8595ac','Cape':'283f7c','Sash':'222a41'}.get(key,shade)
        if i==7:shade={'Belt':'682e39','Sash':'71313f','Tie':'a35155','Tunic':'3d323e'}.get(key,shade)
        x,y,z=p.T
        grain=np.sin(x*.78-y*.561+z*.371)+.58*np.sin(y*.20+x*.41-z*.29)
        wash=.023*np.cos(z*.025+np.sin(.014*x))+.011*np.cos(x*.13+z*.019)
        patina=1.+wash+.026*grain
        if i in (0,4) and key in ('Bib','Apron'):
            dust=np.sin(x*.067+y*.095-z*.044)+np.cos(z*.105-x*.12)+.45*grain
            patina+=ramp(.6,2.37,dust)*(.13 if i==4 else .15)
        return rgb(shade)*patina[:,None],4 if key=='Faulds' and i==6 else 5
    return None
