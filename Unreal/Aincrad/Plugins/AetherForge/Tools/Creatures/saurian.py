"""AetherForge monster recipe, millimetres, +Y forward. The same volume
and sweep surfaces are also used for the two quadruped giants."""
from dataclasses import dataclass
from pathlib import Path
import sys
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Giants'))
from forms import Sculpture,Volume,normal,P,unit,rot,smooth,skew,x,y,z,pi

@dataclass(frozen=True)
class Card:
    height: float = 1950.
    chest: float = 1.
    reach: float = 1.
    muzzle: float = 1.
    horn: float = 1.
    tail: float = 1.
    plates: int = 5
    seed: int = 711
    side: int = -1
    running: bool = False

    def __post_init__(self):
        if not (740<=self.height<=22000 and .82<=self.chest<=1.25 and .75<=self.reach<=1.35 and
                .72<=self.muzzle<=1.36 and .25<=self.horn<=1.6 and .64<=self.tail<=1.45 and
                3<=self.plates<=9 and self.side in (-1,1)):
            raise ValueError('Limits for a balanced biped were exceeded')

    def arms(self,s):
        return tuple(P(s*(205*self.chest+offset*self.reach),a,b) for offset,a,b in
                     ((0,0,1557),(293,0,1561),(500,0,1567),(607,5,1561)))

    def legs(self,s):
        return (P(118*s,-12,982),P(208*s,26,588),P(226*s,-76,194),P(235*s,70,65))

    def centreline(self):
        path=np.array([[0,-60,931],[7,-141,779],[48,-285,491],
                       [196,-498,259],[430,-760,126],[701,-1018,82],
                       [895,-1262,62],[1056,-1375,38]],float)
        path[:,0]*=self.side*self.tail
        path[:,1]=-60+(path[:,1]+60)*self.tail
        return path

    def scale(self,v):
        return np.asarray(v)*(self.height/1950.)*.001

class Saurian(Sculpture):
    def __init__(self,card,near):
        super().__init__('M02',card)
        self.near=near
        self.charts=[]
        self.tail=card.centreline()
        self.make_body()
        self.surface_index()
        self.make_head()
        self.make_tail()
        self.make_gear()

    def make_body(self):
        c=self.card
        extent=1100*c.reach+130
        field=Volume(((-extent,-300,-34),(extent,492,1990)),4.75 if self.near else 8.4)
        p,m=field.pad,field.muscle
        # The sternum sits in front of the spine. Abdominal and shoulder
        # masses are fused to the thorax before extracting the skin.
        p((0,-16,1000),(189,143,164),39,power=2.35)
        p((0,0,1216),(152*c.chest,125,270),56,power=2.1)
        p((0,-4,1436),(223*c.chest,162,211),50,power=2.03)
        p((0,-35,1548),(174*c.chest,132,105),44)
        p((0,-49,1685),(96,104,211),54,power=2.32)
        p((0,14,1691),(84,81,154),49)
        p((0,45,1748),(81,86,81),33,power=2.15)
        m(P(0,46,1662),P(0,119,1755),67,50,27)
        for s in [-1,1]:
            shoulder,elbow,wrist,hand=c.arms(s)
            p((95*s*c.chest,88,1518),(108*c.chest,99,91),31,rot(-.12,.127*s,0),power=2.22)
            m(P(18*s,117,1577),P(185*s*c.chest,81,1610),26,42,14)
            m(P(51*s,-94,1494),P(21*s,-152,1562),35,47,25)
            p((135*s*c.chest,-91,1484),(109,91,133),20,rot(0,.29*s,0))
            m(P(57*s,-106,1360),P(203*s*c.chest,-84,1565),65,52,23)
            for j in range(3):
                m(P(86*s,98,1271+j*45),P((153+j*11)*s,80,1363+j*46),31,32,13)
            m(P(53*s,7,1640),shoulder,54,59,27)
            for i in range(3):
                p((49*s,131-i*7,1385-65*i),(52,42,45),16,power=2.32)
            p(shoulder+z*21,(118,108,85),17,rot(0,-.16*s,0))
            m(shoulder+P(63*s,45,29),elbow+P(-42*s,17,11),53,43,16)
            m(shoulder,elbow,59,61,18)
            m(shoulder+P(62*s,34,-27),elbow+P(-9*s,17,-19),47,65,16)
            m(shoulder+P(41*s,-22,12),elbow+P(-42*s,-28,18),55,54,20)
            p(elbow,(57,62,54),24)
            m(elbow,wrist,47,48,17)
            m(elbow+P(22*s,-3,9),wrist-P(s*63,0,0),59,56,17)
            m(wrist,hand,43,37,26)
            p(hand,(72,50,44),20,power=2.31)
            hip,knee,hock,palm=c.legs(s)
            p(hip,(115,136,136),42)
            m(hip,knee,89,99,37)
            m(hip+P(26*s,19,0),knee+P(8*s,30,55),88,74,20)
            p(knee,(74,81,102),31)
            p(knee+P(2*s,63,4),(56,32,63),22,power=2.32)
            m(knee+P(24*s,42,-40),hock+P(-4*s,42,50),40,33,21)
            m(knee,hock,61,64,36)
            m(knee-P(s*6,65,77),hock+P(0,13,36),59,51,22)
            p(hock,(64,78,74),32)
            m(hock+z*6,palm,56,61,34)
            m(hock+P(0,36,44),palm+P(0,27,-4),45,53,27)
            m(hock+P(0,42,15),palm+P(0,91,-7),40,41,23)
            p(palm,(82,104,61),21,power=2.04)
        # The cranial mass, jaw, nostrils and recessed sockets use a
        # continuous surface. Eye gloss and the keratin plates stay separate.
        p((0,-3,1854),(103,134,96),27,power=2.23)
        p((0,79,1829),(91,154,74),29,power=2.27)
        d=172*c.muzzle
        p((0,131+.45*d,1821),(77,d*.78,48),23,rot(-.114,0,0),power=2.3)
        p((0,117+.97*d,1805),(60,47,38),14,power=2.56)
        p((0,78,1777),(92,147,53),26)
        p((0,115+.49*d,1773),(63,.867*d,38),18,power=2.38)
        for s in [-1,1]:
            p((s*62,61,1813),(46,84,62),26)
            # Sloped orbital bar leads into the nasal bridge. Its underside
            # shields a forward-facing eye rather than a lateral sphere.
            p((s*57,101,1899),(35,94,24),12,rot(-.228,0,.37*s))
            m(P(s*12,175,1866),P(s*11,37,1927),22,28,17)
            p((s*61,153,1865),(35,42,27),8,rot(0,0,-.64*s),carve=True)
            p((s*42,130+d,1827),(12,21,11),5,carve=True)
        def skin(v,n):
            # Give the chest and the upper back different scale pitches.
            a,b,h=v.T
            body=smooth(1700,1280,h)*smooth(600,900,h)
            rough=np.sin(a*.24+np.cos(h*.31))*np.sin(h*.35+.11*b)*(.44+.21*body)
            # Project grooves with local thickness, without cutting through the skin.
            belly=smooth(128,163,b)*smooth(1165,1210,h)*smooth(1628,1550,h)
            cleft=4.4*np.exp(-(a/6.7)**2)*belly+3.9*np.exp(-(a/10.)**2)*smooth(-105,-143,b)*body
            return v+n*(rough-cleft)[:,None]
        field.finish(self,'Hide','hide','body',skin,.55)
        for s in [-1,1]:
            palm=c.legs(s)[-1]
            for j in range(3):
                delta=(j-1)
                sign=s*delta
                root=palm+P(39*sign,-41,36)
                ball=palm+P(53*sign,47,-5)
                mid=palm+P(78*sign,129-abs(delta)*17,-25)
                tip=palm+P(99*sign,195-abs(delta)*21+delta*5,-30)
                self.path('Toe',[root,ball,mid,tip],[(38,40),(39,39),(33,31),(26,25)],'toe','toe',
                          n=24,steps=24,guide=z,rough=.017,rings=.049)
                self.path('Claw',[tip-y*20,tip+P(7*sign,14,9),tip+P(21*sign,50,-7),tip+P(27*sign,61,-32)],
                          [18,23,9,1.3],'claw','toe',n=18,steps=18,guide=x,flute=.047)
                for j in range(3):
                    at=mid*(1.-j*.29)+tip*(j*.29)
                    self.path('Toe shield',[at-x*23+z*11,at+z*(32-j*1.3),at+x*23+z*11],
                              [3.8,5.8,3.8],'rim','toe',n=7,steps=9,guide=y)
            palm=c.arms(s)[-1]
            for j in range(5):
                off,span,tilt,drop=[(32,58,67,-90),(18,123,35,52),(0,164,11,11),(-19,144,-24,-37),(-34,110,-63,-70)][j]
                a=palm+P(29*s,off,(2-j)*5)
                b=palm+P(span*.63*s,tilt,drop*.6+9)
                tip=palm+P(span*s,tilt*1.3,drop)
                self.path('Finger',[a,b,tip],[22 if j else 26,16,12],'finger','finger',n=16,steps=10,rough=.02)
                self.path('Nail',[tip-10*unit(tip-b),tip+P(10*s,0,-1),tip+P(29*s,0,-14)],[13,10,1.2],
                          'claw','finger',n=12,steps=9)
    def surface_index(self):
        from scipy.spatial import cKDTree
        skin=next(items[0][0] for (name,*_),items in self.parts.items() if name=='Hide')
        self.chart={}
        for axis,sign in [(0,1),(1,1),(1,-1)]:
            group=skin[(skin[:,axis]*sign>0)&(skin[:,2]>=1190)]
            self.chart[axis,sign]=(group,cKDTree(group[:,[1-axis,2]]))
    def contour(self,axis,sign,a,h):
        group,tree=self.chart[axis,sign]
        query=np.stack(np.broadcast_arrays(a,h),axis=-1)
        dist,index=tree.query(query,k=7)
        weight=1./np.maximum(.1,dist)**2
        return np.sum(weight*group[index,axis],axis=-1)/np.sum(weight,axis=-1)

    def make_head(self):
        c=self.card
        for s in [-1,1]:
            eye=P(s*59,155,1865)
            gaze=unit(P(s*.51,.86,.031))
            across=unit(P(s*.86,-.51,0.))
            basis=np.column_stack((across,gaze,z))
            self.lump('Orbit',eye,(34,23,23),'dark','head',n=30,m=18,R=basis)
            self.lump('Iris',eye+gaze*15,(15,11,15.7),'amber','head',n=30,m=18,R=basis)
            self.lump('Pupil',eye+gaze*24,(5.1,3.5,13.6),'pupil','head',n=24,m=16,R=basis,pow=1.37)
            self.lump('Glint',eye+gaze*26+z*6-across*4,(2.8,2.7,2.7),'light','head',n=14,m=10)
            for sign in (-1,1):
                t=np.linspace(-1.,1.,33)
                q=eye+34*t[:,None]*across+(14*t+sign*(14.7 if sign==1 else 18)*(1-t*t))[:,None]*z
                q+=gaze*(11+5*(1-t*t))[:,None]
                self.path('Lid',q,[3.4,6 if sign==-1 else 8,3.2],'rim' if sign<0 else 'hide','head',n=12)
                self.path('Lid edge',q+gaze*4.-sign*z*3.6,[.8,1.65,.8],'dark','head',n=8)
            self.path('Brow keel',[eye-across*36+gaze*14-z*9,eye+z*21+gaze*15,eye+across*41+z*33-y*28,
                       eye+across*40+z*48-y*68],[(5,8),(13,13),(10,12),(3,5)],'hide','head',n=20,steps=22,guide=gaze,rings=.031)
            base=P(s*83,-23,1895)
            self.path('Horn',[base,base+P(28*s,-44,18)*c.horn,base+P(54*s,-120,28)*c.horn,
                         base+P(55*s,-177,49)*c.horn],[28,30,13,1.1],'ivory','head',n=22,steps=26,guide=z,rings=.06)
            self.lump('Nostril',P(42*s,132+172*c.muzzle,1824),(8.6,13.8,7.5),'dark','head',R=rot(0,.41*s,-.2*s))
        # An articulated jaw seam and short labial plates, projected onto
        # the cheek instead of floating beside the wedge-shaped muzzle.
        a=np.linspace(0,1,72)
        b=86+(47+172*c.muzzle)*a
        h=1799-18.7*np.sin(a*pi*.45)-4.5*np.sin(a*pi*2)
        left=self.contour(0,1,b,h)
        for side in [-1,1]:
            for off,thick,tone in [(0,4.1,'dark'),(-6,3.8,'lip')]:
                line=np.stack([side*(left+1),b,h+off],axis=1)
                self.path('Mouth',line,[1,thick,thick,1.6],tone,'jaw',n=9,guide=z)
        across=np.linspace(-left[-1],left[-1],58)
        for off,tone in [(0,'dark'),(-5,'lip')]:
            level=h[-1]+off+2.1*np.cos(across*.033)
            front=self.contour(1,1,across,level)
            self.path('Mouth',np.stack([across,front,level],axis=1),3.7,tone,'jaw',n=10,guide=z)
        # Broad keeled plates with a curved central rib. The veins are
        # computed from the same surface, even at its tapered tip.
        for i in range(c.plates):
            t=i/(c.plates-1)
            start=P(0,np.interp(t,[0,.25,.5,.75,1],[102,-31,-116,-127,-134]),
                      np.interp(t,[0,.25,.5,.75,1],[1926,1932,1903,1828,1743]))
            d=unit(P(0,-.96-.81*t,1.-2.51*t))
            out=unit(np.cross(d,x))
            length=122.-12*t
            def section(u,angle):
                u,angle=np.broadcast_arrays(u,angle)
                f=np.interp(u,[0,.12,.39,.66,.88,1],[.38,.71,1.,.78,.32,.019])
                along=(u*length-14.)[...,None]*d
                across=(np.cos(angle)*(36.-4.3*t)*f)[...,None]*x
                deep=skew(np.sin(angle),.747)*f*(25.-2*t)
                ridge=4.8*(1.-abs(np.cos(angle)))**6*f*np.sin(angle)
                arch=(5.1*np.sin(3.1*u)+deep+ridge)[...,None]*out
                return start+along+across+arch
            u=np.linspace(0,1,31)[:,None];a=np.linspace(0,2*pi,32,endpoint=False)[None,:]
            self.lathe('Crest',section(u,a),'copper','crest')
            for side in [-1,1]:
                for face in [-1,1]:
                    for j in range(4):
                        t0=np.linspace(0,1,11)
                        q=section(.102+j*.158+t0*.209,face*pi*.5+side*t0*1.42)
                        self.path('Vein',q,[1.7,2.1,.84],'rust','crest',n=7)
                pts=section(np.linspace(.031,.991,23),side*pi*.5)
                self.path('Spine ridge',pts,[3.1,3.7,.46],'rust','crest',n=9,guide=x)
        for i in range(8):
            u=np.linspace(-1.,1.,34)
            w=55.+4.3*i
            level=1710-i*17.+18*u*u
            b=self.contour(1,1,u*w,level)
            self.path('Throat',np.stack([u*w,b+.52,level],axis=1),[.47,1.64,.5],'line','neck',n=8,guide=y)
        for i in range(5):
            u=np.linspace(-1.,1.,57);line=1447-i*63.+11.*u*u
            a=u*(138-i*8.);b=self.contour(1,1,a,line)
            self.path('Ventral scute',np.stack([a,b+1,line],axis=-1),[.5,2.2,.45],
                      'line','spine' if i>1 else 'chest',n=8,guide=y)

        h=np.linspace(1219,1594,92)
        b=self.contour(1,1,np.zeros_like(h),h)
        self.path('Keel',np.stack([0*h,b+.72,h],axis=1),[1.,2.2,1.1],'line','chest',n=8,guide=y)
    def make_tail(self):
        q=self.tail
        self.path('Tail',q,[(131,116),(123,119),(104,111),(88,91),(66,64),(51,41),(30,24),(2.6,3.)],
                  'tail','tail',n=52 if self.near else 27,steps=221 if self.near else 111,guide=x,rough=.023,rings=.015)
    def panel(self,name,face,thick,material,bone):
        # Close the underside and four rims of a shaped leather or linen cut.
        r,c=face.shape[:2]
        n=unit(np.cross(np.gradient(face,axis=0),np.gradient(face,axis=1)))
        offset=thick*.5*n
        vertices=np.vstack([(face+offset).reshape(-1,3),(face-offset).reshape(-1,3)])
        index=np.arange(r*c).reshape(r,c)
        a=index[:-1,:-1].ravel()
        f=np.vstack([np.stack([a,a+c,a+1],1),np.stack([a+1,a+c,a+c+1],1)])
        loop=np.r_[index[:,0],index[-1,1:],index[-2::-1,-1],index[0,-2:0:-1]]
        prev=np.roll(loop,-1);k=r*c
        faces=np.vstack((f,f[:,::-1]+k,np.stack([prev,loop,loop+k],1),np.stack([prev,loop+k,prev+k],1)))
        self.add(name,vertices,faces,material,bone)
    def make_gear(self):
        from clearance import Clearance
        c=self.card
        skin=next(items[0][0] for (name,*_),items in self.parts.items() if name=='Hide')
        fitting=Clearance(c,skin)
        def sewing(name,points,radius=2.5,shade='gilt',bone='belt'):
            self.path(name,points,radius,shade,bone,n=9)
        def bound(name,grid,normal,bone='belt',edge=(0,1,2),width=9.5):
            # Distances on the cloth itself, not row numbers: the same double
            # welt survives a lower sampling density in the overview.
            for k in edge:
                q,n,later=((grid[-1],normal[-1],grid[-2]),(grid[:,0],normal[:,0],grid[:,1]),
                           (grid[:,-1],normal[:,-1],grid[:,-2]),(grid[0],normal[0],grid[1]))[k]
                sewing(name+' piping',q,3.8,'welt',bone)
                up=unit(later-q)
                sewing(name+' gilt',q+n*3.6+up*width,2.25,'thread',bone)
        def radius(ang,h,layer):
            u=np.clip((1190-h)/558.,0.,1.13)
            freq=ang*11.1+u*.17+.62*np.sin(ang*3.1+u*.7)
            pleat=(14.6*np.cos(freq)+6.5*np.cos(ang*20.-u*1.65)+5.*np.sin(ang*5.1+.86))*u**.72
            w=176+166*u+32*np.sin(pi*u)+pleat+layer*smooth(0.,.27,u)
            d=148+87*u+22*np.sin(pi*u)+pleat+layer*smooth(0.,.27,u)
            raw=np.stack(np.broadcast_arrays(w*np.sin(ang),d*np.cos(ang),h),axis=-1)
            return fitting.wrap(raw,h,layer)
        # One continuous support under the three overlapping wrap layers
        # and the tail vent transports their facings and seam lines too.
        angle=np.linspace(0.,2*pi,12,endpoint=False)[None,:]
        drop=np.linspace(1185.,556.,7)[:,None]
        self.charts.append(('wrap','belt',radius(angle,drop,2.),.027,True,False))
        for s in (-1,1):
            for j in range(3):
                u=np.linspace(0,1,42 if self.near else 24)[:,None]
                t=np.linspace(0,1,52 if self.near else 29)[None,:]
                # Direction of the diagonal edge and weight of the pleats.
                if j==0:
                    first=-.47+.52*u**1.61 if s==-1 else -.29+.65*u**1.16
                    last=2.94-.29*u
                    edge=622.+91.*t+29.*np.cos(5.4*t+.24)+14.*np.sin(t*5.9+.21)
                    if s==1:edge+=19.*(1.-t)**2
                    layer=2.+8.*(1.-s)*(1.-t)**4
                elif j==1:
                    first=.21+.21*u**1.5 if s==-1 else .27+.52*u
                    last=2.44-.23*u
                    edge=725.+123.*(1.-t)**2+63.*t-17.*np.sin(4.24*t)
                    if s>0:edge+=49.*(1.-t)
                    layer=17.
                else:
                    first=-.44+.52*u**1.42 if s==-1 else -.32+.92*u
                    last=2.87-.078*u
                    edge=1111.-346.*np.minimum(1.,t*1.07)+32.*np.sin(4.8*t)
                    if s>0:edge=1078.-261.*np.minimum(1.,t*1.1)+16.*np.sin(t*5.)
                    layer=34.+7.*(1.-s)*(1.-t)**3
                ang=(first+(last-first)*t)*s
                h=1185+(edge-1185)*u
                pts=radius(ang,h,layer)
                surf=np.stack([np.sin(ang),np.cos(ang),np.zeros_like(ang)],-1)
                tag=['Wrap','Apron','Overlap'][j]
                self.panel(tag,pts,6,'weave' if j!=2 else 'cloth','belt')
                bound(tag,pts,surf,width=12.)
        # Rear vent over a separate tail opening at all levels.
        a=np.linspace(-.49,.49,25)[None,:];u=np.linspace(0,1,23)[:,None]
        flap=radius(pi+a,1182-(289+44*a)*u,42.)
        norm=np.stack(np.broadcast_arrays(-np.sin(a),-np.cos(a),0.*u),-1)
        self.panel('Rear vent',flap,7,'weave','belt')
        bound('Vent',flap,norm,width=12.)
        # A rounded single belt with a turned edge and an inner lip.
        a=np.linspace(0.,2*pi,92,endpoint=False)
        rings=[]
        for h,w,d in [(1147,218,194),(1154,224,198),(1168,220,195),(1216,209,186),(1237,204,181),
                      (1244,199,176),(1249,187,168)]:
            rings.append(fitting.waist(np.stack([w*np.sin(a),d*np.cos(a),h+3.1*np.cos(3*a)],1)))
        self.charts.append(('waist','belt',np.asarray(rings)[::-2,::11],.002,True,True))
        # A strap is an annulus. A capped solid crosses the entire limb
        # at each end even if its visible exterior has perfect clearance.
        def closed_band(tag,outer,inner,tone,bone):
            self.lathe(tag,np.concatenate([outer,inner[::-1],outer[:1]]),tone,bone,cap=False)
        closed_band('Belt',np.asarray(rings),np.asarray(rings)*[.954,.942,1.],'leather','belt')
        for k in [1,5]:
            line=rings[k]
            sewing('Turned edge',np.vstack([line,line[0]]),3.2,'welt','belt')
            line=line+np.array([0.,0.,9. if k==1 else -9.])
            sewing('Saddle stitching',np.vstack([line,line[0]]),1.43,'thread','belt')
        self.lump('Buckle',P(0,198,1196),(60,13,42),'gilt','belt',n=36)
        self.lump('Plate',P(0,209,1196),(51,10,35),'brass','belt',n=34)
        self.torus('Buckle piping',P(0,213,1196),(34,50),2.7,'gilt','belt',y,39)
        for j in range(19):
            theta=j*(2*pi/19.)
            if j==0:continue
            at=P(215*np.sin(theta),192*np.cos(theta),1193+2.*np.cos(theta*3.))
            self.lump('Belt hole',at,(5.1,5.1,5.2),'dark','belt',n=12,m=8)
            if j%3==0 or j in [8,11]:
                self.lump('Belt stud',at+P(np.sin(theta),np.cos(theta),0)*3.5,(6.8,6.8,6.8),'brass','belt',n=12,m=8)
        for s in [-1,1]:
            self.lump('Buckle stud',P(37*s,218,1196),(4.2,3.8,4.2),'gilt','belt',n=12,m=8)
            # Long tapered keepers are curved round the belt and continue on
            # to the hip instead of ending as rectangular floating blocks.
            at=P(s*128,158,1161)
            n=unit(P(s*.57,.81,0));up=unit(P(-s*.82,.57,0))
            u=np.linspace(0,1,21)[:,None];v=np.linspace(-1.,1.,9)[None,:]
            q=at+z*(82-161*u+10*v*v*u**6)[...,None]+n*(2.+u*38.)[...,None]+up*(19.1*v-8.*u)[...,None]
            self.charts.append(('waist','belt',q[[0,7,14,20]][:,[0,3,5,8]],.0035,False,True))
            self.panel('Loop',q,13,'leather','belt')
            bound('Keeper',q,np.broadcast_to(n,q.shape),width=4.8)
            for place in [3,10,17]:self.lump('Rivet',q[place,4]+n*8.,(4.4,4.4,4.6),'brass','belt',n=10,m=8)
        # Sample the anterior and posterior chest outlines from the actual
        # generated skin. Both straps have thickness and wrap over the shoulder.
        from scipy.spatial import cKDTree
        skin=next(items[0][0] for (name,*_),items in self.parts.items() if name=='Hide')
        ends=[]
        for side in (-1.,1.):
            patch=skin[(abs(skin[:,0])<239)&(skin[:,1]*side>0)&(skin[:,2]>1190)&(skin[:,2]<1666)]
            tree=cKDTree(patch[:,[0,2]])
            u=np.linspace(0,1,82)[:,None]
            v=np.linspace(-1,1,11)[None,:]
            xx=(149-304*u)*c.chest+19*v
            zz=1311+311*u+20*v
            _,index=tree.query(np.stack([xx,zz],axis=-1),k=7)
            yy=side*(np.max(patch[index,1]*side,axis=2)+12)
            from scipy.ndimage import gaussian_filter
            yy=side*np.maximum(side*yy,fitting.front[int(side>0)](xx,zz))
            yy=gaussian_filter(yy,(2.1,1.55))
            # A tensioned strap bridges shallow hollows under the sternum.
            # It never floats at the buckle or dips into the pectoral ridge.
            for _ in range(22):
                spread=side*yy
                spread[1:-1]=np.maximum(spread[1:-1],(spread[:-2]+spread[2:])*.5-.18)
                yy=side*spread
            pts=np.stack([xx,yy,zz],axis=2)
            ends.append((pts[0],pts[-1]))
            self.charts.append(('sling','chest',pts[::27][:,[0,3,7,10]],.004,False,True))
            self.panel('Sling',pts,10,'leather','chest')
            for line in (pts[:,0],pts[:,-1]):sewing('Sling piping',line,2.7,'welt','chest')
            for line in (pts[:,1],pts[:,-2]):sewing('Sling stitch',line+side*y*5.6,1.1,'thread','chest')
            if side>0:
                clasp=pts[51,5]+y*17
                self.lump('Clasp',clasp,(43,14,42),'brass','chest',n=35)
                self.torus('Bezel',clasp+8*y,(33,34),5,'gilt','chest',y,40)
                self.torus('Stone seat',clasp+14*y,(22,21),2.3,'gilt','chest',y,30)
                self.lump('Jewel',clasp+16*y,(13,6.8,22),'azure','chest',n=8,m=7,pow=1.9)
                for i in range(13):
                    ang=i*2*pi/13.
                    self.lump('Clasp filigree',clasp+P(np.cos(ang)*27,14,np.sin(ang)*27),(2.5,2.5,2.5),'gilt','chest',n=9,m=6)
                for a,b in [(19,26),(36,44)]:
                    q=pts[[a,a,b,b,a],[0,-1,-1,0,0]]+y*8
                    sewing('Slider',q,3.4,'brass','chest')
                    for off in [a,b]:self.lump('Harness rivet',pts[off,5]+y*6,(3.8,4.,3.8),'gilt','chest',n=9,m=6)
        for j in range(2):
            a,b=ends[0][j],ends[1][j]
            u=np.linspace(0.,1.,31)[:,None,None]
            bridge=a*(1-u)+b*u+np.sin(pi*u)*(P(33.,0,-39.) if not j else P(0,0,31.))
            if j:
                bridge[...,2]=np.maximum(bridge[...,2],fitting.shoulder(bridge[...,0],bridge[...,1]))
            else:
                bridge[...,0]=np.maximum(bridge[...,0],fitting.side(bridge[...,1],bridge[...,2]))
            self.charts.append(('sling','chest',bridge[::10][:,[0,3,7,10]],.0035,False,True))
            self.panel('Sling return',bridge,9,'leather','chest')
            for line in (bridge[:,0],bridge[:,-1]):sewing('Sling piping',line,2.7,'welt','chest')
        for s in (-1,1):
            shoulder,elbow,wrist,hand=c.arms(s)
            start=elbow+(wrist-elbow)*.105
            end=wrist+(hand-wrist)*.326
            measure=fitting.section('wrist',s,start,end)
            def fore(t,ang,depth=0.):
                origin=start+(end-start)*np.asarray(t)[...,None]
                r=66.5-22.*t+7.1*np.sin(pi*t)
                base=origin+np.stack(np.broadcast_arrays((np.cos(ang)*3.-5.)*s,r*np.cos(ang),(r+4.)*np.sin(ang)),-1)
                return measure(base,depth)
            t=np.linspace(0,1,19)[:,None]
            a=np.linspace(0,2*pi,44,endpoint=False)[None,:]
            cuff=fore(t,a)
            self.charts.append(('wrist','wrist',cuff[::6,::8],.0028,True,True))
            # Rolled ends turn under and close against the actual wrist.
            closed_band('Vambrace',cuff,fore(t,a,-6.),'leather','wrist')
            # Rolled elbow and wrist hems, overlaid piece extending over
            # the back of the hand, collared straps and studded keepers.
            for q in [0.,1.]:
                line=fore(q,np.linspace(0,2*pi,50),1.3)
                sewing('Turnback',line,4.2,'welt','wrist')
            for j in (0,1):
                t=np.linspace(0,1,25)[:,None]
                a=np.linspace(-.07+j*.15,2.44-j*.28,25)[None,:]
                u=.12*j-.072*np.sin(a)+(.976-.086*j)*t+.036*t*np.sin(3*a)
                grid=fore(u,a,7.+j*9.)
                norm=np.stack(np.broadcast_arrays(0.*u,np.cos(a),np.sin(a)),-1)
                self.panel('Wrist guard',grid,8,'leather' if j==0 else 'russet','wrist')
                bound('Guard',grid,norm,'wrist',(0,1,2,3),6.)
            def thickness(a):
                # The band rides over two knuckle plates on the dorsal
                # side only. On the underside it closes against the shell.
                return 4.7+16.3*smooth(-.61,-.135,a)*smooth(2.98,2.45,a)
            for f in [.165,.795]:
                u=f+np.linspace(-.052,.052,5)[:,None]
                a=np.linspace(-pi,pi,44,endpoint=False)[None,:]
                grid=fore(u,a,thickness(a))
                closed_band('Band',grid,fore(u,a,thickness(a)-4.4),'red','wrist')
                for line in (grid[0],grid[-1]):sewing('Band edge',np.vstack([line,line[0]]),2.6,'welt','wrist')
                at=fore(f,.075,22.)
                self.block('Clasp',at,(25,8,30),'brass','wrist',3)
                self.block('Clasp inset',at+y*4.1,(14,4,19),'leather','wrist',2)
                for t in [.4,-.32]:
                    pos=fore(f,t,thickness(t)+1.6)
                    self.lump('Guard pin',pos,(5.2,5.2,5.3),'gilt','wrist',n=12,m=8)
            hip,knee,hock,palm=c.legs(s)
            lo=hock+y*18+z*12.
            hi=knee-z*97-y*35.
            measure=fitting.section('shin',s,lo,hi)
            def shin(t,a,offset=0.):
                t,a=np.broadcast_arrays(t,a)
                center=lo+(hi-lo)*t[...,None]
                w=70+25*t+7.*np.sin(pi*t)
                d=90+21*t+7.*np.sin(pi*t)
                # Scoop the front above the flexing instep. A level
                # hem would have to flare out to the reach of the toes.
                lift=.178*(hi[2]-lo[2])*smooth(.32,.83,np.cos(a))*(1.-t)**2
                base=center+np.stack([w*np.sin(a),d*np.cos(a)+9*(1.-t)**3,lift],-1)
                return measure(base,offset)
            t=np.linspace(0,1,28)[:,None]
            a=np.linspace(-pi,pi,48,endpoint=False)[None,:]
            grid=shin(t,a)
            self.charts.append(('shin','calf',grid[::9,::8],.003,True,True))
            closed_band('Greave',grid,shin(t,a,-6.),'leather','calf')
            for q in (grid[0],grid[-1]):sewing('Rim',np.vstack([q,q[0]]),4.9,'welt','calf')
            # Central raised keel and two overlapping temple-shaped shields.
            for j in range(3):
                t=np.linspace(0,1,23)[:,None];a=np.linspace(-1.08+j*.12,1.08-j*.12,25)[None,:]
                u=(.943-.015*j)+.16*np.abs(a)-(.964 if not j else .54 if j==1 else .295)*t-.087*np.cos(a)**4
                if not j:u+=.118*t*np.cos(a)**4
                grid=shin(u,a,7.+9.*j+(11. if not j else 8.)*np.exp(-(a*3.45)**2))
                n=np.stack(np.broadcast_arrays(np.sin(a),np.cos(a),np.zeros_like(u)),-1)
                self.panel('Shin plate',grid,7,'russet' if j!=1 else 'leather','calf')
                bound('Shin',grid,n,'calf',(0,1,2,3),6.)
                if j==0:sewing('Shin keel',grid[:,12]+4.*y,2.7,'welt','calf')
                for k in (2,-3):self.lump('Greave stud',grid[4,k]+n[4,k]*5.,(5.,5.,5.),'brass','calf',n=10,m=8)
            for frac in (.19,.816):
                u=frac+np.linspace(-.043,.043,5)[:,None]
                a=np.linspace(-pi,pi,48,endpoint=False)[None,:]
                grid=shin(u,a,6+15.*np.clip(np.cos(a),0.,1.)**2)
                closed_band('Shin strap',grid,shin(u,a,2+15.*np.clip(np.cos(a),0.,1.)**2),'red','calf')
                for line in (grid[0],grid[-1]):sewing('Shin strap edge',np.vstack([line,line[0]]),2.8,'welt','calf')
                q=shin(frac,s*pi*.5,9.)
                self.block('Shin buckle',q,(12,36,29),'brass','calf',4)
                self.block('Buckle inset',q+x*6*s,(5,23,16),'leather','calf',2)
                self.lump('Stud',q+10*s*x,(4.9,4.9,4.9),'gilt','calf',n=12,m=8)
            for a in (-1.62,1.62,pi):
                u=np.linspace(.04,.997,29)
                sewing('Greave rib',shin(u,a,2.1),4.1,'welt','calf')
