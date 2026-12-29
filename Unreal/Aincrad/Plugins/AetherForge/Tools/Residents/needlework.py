"""Raised borders, rolled sleeves, pockets and trailing panels in garment UV.
The same cut feeds both detail levels. Seams follow actual cloth vertices.
"""
import numpy as np
from scipy.ndimage import map_coordinates
from runtime import unit,vnorm,norm,PI,X,Y,Z,ramp,bell,rgb
from surfaces import tube,path_ring,shell,ellipsoid,torus
from atelier import polar

def seam(m,key,rail,size=1.7):
    tube(m,key,rail,size,cols=8)

def vine(m,key,p,scale=1.,axis=Y,tips=7):
    """An embroidered stem follows one cut strip, including curved surfaces."""
    n,k=p.shape[:2]
    if n<5 or k<3:return
    def sample(u,v):
        coords=np.broadcast_arrays(np.asarray(u)*(n-1),np.asarray(v)*(k-1))
        return np.stack([map_coordinates(p[...,i],coords,order=1,mode='nearest') for i in range(3)],-1)
    t=np.linspace(.008,.984,64)
    center=sample(t,.51+.116*np.sin(t*PI*3.66))
    out=unit(np.cross(np.gradient(center,axis=0),sample(t,.84)-sample(t,.16)))
    out*=np.where((out@axis)>=0,1.,-1.)[:,None]
    center+=out*(scale*2.1)
    seam(m,key,center,1.12*scale)
    for j,index in enumerate(np.rint(np.linspace(3,54,tips)).astype(int)):
        s=(-1)**j;origin=center[index]
        for direction in [s,-s]:
            u=np.linspace(0,1,11)
            length=.079 if direction==s else .05
            point=sample(t[index]+u*length,.53+.105*np.sin(t[index]*PI*3.66)+direction*(.124*u+.217*u*u))
            point+=out[index]*(2.3*scale);point[0]=origin
            tube(m,key,point,[.55*scale,3.72*scale,.27*scale],[.55,1.45,.27],pole=out[index],cols=7)
        if j%3==1:
            at=center[index]+out[index]*1.3
            ellipsoid(m,key,at,[3.1*scale]*3,steps=10,stacks=7)
    ellipsoid(m,key,center[-1],[2.8*scale]*3,steps=10,stacks=7)

def cape(d,prototype,u,v):
    # Sample the actual garment once so that the original hanging surface,
    # its trim, cloth guides and both simplified tiers all agree on the cut.
    if d.i==3:
        x=u*(d.half+.58*d.half*np.sin(1.7*v))
        y=-89.-91.*ramp(.0,.61,v)+79.*u*u+6.8*np.sin(5*PI*u-1.4*v)
        z=d.s+22.-v*(265.-74.*u*u+9.*np.sin(u*PI*2.))
    elif d.i==6:
        # A draped asymmetrical cloak from the anatomical right shoulder.
        # Width, fall and release vary continuously down each warp thread.
        t=ramp(0.,1.,v)
        x=(142.+106.*np.sin(1.53*v))+u*(90.+129.*t)+13.*np.sin(u*5.*PI+v*.46)
        y=-92.-130.*ramp(.0,.33,v)-59.*v+44.*u*u+22.*np.cos(4.15*PI*u+v)*(.43+.57*v)
        z=d.s+42.-v*(1089.-243.*u-126.*u**2)+37.*v*np.cos(3.45*PI*u-1.64*v)
    else:return prototype
    return np.stack(np.broadcast_arrays(x,y,z),axis=-1)

def hanging_sleeves(d):
    # The longest point is inward from the wrist. The continuous inner
    # return exposes real fabric at grazing angles and below the folded arm.
    b=d.shape.b;m=d.m
    for sg in (-1.,1.):
        t=np.linspace(0.,1.,62)[:,None];a=np.linspace(0,2*PI,108,endpoint=False)[None,:]
        down=.5*(1.-np.cos(a))
        path=np.clip((t-.18)/.82,0.,1.)
        drop=135.+ramp(.095,.46,t)*706.-ramp(.485,1.,t)*324.+57.*np.sin(PI*5.*t)
        side=b.shoulders*.428+(b.wrist-23.-b.shoulders*.428)*t
        crinkle=11.*np.sin(9.*PI*t+2.8*down)+6.*np.sin(16.*PI*t+.85*a-3.*down)
        x=sg*(side+(22.-14.*crinkle/11.)*np.sin(a)*path-22.*down*path)
        height=b.armZ+67.+4.7*np.sin(8.*t*PI)-down*drop+12.*np.sin(a*6+t*12)*down
        height+=down*path*36.*np.sin(a*3.-t*10.)
        span=71.+12.*np.sin(PI*t)+7.*path+crinkle*(.57+1.44*down)
        y=-16.-17.*down+span*np.sin(a)+6.*np.sin(t*21.+down*3.)+5.*np.sin(5*a)
        y+=ramp(.46,.93,t)*down*17.*np.cos(7.*a+4.*PI*t)
        panel=np.stack(np.broadcast_arrays(x,y,height),-1)
        guide=np.stack(np.broadcast_arrays(a*0,np.sin(a),np.cos(a)),axis=-1)
        shell(m,'Clothes.Drape',panel,3.2,wrap=True,front=guide)
        # A gathered inner fall connects the underside to the wrist band.
        fold=panel[34:54,9:50].copy()
        s=.5-.5*np.cos(np.linspace(0.,PI,fold.shape[1]))[None,:]
        local=t[34:54];r=np.sin(PI*np.linspace(.0,1.,len(local)))[:,None]
        fold[:,:,2]+=r*(86.*s+21.*np.sin(PI*6*local))
        fold[:,:,1]+=5.3+18.*np.sin(PI*s)*r
        fold[:,:,0]-=sg*14.*s*r
        shell(m,'Clothes.Drape',fold,2.42,front=Y)
        seam(m,'Clothes.DrapeGilt',fold[:,-1],1.36)
        # Both panels use the same edge samples as the sleeve. Decorative
        # layers remain independent from the guide cloth.
        for first,last in [(22,33),(54,61)]:
            strip=panel[first:last+1].copy()+guide*3.6
            shell(m,'Clothes.DrapeBand',strip,2.1,wrap=True,front=guide)
            for q in (strip[0],strip[-1]):path_ring(m,'Clothes.DrapeGilt',q,1.65)
            for start,end,axis in [(4,51,Y),(57,105,-Y)]:
                base=strip[:,start:end].transpose(1,0,2)
                vine(m,'Clothes.DrapeGilt',base,1.01,axis,10)
        path_ring(m,'Clothes.DrapeGilt',panel[-1],2.4)

def pocket(d):
    m=d.m;sg=1 if d.i==0 else -1
    h=np.linspace(.205,.515,28)[:,None]
    v=np.linspace(-1.,1.,28)[None,:]
    if d.i==0:
        center=-.064;width=.424
        height=h+.069;end=340
    else:
        center=-.54;width=.257;height=.11+h*.82;end=503
    a=center+width*v
    p=d.lower(a,height*(.69 if d.i==0 else 1.),17.,end=end)
    p[:,:,2]+=ramp(.36,.51,h)*v**6*21.
    p[:,:,1]+=3.3+.6*np.sin(h*6+v)+8.*(1.-v**4)*ramp(.50,.24,h)
    shell(m,'Clothes.Satchel',p,3.6,front=Y)
    for q in (p[0],p[-1],p[:,0],p[:,-1]):seam(m,'Clothes.SatchelEdge',q,1.68)
    for q in (p[2],p[-3],p[:,2],p[:,-3]):seam(m,'Clothes.SatchelEdge',q+Y*1.7,.7)
    for j in [1,-2]:
        ellipsoid(m,'Equip.Fixings',p[1,j]+Y*2.6,(3.7,2.8,3.7),steps=11,stacks=8)
    # Narrow loops pass over the strap, securing it to the body of the bib.
    for side in (-sg,sg):
        x=.62*d.half*side
        p=d.at_x(x,d.s-77.,14.)
        d.buckle(p+Y*3.,13.,13.,2.1)

def wrapped_coat(d):
    # The inner shirt continues into the arms. The vest closes around the
    # torso and terminates with true armholes, open front facings and a back seam.
    m=d.m;i=d.i
    for sg in (-1,1):
        t=np.linspace(0,1,43)[:,None];v=np.linspace(0,1,72)[None,:]
        start=.01+(t**2.54)*(.57 if i!=7 else .649)
        a=sg*(start+(PI-start)*v)
        z=d.belt+13.+(d.s-d.belt-14.)*t
        z=z-(50. if i in (5,7) else 26.)*np.sin(a)**6*t**3+17*np.cos(a)*t
        # Above the armpit an unconstrained cylinder also hits the arm.
        # Retain the shirt's front and back depth but end the panel at its
        # own armhole, leaving the full separate white sleeve untouched.
        safe=np.minimum(z,d.s-100.)
        radial=d.radius(a,safe)
        maximum=.54*d.shape.b.ribs[0]*np.abs(np.sin(a))+.62*d.shape.b.ribs[1]*np.abs(np.cos(a))
        reach=np.minimum(radial,maximum)+11.8+1.4*np.sin(v*PI*17)
        curve=polar(a)*reach[...,None]+d.yd*Y+z[...,None]*Z
        shell(m,'Clothes.Jerkin',curve,4.4,front=polar(a))
        for q in [curve[0],curve[-1],curve[:,0],curve[:,-1]]:seam(m,'Clothes.Jerkin',q,2.4)
        for k in [1,7,37]:
            seam(m,'Clothes.Inlay',curve[:,k]+polar(a[:,k])*2.,1.3)
        vine(m,'Clothes.Inlay',curve[:,1:8],1.14,Y,9)
        vine(m,'Clothes.Inlay',curve[:,53:62],1.1,-Y,10)
        if sg<0:
            for j in range(4):
                ellipsoid(m,'Equip.Fixings',curve[j*5+5,1]+Y*3.,[5.2,3.4,5.2],steps=12,stacks=8)
    if i==7:
        for sg in (-1.,1.):
            for piece in range(2):
                t=np.linspace(0,1,26)[:,None];a=np.linspace(0,2*PI,48,endpoint=False)[None,:]
                x=d.half*.51+t*171.-34.*piece
                depth=79.+24.*t+6.*np.sin(7.*a+4.*t)+5.*piece
                pts=np.stack(np.broadcast_arrays(x*sg,-15.+depth*np.sin(a),d.s+depth*np.cos(a)-t*9.),-1)
                guide=np.stack([a*0,np.sin(a),np.cos(a)],-1)
                shell(m,'Clothes.Jerkin',pts,3.1,wrap=True,front=guide)
                path_ring(m,'Clothes.Inlay',pts[-1],2.25)
                vine(m,'Clothes.Inlay',pts[-8:,4:22].transpose(1,0,2),.87,Y,6)

def turned_collar(d):
    # A standing curve at the nape folds into two broad linen revers.
    m=d.m
    for sg in (-1,1):
        t=np.linspace(0,1,27)[:,None]
        v=np.linspace(0,1,19)[None,:]
        h=d.s+79.-t*(107.+27.*v)+12.*np.sin(t*PI)
        x=sg*(39.+t*(2.-26.*t)+v*(18.+39.*np.sin(PI*.88*t)+13.*t))
        front=d.at_x(x,h,15.)
        near=32.+39.*v+56.*t
        front[:,:,1]=np.maximum(front[:,:,1],near+9*np.sin(v*PI))
        front[:,:,2]+=8.*np.sin(v*PI)*np.sin(t*PI)
        shell(m,'Clothes.Fold',front,3.2,front=Y)
        for edge in (front[:,-1],front[-1]):seam(m,'Clothes.Fold',edge,2.2)
        if d.i==7:seam(m,'Clothes.Inlay',front[:,-2]+Y*2,1.3)

def apron_wings(d):
    m=d.m
    for side in (-1.,1.):
        t=np.linspace(0,1,43)[:,None];u=np.linspace(0,1,32)[None,:]
        a=side*(1.12+(PI-1.2-.26*t)*u)
        q=d.lower(a,t,9.,end=503)
        q[:,:,2]+=t*t*(39.*np.cos(PI*u)+23.*u)
        shell(m,'Clothes.Flank',q,4.2,front=polar(a))
        for edge in (q[-1],q[:,-1],q[:,0]):seam(m,'Clothes.SatchelEdge',edge,1.67)
        at=q[4,8]
        tube(m,'Equip.Holder',[at+Z*12,at+X*22*side,at-Z*56.+X*26.*side],16.,3.2,pole=X,steps=12)

def purse(d):
    point=d.at(-.82,d.belt-38.,40.)
    c=point+Y*12-X*13
    nx=unit(.78*X+.64*Y);ny=unit(.78*Y-.64*X)
    ellipsoid(d.m,'Equip.Pouch',c,[66.,37.,66.],(nx,ny,Z),24,14,.42)
    ellipsoid(d.m,'Equip.PouchFlap',c+ny*24.+Z*24.,[68.,18.,38.],(nx,ny,Z),24,14,.52)
    d.brooch(c+ny*43.+Z*13,ny,9.)
    for sg in (-1.,1.):
        c0=c+sg*43*nx
        tube(d.m,'Equip.Pouch',[c0+Z*12,c0+Z*68-ny*12,c0+Z*47-ny*40],10.,4.,pole=ny,steps=14)

def insignia(d):
    m=d.m
    if d.i==2:hanging_sleeves(d)
    if d.i in (4,5,7):turned_collar(d)
    if d.i==4:apron_wings(d)
    if d.i==5:purse(d)
    if d.i in (0,4):pocket(d)
    if d.i in (3,5,7):wrapped_coat(d)
    # Recover rectangular fragments by topology, before adding trim. All
    # source coordinates are changed before generating the cloth maps.
    def block(key,r,c):
        return m.mesh[key][0][0][:r*c].reshape(r,c,3)
    if d.i==2:
        a=block('Clothes.Overlap',61,147)
        for layer,up in [(a[:,1:18],Y),(a[:,-18:-1],Y),(a[:,50:65],-Y),(a[:,97:112],-Y)]:
            vine(m,'Clothes.HemGilt',layer[-3:13:-1],1.38,up,11)
            vine(m,'Clothes.HemGilt',layer[-19:4:-1],1.04,up,7)
        for edge in (a[:,1],a[:,-2],a[-2]):seam(m,'Clothes.HemGilt',edge,1.3)
        p=block('Clothes.Bib',43,44)
        for edge in (p[:,2:17],p[:,-17:-2]):vine(m,'Clothes.Inlay',edge[9:],1.15,Y,7)
    elif d.i==7:
        a=block('Clothes.Hem',61,159)
        for j,up in [(2,Y),(24,X),(63,-Y),(83,-Y),(118,-X),(140,Y)]:
            layer=a[-3:15:-1,j:j+15]
            vine(m,'Clothes.HemGilt',layer,1.89,up,9)
            vine(m,'Clothes.HemGilt',layer[:29,4:12],1.41,up,6)
        for w in (a[:,5],a[:,-6],a[-3]):seam(m,'Clothes.HemGilt',w,2.12)
        center=d.at_x(-54.,d.belt+34.,36.)
        for path in (-1,1):
            top=center+Y*(2.+path*3.)
            t=np.linspace(0,1,34)[:,None]
            v=np.linspace(-1.,1.,8)[None,:]
            q=top+(25.*v+path*(11.+t*23.)-11.*np.sin(t*PI*2))[...,None]*X
            q=q+(83.*ramp(0.,.9,t)+2.*np.sin(5.*v+t*4.))[...,None]*Y-(t*(313+31*path)+11.*v*t)[...,None]*Z
            shell(m,'Clothes.Pennon',q,3.2,front=Y)
            for r in [q[:,0],q[:,-1],q[-1]]:seam(m,'Clothes.HemGilt',r,1.32)
        d.brooch(center+Y*12.,Y,26.,True)
    elif d.i==3:
        cape=block('Cover.Mantle',37,157)
        for line in [cape[-4],cape[-8]]:seam(m,'Cover.Lace',line,1.86)
        for start,axis in [(2,Y),(16,Y),(61,-Y),(78,-Y),(126,Y),(140,Y)]:
            vine(m,'Cover.Lace',cape[-8:-2,start:start+14].transpose(1,0,2),.77,axis,4)
        c=cape[22,78]-Y*9.
        for k in range(8):
            a=PI*.25*k
            q=c+(X*np.cos(a)+Z*np.sin(a))*(29. if k%2 else 44.)
            tube(m,'Cover.Lace',[c,(q+c)*.5-Y*2.,q],[5.8,3.8,.5],[2.8,1.9,.51],pole=-Y,cols=8,steps=8)
    elif d.i==6:
        cape=block('Cover.Cape',55,95)
        for edge in (cape[:,0],cape[:,-1],cape[-1],cape[-2]):seam(m,'Cover.CapeGilt',edge,2.6)
        for strip in [cape[-2:25:-1,1:16],cape[-2:25:-1,-16:-1]]:
            vine(m,'Cover.CapeGilt',strip,1.72,-Y,10)
        for strip in [cape[-6:-1,2:28],cape[-6:-1,29:61],cape[-6:-1,62:-1]]:
            vine(m,'Cover.CapeGilt',strip.transpose(1,0,2),1.38,-Y,7)
        for sign in (1.,-1.):
            # Return the side of the breastplate toward each shoulder.
            t=np.linspace(0.,1.,34)[:,None];u=np.linspace(0.,1.,40)[None,:]
            a=sign*(.055+u*(PI*.983))
            h=d.belt+41+t*(d.s-d.belt-70.-64.*np.sin(a)**4)-18.*np.cos(a)**2
            q=d.at(a,np.minimum(h,d.s-95.),20.+13.*np.sin(PI*t)+6.3*np.cos(9*a)*np.sin(t*PI))
            q[:,:,2]=h
            shell(m,'Equip.Cuirass',q,6.7,front=polar(a))
            for row in [q[-1],q[0],q[:,0],q[:,-1]]:seam(m,'Equip.Rim',row,2.8)
            for k in [8,16,24]:seam(m,'Equip.Rim',q[k],2.3)
        medallion=d.at_x(d.half*.755,d.s-28.,53.)
        d.brooch(medallion,Y,34.,True)
        for j in range(2):
            t=np.linspace(0.,1.,32)[:,None]
            q=medallion+X*(169*t)+Z*(-38*t-(49+26*j)*np.sin(t*PI))+Y*(12*np.sin(PI*t)-t*22)
            seam(m,'Equip.Chain',q,2.6)
            for pt in q[1::2]:ellipsoid(m,'Equip.Fixings',pt,[4.2,4.2,4.8],steps=9,stacks=6)

def pigment(d,tag):
    if tag in ('Drape','DrapeBand'):return rgb('b6c4bb' if tag=='Drape' else '859998'),5
    if tag in ('Inlay','HemGilt','DrapeGilt','CapeGilt','Lace','Rim'):
        return rgb(['d0ae77','ddb275','e6d1a5','c2a366','b5936d','c6a069','ceaa71','cc9c6b'][d.i]),4
    if tag in ('Satchel','SatchelEdge'):return rgb('604131' if tag=='Satchel' else 'af8258'),5
    if tag=='Jerkin':return rgb({3:'593a2c',5:'384339',7:'56364f'}[d.i]),5
    if tag=='Pennon':return rgb('7e3341'),5
    if tag=='Cuirass':return rgb('8390a7'),4
    if tag=='Fold':return rgb('ded1c0' if d.i!=7 else 'e9d9cb'),5
    if tag in ('Flank','Pouch'):return rgb('543932'),5
    if tag=='PouchFlap':return rgb('784c35'),5
