"""Recut the occupational patterns on the generated body, in T-pose.

The source of the skin, trouser legs, shirt and boots is af_character.
The surface charts and their support samples are rebuilt at these dimensions.
"""
from shape import *
import cuts as loom
import needlework
from atelier import Model,gl
from tailor import Cloth,fill,ring
from trade import Articles
from portrait import surface_depth
from surfaces import tube,shell,path_ring,ellipsoid,torus
from resident_outfit import Patterns
from scipy.ndimage import gaussian_filter,gaussian_filter1d,map_coordinates
from scipy.interpolate import PchipInterpolator

cuts=('crossApron','postCape','botanical','fieldCape','leatherBib','merchant','plate','brocade')
class Draft(Cloth):
    def __init__(self,shape,shirt,pants):
        self.shape=shape;self.i=i=cuts.index(shape.c.pattern)
        b=shape.b;self.s=b.armZ;self.h=b.pelvisHeight;self.half=b.shoulders*.5
        if i==2:self.apron_turn=0.
        if i in (0,4):
            self.apron_width=1.32 if i==0 else 1.57
            self.tied_apron=(i==0)
        if i==5:self.basket='Props.Basket'
        self.height=b.height;self.scale=self.height/1700;self.female=i<4
        self.m=Model(i);self.yd=19.
        self.shirt=shirt;self.pants=pants
        self.belt=float(shape.height(997.5))
        self.bheight=(41,37,50,42,60,47,58,55)[i]
        self.belt_ease=14.5 if i<4 else 18.
        self.heel=[170,265,155,328,277,217,360,228][i]
        self.lin=np.linspace(0,2*PI,144,endpoint=False)
        v,f=shirt
        self.chest=[]
        for side in [1,-1]:
            data=surface_depth((v-Z*self.belt)*[1,side,1],f,2,290,240,630)
            self.chest.append(gaussian_filter(fill(data),(3.,3.))*side)
        # Limit the waist chart to torso vertices, never the arm span.
        self.rbody=self.polar_surface(v,f[(v[f,2]<self.s-45).all(1)],self.belt,95,541)
        low,idx=pants
        self.rleg=self.polar_surface(low,idx,self.belt,450,100)
        # The packet has a welded waist crossing, so the two charts can share
        # one common interpolation band independent of the shirt cut.
    def sample_limb(self,key,side,height,radius=5.,which='arm',angle=None):
        # The standard library calls this for greaves. Use the same original
        # leg centreline as the remapped procedural boots.
        b=self.shape.b
        a=self.lin[None,:];w=np.interp(height,[0,b.kneeHeight],[b.ankle,b.knee])
        r=b.calf[1]*.5+radius
        return np.stack(np.broadcast_arrays(w*side+r*np.sin(a),-3+r*np.cos(a),height),axis=-1)
    def cut_cape(self,prototype,u,v):
        return needlework.cape(self,prototype,u,v)
    def neckline(self):
        # Trace a fitted standing collar above the real shoulder junction.
        i=self.i;s=self.s
        a=np.linspace(0,2*PI,128,endpoint=False)[None,:]
        f=np.linspace(0.,1.,22)[:,None]
        u=np.sin(a);v=np.cos(a)
        near=np.maximum(0.,v)**6
        low=s+32.-56.*near
        high=s+[84.,79.,91.,101.,83.,87.,102.,91.][i]-near*[21.,31.,14.,18.,31.,27.,8.,14.][i]
        h=low+(high-low)*f
        base=self.shape.m.neck
        width=base*(1.14+.36*(1-f)**1.7)+4.2+2.*np.sin(f*PI)
        depth=width+4.+(1.-f)**2*(19.+np.maximum(0.,v)*10.)
        y=-9.-3.1*(1-f)+v*depth
        cage=np.stack(np.broadcast_arrays(u*width,y,h),axis=-1)
        ring(self.m,'Clothes.Neck',cage,3.2)
        path_ring(self.m,'Clothes.Neck',cage[-1],2.4)
        if i in (3,6,7):
            path_ring(self.m,'Clothes.Edge',cage[-2],1.32)
        if i in (0,2,4,5,7):
            self.neck_trim(cage)
    def neck_trim(self,cage):
        # Overlapping lapels following the anterior fitted contour.
        m=self.m
        for sign in [-1,1]:
            u=np.linspace(0,1,43)[:,None];w=np.linspace(-1,1,13)[None,:]
            high=cage[-1,sign*17]
            low=self.s-84
            x=(high[0]*(1-u)-sign*u*11.)+w*(12.+3.*u)
            z=high[2]+(low-high[2])*u
            p=self.at_x(x,z,15.)
            p[:,:,1]=np.maximum(p[:,:,1],(high[1]-1)*(1-u)+61*u)
            p[:,:,1]+=1.5*(1-w*w)
            shell(m,'Clothes.Neck',p,2.63,front=Y)
            if self.i in (2,7):tube(m,'Clothes.Edge',p[:,0],1.42,pole=X,cols=8)
    def lower(self,a,u,shift=0.,end=None):
        return loom.hem(self,a,u,shift,end)
    def cuffsT(self):
        if loom.PATTERN[self.shape.c.pattern].roll<1.:
            return loom.rolled(self)
        b=self.shape.b
        if self.i==2:return
        # The same bands, rivets and armour plates used by the studio are
        # re-evaluated around the new tubular sleeve and its actual sections.
        adaptor=N(i=self.i,code=self.shape.c.id,sz=b.armZ,el=[b.elbow],wr=[b.wrist],shift=0,hip=b.pelvisHeight,sh=[self.half,-16.,b.armZ])
        patterns=Patterns(adaptor,[])
        patterns.tunicV,patterns.tunicF=self.shirt
        for key,attrs,tri in patterns.sleeves():
            p=np.asarray(attrs['POSITION'],float)@gl.R*1000.
            self.m.add(key,p,tri.reshape(-1,3))
    def build(self):
        self.neckline();self.cuffsT()
        self.band('Clothes.Sash',self.belt,self.bheight*.5,self.belt_ease,3.8)
        self.coats()
        if self.i==6:
            # The upright plate pattern carries additional sleeve studs.
            # Keep the breastplate and chains. T-pose plates have their own studs.
            markers=len(self.m.mesh.get('Equip.Fixings',[]))
            self.armour()
            self.m.mesh.pop('Equip.Pauldron',None)
            if 'Equip.Fixings' in self.m.mesh:
                self.m.mesh['Equip.Fixings']=self.m.mesh['Equip.Fixings'][:markers]
        self.accessories()
        if self.i<6:Articles(self).make()
        loom.adapt(self)
        needlework.insignia(self)
        return self.m
    def pigment(self,name,p):
        i=self.i
        pal=self.shape.c.swatch
        key=name.split('.')[-1]
        tone=needlework.pigment(self,key) or loom.pattern_tone(self,key,p)
        if tone is not None:return tone
        alloy=('Buckles','Clasp','Chain','Loops','Brocade','Braid','Fasten','Fixings','Edge','Rivets','PlateEdge','PlateInset','CuffBinding')
        if key in alloy:return rgb(pal.edge),4
        if key in ('Plate','PlateCuff','ShoulderPlate','Greaves'):return rgb('9badc1'),4
        if key=='Basket':return rgb('805239'),5
        if key in ('Pot','Fruit','Phial','Spyglass','Hammer','Letter'):
            return rgb(['266897','59372c','488980','2c4b4d','85503b','ab322b'][i]),4 if i in [0,2,3]else 5
        if key in ('Tie','Lapels','Sash','Facing','Ribbon','Cord'):
            return rgb(['246364','9a3629','405487','8d362b','c56a38','ebd6b3','354a78','b67e78'][self.i]),5
        if key in ('Strap','Belt','Apron','Vambrace','Holder','Straps','Lacing','Stud')or(i==4 and key=='Bib'):
            return rgb('663d31'),5
        if key in ('Cuff','Neck')and i in (1,5,7):return rgb(pal.shirt),5
        return rgb(pal.cloth),5
    def surfaces(self):
        m=self.build()
        self.shape.panels=list(m.mesh)
        for name in m.mesh:
            v,f,n=m.combined([name])
            col,tag=self.pigment(name,v)
            yield view(v,f,col,tag,2,n)
def worn(shape,src,f,mannequin):
    # Keep whole native material islands. No authored body or apparel is
    # used as a shape key. Disconnected panels are replaced as entire pieces.
    before=src['p']
    m=src['rgba'][:,3]
    b=shape.b;pattern=shape.c.pattern;i=cuts.index(pattern)
    x,y,z=before.T;w=abs(x)
    liveSkin=np.isin(m,[0,3,4,5,6,13,14,15,21,43])
    inner=(m==31)|(m==41)
    boot=((m>=32)&(m<=44)&(m!=33)&(m!=41)&(m!=43)&(z<410))
    nativeBody=liveSkin|inner|boot
    if pattern=='postCape':nativeBody[:]=True
    v,f=select(src,f,nativeBody);m=v['rgba'][:,3]
    shape.solve_profile(src)
    q=shape.refine(shape.project(v['p'].astype('d')),f,v);x,y,z=v['p'].T;w=abs(x)
    if pattern!='postCape':
        # Add ease in cross-section about the horizontal humerus. The change
        # vanishes at the armhole, shoulder seam and wrist.
        sleeve=m==31
        arm=ramp(135.,218.,w)*ramp(1208.,1259.,z)*sleeve
        along=np.clip((w-160)/491,0,1)
        # The native shirt already includes ease. Match the sleeve to
        # the measured upper arm and forearm, never add that ease twice.
        radius=.5*curve(along,[0,.31,.472,.59,.87,1.],
          [b.upperArm[0]+29,b.upperArm[0]+23,b.upperArm[0]+16,
           b.forearm[0]+17,b.forearm[0]+12,b.hand*.281+11])
        room=[3.,0.,13.,3.,2.,6.,2.,15.][i]
        radius+=bell(along,.704,.278)*room+3.2*np.cos(8.1*along)
        natural=curve(along,[0,.12,.28,.43,.531,.60,.696,.847,.946,1.],
                        [52.,46.,49.,44.,49.,50.,44.,27.,25.2,23.5])
        gain=blend(1.,np.clip(radius/(natural*curve(w,[115,240,339,407,497,605,646,811],
              [b.shoulders/235.14,b.upperArm[0]/67.,b.upperArm[0]/67.,b.forearm[0]/56.,b.forearm[0]/56.,b.hand/164.77,b.hand/164.77,b.hand/164.77])),.56,1.62),arm)
        q[:,1]=-16.+(q[:,1]+16.)*gain
        q[:,2]=b.armZ+(q[:,2]-b.armZ)*gain
        q[:,2]+=arm*np.sin(PI*along)*np.sin(9*np.arctan2(y+14,z-1304)+along*7)*1.21
    loom.native_cut(shape,v,q,m)
    loom.fit_shell(shape,v,q,m,mannequin)
    colors=shape.finish(v,q);tags=np.ones(len(q),'u1')
    tags[(m>=4)&(m<=6)]=2;tags[(m==3)|(m==21)]=6
    tags[m>=29]=5;tags[m==43]=1;tags[np.isin(m,[8,11,18])]=5
    tags[np.isin(m,[9,24,25,36,42,48,51])]=4
    loom.dye(shape,v,q,m,colors)
    head=shape.finish_geometry(v,q,f,colors,tags,np.where(((m>=29)&(m!=43))|np.isin(m,[8,9,11,18,24,25]),2,0))
    if pattern=='postCape':return [head]
    shirt=select(q,f,m==31);pants=select(q,f,m==41)
    return [head,*Draft(shape,shirt,pants).surfaces()]
if __name__=='__main__':
    root=Path(sys.argv[1]);stage=Path(sys.argv[2]);db=read_cards()
    src,f=native((root/'studio-full.buf').read_bytes())
    for code in (sys.argv[3:] or CODES):
        shape=Shape(getattr(db,code))
        layers=worn(shape,src,f,read(stage/code/'left-head.buf')[0])
        d=stage/code
        h=read(d/'locks.buf')
        print(code,write(d/'left-full.buf',[*layers,h]),flush=True)
