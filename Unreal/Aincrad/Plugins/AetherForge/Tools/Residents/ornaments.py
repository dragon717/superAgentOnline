"""Small forged and carved fittings in the evaluated head space (mm).
Ornaments stay with the skull or the fixed binding, never with a free wisp.
"""
import numpy as np
from atelier import Model,X,Y,Z,unit,vnorm,ramp,bell,norm
from surfaces import tube,ellipsoid,torus

def P(*values):return np.asarray(values,float)

METALS={
    'Gold':'d9ab64','Light':'ffda91','Bronze':'835534','Jade':'afc6b0','Glass':'c3e2d7',
    'Pearl':'f9e9d2','Garnet':'b63c31','Petal':'e4c9e2','Lip':'a55da8','Stamen':'fff3ba','Silver':'c6d0da'
}
def fitting(name):
    return name.startswith('Hair.Fitting.')

def settle(h):
    for name,mesh in h.model.mesh.items():
        for j,(world,f,normals) in enumerate(mesh):
            # All displacements happen before solving the NeDO curves and
            # assembling the two levels. The guide roots use the final shape.
            q=(world-h.o)/h.scale
            p=q.copy()
            a,b,c=q.T
            # A continuous, shared warp before guide extraction. Both high
            # and low hair carry the same position and tangent at the roots.
            if name!='Hair.Underlay':
                crest=ramp(82.,139.,c)
                p[:,2]-=crest*(6.6 if h.i!=5 else 2.5)*ramp(-199.,-95.,b)
                p[:,0]*=1.+.046*bell(c,66.,79.)*ramp(9.,74.,abs(a))
            if h.i==0 and name!='Hair.Underlay':
                # Sweep the fringe over the brow, then tuck past the ear.
                side=ramp(31.,67.,a)
                front=ramp(-125.,-21.,b)
                pin=ramp(42.,-18.,c)*ramp(-134.,-58.,c)
                # The front bank passes above the ear. Its lower half
                # sweeps round the mastoid, leaving the pearl drop clear.
                slide=side*pin*(.86 if name not in ('Hair.Temple','Hair.Flyaways') else .62)
                p[:,1]-=slide*np.maximum(0.,b+135.)*.83
                p[:,2]+=8.*side*front*bell(c,4.,45.)
                p[:,0]-=5.3*bell(a,73.,28.)*bell(c,62.,31.)*front
                p[:,2]+=17.*ramp(-48.,-113.,c)*ramp(-186.,-70.,b)
                tail=ramp(-42.,-87.,c)*ramp(-185.,-28.,b)
                p[:,0]-=np.sign(a)*tail*7.
                p[:,1]-=ramp(-42.,-77.,a)*ramp(-9.,-59.,c)*np.maximum(0.,b+92.)*.63
            elif h.i in (1,2) and name in ('Hair.Accents','Hair.Overhang','Hair.Crest','Hair.Parted'):
                p[:,2]-=bell(c,86.,34)*4.1
                p[:,1]+=bell(c,53.,41.)*2.6
            elif h.i==3:
                if name in ('Hair.Combed','Hair.Crest','Hair.Windswept','Hair.Separation','Hair.Flyaways','Hair.Wisp','Hair.Stray'):
                    p[:,2]-=ramp(76.,142.,c)*21.*bell(a,42,58)
                    p[:,1]+=ramp(66.,97.,c)*5.
                elif name in ('Hair.Plait','Hair.Brush','Hair.Binding'):
                    p[:,0]+=1.8*bell(c,-58,74)
                if name=='Hair.Plait':
                    mid=np.interp(c,[-240,-162,-110,-59,-12],[101,100,98,88,78])
                    p[:,0]+=(a-mid)*.18
                arch=ramp(56.,104.,c)*ramp(16.,71.,a)*bell(b,-45,65)
                p[:,2]+=arch*7.2
                if name not in ('Hair.Plait','Hair.Binding','Hair.Brush','Hair.Underlay'):
                    p[:,0]+=1.86*np.sin(b*.081+c*.029)*ramp(26,71,abs(a))
                    p[:,1]+=3.*np.sin(a*.144-c*.059)*ramp(-74.,-11.,b)
            elif h.i in (4,5,6):
                # Keep the outer sweep over the temples, leave pupils clear.
                if name in ('Hair.Fringe','Hair.Curl','Hair.Leading','Hair.Separation','Hair.Wisp','Hair.Stray','Hair.Flyaways'):
                    fringe=ramp(-6,19,b)*bell(abs(a),32,18)*bell(c,-1,36)
                    p[:,2]+=fringe*(5.5 if h.i==4 else 10.1 if h.i==5 else 3.7)
                    if h.i==5:
                        p[:,0]+=3.6*np.sin((c+41.)*.06+a*.013)*bell(c,14.,50)*ramp(-15.,19.,b)
                if name!='Hair.Underlay':
                    bank=ramp(32.,77.,abs(a))*ramp(21.,-31.,b)*bell(c,25.,77.)
                    lift=ramp(15.,51.,c)*ramp(15.,51.,abs(a))
                    p[:,0]+=np.sign(a)*bank*(4.6*np.cos(b*.122+c*.093)+4.5)
                    p[:,1]+=np.sin(.13*a+.066*c)*bank*3.9
                    p[:,2]+=np.sin(.101*b+.07*a)*lift*(4.33 if h.i!=6 else 2.7)
                    if h.i==4:
                        p[:,0]+=np.sign(a)*bell(c,-42.,53.)*ramp(-95.,-151.,b)*4.2
                        p[:,2]-=12.*bell(c,-64.,38.)*ramp(-75.,-137.,b)
                    if h.i==5:
                        w=bell(c,19.,48.)*ramp(-22.,12.,b)
                        p[:,0]+=np.sin(.104*c+.03*a)*w*5.2
                        p[:,1]+=np.cos(.111*c+.043*a)*w*3.1
                        p[:,2]+=ramp(21.,39.,abs(a))*bell(c,5.,21.)*ramp(-4.,32.,b)*6.8
            elif h.i==7 and name!='Hair.Underlay':
                tied=name in ('Hair.Gather','Hair.Tucks','Hair.Parted','Hair.Binding','Hair.Crest','Hair.Whorl')
                p[:,1]+=ramp(-117.,-211.,b)*bell(c,51.,132)*(16. if tied else 36.)
                p[:,2]-=ramp(-123.,-172.,b)*bell(c,119.,42.)*17.
                p[:,1]+=6.1*ramp(-117.,-175.,b)*bell(c,56.,49.)
                if name=='Hair.HalfTail':
                    p[:,1]+=ramp(-141.,-198.,b)*bell(c,37.,81.)*6.
                p[:,0]+=7.5*np.sin(.040*c+.022*b)*ramp(-38.,-129.,c)
                edge=bell(a,-3.,29.)*ramp(-1.,24.,b)*bell(c,12.,39.)
                p[:,0]+=edge*(11.5+3.31*np.sin(.055*c))
                p[:,2]+=edge*11.6
                p[:,1]+=edge*9.2
            if h.i==1 and name!='Hair.Underlay':
                at=ramp(-112.,-177.,b)*ramp(98.,11.,c)
                p[:,0]+=at*(4.8*np.sin(b*.053+c*.066)+7.1*np.cos(c*.043))
                p[:,1]+=ramp(-133.,-224.,b)*bell(c,69.,122.)*13.
                p[:,2]+=12.*ramp(-52.,-168.,c)*ramp(-107.,-169.,b)
            if h.i==2 and name!='Hair.Underlay':
                fall=ramp(-11.,-184.,c)
                p[:,0]+=fall*(7.4*np.sin(c*.039+b*.012)+5.6*np.cos(.03*c-.021*b))
                p[:,1]+=fall*(7.1*np.cos(.033*c+a*.06)-6.1*np.sin(.065*c+a*.021))
                p[:,2]-=fall*118.
                p[:,0]+=np.sign(a)*ramp(25.,67.,abs(a))*ramp(7.,-29.,c)*ramp(-40.,1.,b)*8.8
            if name!='Hair.Underlay':
                # Open a sightline from either temple with a broad sweep,
                # transporting the small strokes together with the parent.
                fringe=ramp(-10.,19.,b)*bell(c,1.,39)*ramp(18.,38.,abs(a))
                p[:,2]+=fringe*[6.4,10.2,5.1,3.1,13.,17.6,16.6,5.4][h.i]
                p[:,1]-=ramp(29.,69.,abs(a))*ramp(-29.,14.,b)*bell(c,-2.,28.)*12.6
                # Break up the bottom of the hair mass with irregular,
                # forward and backward changes rather than a rigid arc.
                if h.i in (4,5,6):
                    # Tuck the long, free hooks against the temporal line.
                    trail=ramp(45.,92.,abs(a))*ramp(-71.,-125.,b)*ramp(-3.,68.,c)
                    p[:,0]-=np.sign(a)*trail*8.2
                    p[:,1]+=trail*22.
                    hooks=ramp(57.,85.,abs(a))*ramp(-41.,18.,b)*ramp(54.,13.,c)
                    p[:,0]-=np.sign(a)*hooks*15.1
                    p[:,1]-=hooks*27.
                    fly=bell(abs(a),82.,21.)*bell(b,-107.,58.)*ramp(36.,82.,c)
                    p[:,0]-=np.sign(a)*fly*14.1
                    p[:,1]+=fly*6.
                    p[:,2]-=fly*8.
            if not np.array_equal(q,p):
                moved=h.world(p)
                mesh[j]=(moved,f,vnorm(moved,f))

def mount(h,scalp):
    m=Model(h.i)
    def solid(t,c,r,axis=None,steps=13,stacks=8,power=1.):
        ellipsoid(m,t,np.array(c),np.array(r),axis,steps,stacks,power)
    def line(t,points,width,depth=None,guide=None,steps=13,cols=7):
        tube(m,t,points,width,depth,pole=guide,cols=cols,steps=steps)
    def loop(t,c,n,r,w,ratio=1.):
        torus(m,t,c,unit(n),r,w,ratio,steps=22,cols=7)
    def drop(origin,length,radius,tone='Jade'):
        solid('Gold',origin+Z*.75,[2.,2.,1.4])
        line('Bronze',[origin,origin-length*.24*Z],1.1,steps=3)
        solid(tone,origin-length*.57*Z,(radius,radius*.87,length*.43),steps=17,stacks=15,power=.89)
        solid('Glass',origin-length*.52*Z+unit(X+Y)*radius*.91,(.74,.74,length*.18),steps=8,stacks=6)
    def chain(origin,end,beads=3):
        line('Gold',[origin,end],.68,steps=4)
        for i in range(beads):
            t=(i+1)/(beads+1)
            solid('Pearl' if i%2==0 else 'Gold',origin*(1-t)+end*t,(1.95,1.95,2.18),steps=10)
    if h.i in (0,2,4,7):
        for side in (1,-1):
            if (h.i==7 and side<0) or (h.i==4 and side>0):continue
            # Use the lowest measured point of the outward ear lobe. The
            # head dimensions vary, including where the ear meets the jaw.
            skull=(scalp[0]-h.o)/h.scale
            mask=(skull[:,0]*side>67.)&(skull[:,1]<-36.)&(skull[:,1]>-101.)&(skull[:,2]<2.)&(skull[:,2]>-56.)
            ear=skull[mask]
            if len(ear):
                low=ear[ear[:,2]<ear[:,2].min()+7.5]
                root=np.median(low,0)+P(side*1.2,.5,.64)
            else:root=P(side*72,-62.,-32.)
            if h.i==4:
                root+=np.array([-.5,-.3,1.])
                solid('Silver',root,[3.2,3.4,3.2])
                solid('Pearl',root+np.array([-1.,2.,1.4]),[1.6,1.6,1.6])
                continue
            axis=unit(np.array([side*.79,.62,0.]))
            tip=root+np.array([side*2.6,8.3 if h.i==0 else 4.,-12.])
            loop('Gold',root-Z*3.,axis,4.8,.89,1.23)
            solid('Light',root,[1.6]*3)
            chain(root-5*Z,tip,1)
            if h.i==7:
                loop('Gold',tip,axis,4.3,.9)
                top=tip-12.5*Z
                chain(tip-4*Z,top,1)
                solid('Light',top+Z*1.2,[3.4,3.1,3.2])
                for j in range(15):
                    alpha=2*np.pi*j/15.
                    d=np.array([np.cos(alpha),np.sin(alpha),0.])
                    line('Light' if j%3 else 'Gold',[top,top-7*Z+2*d,top-(25+1.6*np.sin(j))*Z+5.9*d],
                         [1.13,.95,.48],steps=8,cols=5)
            else:drop(tip,21.6 if h.i==0 else 18.6,5.3 if h.i==0 else 4.9)
    # The fixing locations are expressed relative to the eye line. Use the
    # generated crown to seat an anchor on the outermost nearby lock.
    def anchor(guess,axis,reach):
        q=np.asarray(guess,float);n=unit(axis)
        layers=[(v-h.o)/h.scale for name,blocks in h.model.mesh.items()
                 if name not in ('Hair.Wisp','Hair.Stray','Hair.Flyaways','Hair.Ribbon') for v,_,_ in blocks]
        cloud=np.vstack(layers)
        d=cloud-q;depth=d@n
        span=np.linalg.norm(d-depth[:,None]*n,axis=1)
        candidates=depth[(span<reach)&(abs(depth)<36.)]
        return q+n*((np.percentile(candidates,99.5) if len(candidates) else 0.)+1.8)
    if h.i==0:
        n=unit(np.array([.87,.49,.11]))
        at=anchor([84,-19,58],n,18.)+n*2.2
        v=unit(np.array([-.57,.76,-.36]));w=unit(np.cross(v,n))
        line('Bronze',[at-n*27,at],2.55,steps=5)
        solid('Jade',at,(24.8,7.8,2.95),(v,w,n),24,14,.48)
        for sign in (-1,1):
            line('Gold',[at+sign*w*6.9+n*1.5+v*k for k in (-21.,0.,21.)],.9)
        for off in (-16.,15.):
            solid('Gold',at+n*2.2+off*v,(2.,2.,1.9))
        line('Light',[at+n*3.3+v*k+2.7*w*np.sin(.34*k) for k in np.linspace(-13,13,15)],.78)
        for k in [-9.,1.,11.]:loop('Gold',at+v*k+n*3.5,n,2.74,.66)
        drop(at+v*15-Z*6,10.,2.25)
    if h.i==1:
        n=unit(np.array([.76,.65,.11]));at=anchor([48.,-116.,113.],n,9.)
        along=unit(np.array([-.66,.73,.13]));up=unit(np.cross(n,along))
        # Swallow clasp. A swept pair of wings, forked tail and red glass.
        shaft=h.model.combined(['Hair.Binding'])[0].mean(axis=0)
        line('Bronze',[(shaft-h.o)/h.scale,at],2.6,steps=5)
        solid('Gold',at,(12.,3.8,4.),(along,up,n),20,9)
        solid('Light',at+9*along+1.3*up,(4.8,4.9,4.1))
        for sign in (1,-1):
            for j in range(4):
                tip=at-(12+j*3.6)*along+sign*(19-j*3.6)*up
                line('Light' if j%2 else 'Gold',[at+along*5,at-3*along+up*sign*6.5,tip],
                    [2.8,3.16,.16],[1.5,1.8,.35],n,steps=13)
            line('Gold',[at-6*along,at-15*along,at-24*along+sign*up*6.7],[2.9,1.8,.22],steps=8)
        solid('Garnet',at+along*10+n*3.9+up*2.,[1.52]*3)
        chain(at-4*along,at-4*along-17*Z)
        drop(at-4*along-17*Z,12.,3.1,'Garnet')
    if h.i==2:
        n=unit(np.array([.69,.71,.14]))
        centre=anchor([74.,-12.,54.],n,6.)
        e=unit(np.cross(n,Z));up=unit(np.cross(e,n))
        for i,ang in enumerate([.19,1.62,2.99,4.11,5.3]):
            radial=e*np.cos(ang)+up*np.sin(ang)
            width=unit(np.cross(n,radial))
            mid=centre+radial*(9.8 if i<3 else 8.3)+n*(3 if i<3 else 5.4)
            solid('Petal' if i<3 else 'Lip',mid,(7.8,10.8,2.3),(width,unit(radial+n*.24),unit(n-radial*.24)),20,12)
            line('Pearl',[centre+n*7,mid+n*2.2,mid+radial*8+n*3.], [.76,.55,.08],steps=8)
        solid('Stamen',centre+n*8.,[4.8,4.7,3.2])
        line('Gold',[centre,centre+e*9-up*12,centre+e*19-up*19],.99)
        solid('Petal',centre+e*19-up*19,[3.,3.,5.])
        # Comb and pearl drop are seated at the wrapped bun.
        root=(h.model.combined(['Hair.Knot'])[0].mean(0)-h.o)/h.scale
        tip=root+P(84,25,4)
        line('Gold',[root-X*18,tip],[2.3,1.7],steps=4)
        for j in range(3):
            at=tip-X*12*j+P(0,-j*2.7,2.22*np.sin(j*1.4))
            solid('Jade',at,(10.2,3.5,6.3),steps=18,power=.91)
            loop('Gold',at+Y*3.1,Y,4.5,.72,.83)
            solid('Light',at+Y*3.36,[1.85]*3)
        chain(tip-Z*4,tip-Z*33,4)
        drop(tip-Z*33,12.,3.1,'Pearl')
    if h.i==7:
        root=(h.model.combined(['Hair.Binding'])[0].mean(0)-h.o)/h.scale
        base=root+P(27,15,17)
        axis=unit(P(.81,.59,.16))
        cross=unit(np.cross(axis,Z))
        for j in (-1.,0.,1.):
            seat=base+cross*15*j
            points=[seat-11*cross,seat+Z*16,seat+11*cross,seat-Z*10.,seat-11*cross]
            line('Gold',points,1.52,steps=25)
            solid('Light',seat+axis*1.8,[3.9,4.4,5.2],steps=10,stacks=7)
            solid('Garnet',seat+axis*4.3,[2.5,2.55,3.4],steps=10,stacks=8)
        for s in [-1,1]:
            line('Gold',[root+X*16,base,base+P(s*15,1,8),base+Z*31,base+Z*8],[2.1,2.,1.4,2.1,1.2],steps=21)
            path=[base,base+P(28,8,-20),base+P(44,6,-65),base+P(52+6*s,-18,-130),base+P(64+s*15,-26,-208)]
            line('Gold',path,1.,steps=49)
            for pt in path[1:]:solid('Light',pt,(2.6,2.6,4.1),steps=8,stacks=6,power=1.6)
    for key in m.mesh:
        v,f,n=m.combined([key])
        h.model.add('Hair.Fitting.'+key,h.world(v),f,unit(n/h.scale))
