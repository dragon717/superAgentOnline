"""Anatomical handles, in millimetres, evaluated relative to the pupil midpoint.
The recipe does not contain vertex offsets or coordinates from an authored mesh.
"""
import numpy as np
from atelier import bell,ramp

def landmarks(p,material):
    eye=p[(material>=4)&(material<=6)]
    centres=np.array([.5*(q.min(0)+q.max(0))for q in (eye[eye[:,0]<0],eye[eye[:,0]>0])])
    return centres.mean(0),np.ptp(centres[:,0])

def mandible(q,material,m,b,ctrl):
    # Facial axes: D grows downward, F points anteriorly. Normalise only
    # the support zones. User-specified displacements retain their units.
    origin,ipd=landmarks(q,material)
    W=m.breadth/149.79
    H=m.length/228.306
    use=(q[:,2]<origin[2]-16*H)&(q[:,2]>origin[2]-226*H)&(abs(q[:,0])<121*W)
    point=q[use]-origin
    x,y,h=point.T
    a=abs(x)/W;F=y/W;D=-h/H
    sig=np.sign(x)
    # A high jaw angle behind the mouth, straight body of the mandible,
    # and a broad chin form three different arcs. The underside belongs
    # to the mandible up to the submental break, then to the neck.
    side=ramp(11,44,a)
    masseter=bell(F,-66.,23.)*bell(D,70.,21.)*ramp(31.,53.,a)*ramp(42.,59.,D)
    angle=ctrl.gonion*masseter
    front=ramp(-71.,-25.,F)
    menton=ramp(62.,113.,D)*ramp(-71.,-14.,F)*ramp(138.,117.,D)
    zdrop=ctrl.chinDrop*menton
    zdrop-=1.82*bell(a,28.,11.)*bell(F,-9.,24.)*ramp(85.,109.,D)*ctrl.edge
    D2=D+zdrop/H
    # Form the oblique lower edge whose maximum breadth passes anteriorly
    # as it descends. The lip patches above the mental crease do not move.
    sweep=ramp(49.,96.,D2-.17*F)*ramp(-62.,-15.,F)*ramp(31.,7.,F)
    breadth=ctrl.chinSpan*.5*sweep*ramp(0.,24.,a)*ramp(130.,112.,D2)
    shelf=np.exp(-((D2-(94.-.226*F))/20.)**2)*ramp(-83.,-46.,F)*ramp(9.,-26.,F)
    shelf*=ramp(16.,45.,a)
    dx=angle+breadth+ctrl.jawPlane*shelf
    # The throat recedes behind the chin rather than merging with it.
    throat=ramp(76.,115.,D)*ramp(220.,146.,D)*ramp(-14.,-39.,F)*ramp(-157.,-94.,F)
    dx+=ctrl.neckWidth*.5*throat*ramp(15.,48.,a)
    forward=ctrl.chinProjection*ramp(70.,100.,D2)*ramp(-39.,5.,F)*ramp(42.,9.,a)
    dy=-ctrl.throat*throat+forward
    # Round the labiomental inflection and let the front of the chin turn
    # back into the submental surface before reaching its lowest point.
    dy-=ctrl.edge*1.56*bell(D2,91.,4.88)*ramp(3.,20.,F)
    dy-=ctrl.edge*3.03*ramp(107.,119.,D2)*ramp(0.,17.,F)
    dy+=ctrl.edge*.55*bell(D2,100.,6.5)*ramp(1.,20.,F)
    # Smooth, compact support. Vertex order and the shared neck loop are unchanged.
    # The lateral plane turns under a line rising from chin to ear. A
    # rounded transition to the cylinder of the neck keeps the ramus legible
    # from below and from oblique angles, even with no material.
    line=77.4+np.tan(np.arctan(.427)+np.deg2rad(ctrl.jawPitch))*(F+68.)
    strength=ctrl.edge
    under=np.logaddexp(0.,(D2-line)/3.5)*3.5
    release=(1.-np.exp(-under/9.1))*ramp(137.,107.,D2)
    recess=9.6*release*bell(F,-51.,30.)*ramp(5.,36.,a)
    dx-=strength*recess*(1.-.47*ramp(-61.,-82.,F))
    dx+=strength*1.04*bell(D2-line,-1.8,7.1)*bell(F,-57.,26.)*side
    dx-=strength*1.57*bell(D2,65.,26.)*bell(F,-19.,31.)*side
    # A tapered section from neck root to submental tangent.
    xn=(x+sig*dx)/W
    yn=(y+dy)/W
    neckR=(m.neck-1.27)/W+.075*(D2-109.)
    centre=-86.8-.70*ctrl.throat-.019*(D2-114.)
    uy=yn-centre
    radial=np.maximum(1.,np.hypot(xn,uy))
    a1=xn/radial;a2=uy/radial
    xnorm=a1*neckR*(1.-.213*ramp(.34,.985,a2))
    ynorm=centre+a2*(50.+.046*(D2-118.))
    transition=86.5+(F+64.)*.415
    neckBlend=ramp(transition,transition+32.,D2)*ramp(-24.,-47.,F)*ramp(202.,160.,D2)
    atBack=ramp(-66.,-101.,F)
    between=ramp(66.,107.,D2)*ramp(205.,156.,D2)
    neckBlend=neckBlend*(1.-atBack)+between*atBack
    neckBlend*=ramp(93.,75.,a)*ramp(-182.,-148.,F)*strength
    neckBlend=np.minimum(1.,neckBlend)
    xn+=neckBlend*(xnorm-xn)
    yn+=neckBlend*(ynorm-yn)
    q[use]=origin+np.column_stack((xn*W,yn*W,h-zdrop))
    return q

def refine_face(q,src,shape):
    if shape.detail is None:return q
    q=mandible(q,src['rgba'][:,3],shape.m,shape.b,shape.detail)
    return midface(q,src,shape,shape.detail)


def midface(q,src,shape,c):
    """Deform by the construction coordinates, including attached rim material."""
    mask=src['rgba'][:,3]
    a=src['p']
    near=(a[:,1]>39)&(a[:,2]>1405)&(a[:,2]<1581)&(abs(a[:,0])<87)
    key=mask[near];x,y,z=a[near].astype('d').T;z=z-1519.357
    X=np.abs(x);front=ramp(43.,79.,y);sign=np.sign(x)
    # Alae flank a central tip. The paired nostril sills and the septum
    # share the same derivatives, even at a raised or a projecting tip.
    wing=bell(z,-36.7,7.3)*bell(X,10.45,6.4)*front
    dome=bell(z,-31.82,10.7)*bell(X,0.,9.54)*front
    bridge=bell(X,0.,8.73)*front*bell(z,-14.8,18.9)
    inner=bell(z,-38.,5.4)*bell(X,0.,4.12)*front
    dx=.5*c.alarSpan*wing*ramp(.0,8.8,X)
    dy=c.dorsum*bridge-c.radix*bell(X,0.,11.)*bell(z,.46,10.65)*front
    dy+=dome*c.tipOut+c.alarRound*wing
    dy-=c.alarCrease*bell(z,-36.1,6.3)*bell(X,15.49,2.99)*front
    dz=dome*c.tipRise-c.column*inner-.47*wing*c.alarRound
    # The nasal sidewall meets the cheek well behind the central ridge.
    # Shape its inset and the lateral return behind the ala independently
    # of tip projection. Preserve a strip along the columella and eyelids.
    sidewall=bell(z,-25.,21.)*bell(X,8.3,6.44)
    returnPlane=bell(z,-35.,9.3)*bell(X,14.3,4.3)
    dy-=c.sidewall*front*ramp(0.,5.4,X)*(10.15*sidewall+6.84*returnPlane)*ramp(-1.,-13.,z)
    # The horizontal sill sits below the dome. Moving the alar base down
    # also rotates the underside through the columella, without dragging
    # the nose-cheek junction down by the same amount.
    base=c.alarBase*front*bell(z,-35.73,8.9)
    dz-=base*bell(X,10.1,8.1)
    dy-=.57*c.sidewall*front*bell(z,-29.,8.)*bell(X,9.,4.8)*4.1
    dy+=base*(.36*bell(X,11.6,4.4)+.21*bell(X,0.,4.4))
    # Upper and lower pads join at a continuous stomion. Adjust thickness
    # on the corresponding side of that curve; never open a gap at the seam.
    r=np.minimum(1.15,X/24.014)
    seal=-58.73+2.584*np.minimum(1.,r)**4-.53*bell(r,0,.115)
    h=z-seal
    # A dropped, full lower lip needs a longer return. Let the support
    # extend into the mental pad instead of folding skin back over itself.
    extra=max(0.,c.stomionDrop+8.*(c.lowerLip-1.)+.72*c.lowerRoll-6.5,14.*(c.lowerLip-1.14))
    # When an elevated mouth meets a dropped nose, preserve some space
    # for the philtrum. Carry the two fields through the same transition.
    upper=max(0.,-c.stomionDrop)+max(0.,c.upperLip-1.13)*16.
    width=18.+np.where(h<0,2.28*extra,2.21*upper)
    cut=ramp(38.,24.,X)*ramp(width,7.8,abs(h))*ramp(64.,89.,y)
    # The outer corner can be much narrower than its canonical template.
    # At high compression, work in the evaluated cheek frame so opposite
    # sides of the contact line get exactly the same local translation.
    drag=ramp(6.5,7.35,c.stomionDrop+abs(c.cornerLift))
    squeeze=max(drag,ramp(.93,.8,c.lowerLip),ramp(1.15,1.28,c.upperLip),
                ramp(1.15,1.26,c.lowerLip),ramp(1.3,2.1,abs(c.lipDepth)))
    fx,fy,fz=q[near].T
    radius=np.abs(fx)/(.5*shape.m.mouth)
    distance=np.abs(fz-shape.eye+shape.m.mouthZ)
    sheet=ramp(1.92,1.23,radius)*ramp(28.,10.,distance)*ramp(49.,70.,fy)
    guard=squeeze*ramp(.43,.88,r)
    radial=r+guard*(np.clip(radius,0.,1.15)-r)
    active=cut+guard*(sheet-cut)
    dx+=c.oralSpan*.5*np.minimum(1.,radial)*active
    mouth=bell(r,0.,.861)*cut*(1.-guard*ramp(.61,.96,r))
    dz+=c.cornerLift*ramp(.22,1.,radial)*active
    dz+=c.bow*(bell(r,.249,.168)-.54*bell(r,0.,.135))*ramp(.05,4.3,h)*mouth
    # Bound the thickness contribution outside the red lip. Scaling the
    # full distance to the stomion would pull the chin crease in as well.
    stretch=np.where(h>0,c.upperLip-1.,c.lowerLip-1.)
    extent=np.maximum(abs(h)-5.9,0.)
    taper=extent-1.36*np.tanh(extent/1.36)
    dz+=mouth*(h*stretch-np.sign(h)*taper*np.maximum(stretch-.13,0.))
    # The closure line turns sharply near a commissure. Substantial
    # eversion belongs to the pad and fades before the joined corner.
    edgeLimit=1.32*ramp(.78,.97,c.lowerLip)
    pad=c.lipDepth-max(0.,c.lipDepth-edgeLimit)*ramp(.53,.92,r)
    dy+=pad*(.72*bell(h,-5.,4.76)+.32*bell(h,-8.2,7.1))*mouth
    # Keep a wide, flat zone on both sides of the oral commissure when
    # the mouth and the corner tangent are pulled in opposite directions.
    wideCut=ramp(44.,29.,X)*ramp(width+7.,9.,abs(h))*ramp(44.,72.,y)
    support=active+drag*(1.-guard)*(wideCut-cut)
    dz-=c.stomionDrop*support*(1.-.222*ramp(.40,1.,radial))
    dy+=.43*base*bell(X,0.,4.31)*bell(z,-38.,4.87)
    dz-=.52*base*bell(X,0.,5.2)*bell(z,-38.,5.06)
    dy-=.54*base*bell(X,14.,2.71)*bell(z,-29.,4.04)
    # Shift both pads together around a single stable line. A deeper
    # lower roll spreads the return towards the corners and under the lip.
    cut=cut*(1.-guard*ramp(.66,1.,r))
    dz-=c.lowerRoll*cut*ramp(0.,-7.,h)*.72
    dy+=c.lowerRoll*bell(r,.45,.53)*cut*(3.04*bell(h,6.,4.4)+2.33*bell(h,-10.,3.2))
    # Turn only the outward-facing lower pad over the mental crease.
    # A shared falloff moves the lip rim with its underlying skin.
    dy+=c.lowerRoll*cut*(2.48*bell(h,-7.35,4.68)-1.02*bell(h,1.3,2.24))*bell(r,.22,.705)
    dy-=front*(c.philtrum*bell(X,0.,2.38)*bell(z,-48.56,6.34)
               +c.chinCrease*bell(z,-72.2,5.04)*bell(X,0,14.6))
    # If the two handles move toward one another, distribute the opposing
    # vertical forces over the philtrum while retaining their full effect
    # at the lip seam and on the tip.
    risk=ramp(.1,2.9,upper)*ramp(-2.,4.,c.alarBase+c.column-c.tipRise)
    dz*=1.-risk*.68*bell(z,-43.,6.8)*bell(X,0.,18.7)*front
    # Distinguish the orbital rim from the brow follicle placement.
    dy+=c.browRidge*bell(X,30.,24.)*bell(z,16.,10.)*front
    globe=(key>=4)&(key<=6)
    orbit=ramp(7.,15.,X)*ramp(59.,45.,X)*ramp(17.,6.,abs(z))*ramp(41.,67.,y)
    relative=ramp(15.,44.,X)
    dz+=orbit*(.91*relative*c.canthalTilt+(z+1.49)*(c.lidOpen-1.))
    dx+=c.fissureSpan*orbit*ramp(25.,44.,X)
    # The broad skull fit reaches different vertical gains at the upper
    # and lower poles. Reseat the pupil on that axis, moving its surrounding
    # eyelid tissue by the same amount. Independent of eyelid aperture.
    dz[globe]=0.
    if c.socketFit:
        origin,ipd=landmarks(q,mask)
        shift=c.socketFit*(shape.eye-origin[2])
        orbital=ramp(3.,15.,X)*ramp(67.,48.,X)*ramp(34.,9.,abs(z))*ramp(36.,61.,y)
        dz-=shift*orbital
        axis=origin[2]+z[globe]*.92
        dz[globe]=c.socketFit*(axis-q[near][globe,2])
        shape.optical=shape.eye-shift
    # The optical surface is not rescaled to open the eye. Let the skin
    # travel over the cornea; only the common head transform affects it.
    dy[globe]=0.;dx[globe]=0.
    q[near]+=np.column_stack((dx*sign,dy,dz))
    return q
