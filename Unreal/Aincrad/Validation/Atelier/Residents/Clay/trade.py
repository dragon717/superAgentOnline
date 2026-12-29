"""Wearable occupational articles. Neutral stance, no posed fingers or animated contact."""
from tailor import *
class Articles:
    def __init__(self,d):
        self.d=d;self.i=d.i;self.m=d.m;self.b=d.belt
        self.name='Props.'+['Pot','Letter','Phial','Spyglass','Hammer','Fruit','Sword','Lute'][d.i]
        self.tie='Equip.Holder'
    def bracket(self,a,dz,length,width=19.):
        # The working belt and the supporting strap share their endpoints.
        d=self.d
        p=d.at(a,self.b,d.belt_ease+5.)
        sign=np.sign(a);n=polar(a);u=np.cross(n,Z)
        q=p+n*length+Z*dz+Y*[39.,18.,4.,31.,11.,14.,0.,0.][self.i]
        path=[p-Z*5.,p+Z*12+n*5.,p+(q-p)*.57+n*5.,q]
        tube(self.m,self.tie,path,[width*.59,width*.56,width*.47,width*.48],3.15,pole=n+Z*.13,steps=19,power=.46)
        d.stud(p+n*4.,n,3.5,self.tie)
        return q,u,n
    def bottle(self,c,r,medicine=False):
        name=self.name;m=self.m
        if medicine:
            profile=[(-.92,.44),(-.85,.66),(-.64,.83),(-.37,.96),(-.11,.98),(.21,.905),(.44,.71),(.61,.42),
                       (.72,.34),(1.09,.34),(1.11,.47),(1.23,.47),(1.25,.301),(.96,.287)]
        else:
            profile=[(-1.11,.52),(-1.055,.6),(-.984,.601),(-.92,.68),(-.70,.87),(-.44,.987),(-.17,1.02),
                     (.12,1.),(.33,.91),(.54,.756),(.73,.635),(.82,.68),(.88,.83),(.95,.84),(1.,.78),(1.,.705),
                     (.926,.69),(.82,.59),(.72,.56),(.53,.656),(.24,.845),(-.07,.94),(-.54,.827),(-.84,.55)]
        lathe(m,name,c,Z,[(h*r,w*r) for h,w in profile],steps=66)
        for level,rad in ([(1.18,.48),(-.67,.82)] if medicine else [(.29,.95),(.4,.87),(-.748,.83),(-1.035,.61)]):
            torus(m,name,c+Z*level*r,Z,r*rad,1.46)
        if medicine:
            lathe(m,name,c,Z,[(.98*r,.29*r),(1.33*r,.325*r),(1.43*r,.32*r)],steps=29)
            torus(m,name,c+Z*.83*r,Z,r*.351,1.73)
        # Double sling and rolled lower hoop carry the vessel.
        torus(m,self.tie,c-Z*r*.29,Z,r*1.02,3.1)
        for sign in [-1.,1.]:
            path=[c+[sign*.31*r,-1.04*r,.19*r],c+[sign*.7*r,-.762*r,-.29*r],
                  c+[sign*.645*r,-.31*r,-.907*r],c+[sign*.37*r,.03*r,-1.133*r],
                  c+[sign*.62*r,.54*r,-.751*r],c+[sign*.72*r,.74*r,-.28*r]]
            tube(m,self.tie,path,4.4,2.6,pole=X*sign,steps=27,power=.59)
    def potter(self):
        p,u,n=self.bracket(.49,-82,26,31.)
        c=p+Y*59.-Z*11.
        self.bottle(c,67.)
        # Horizontal carrying loop between the pot and its keeper.
        tube(self.m,self.tie,[p,p+n*4.-Z*15,c-Y*67-Z*18],7.,3.,pole=Y,steps=14)
        for j in range(12):
            a=j*2*PI/12
            c1=c+polar(a)*65.
            direction=polar(a)
            ellipsoid(self.m,self.name,c1+Z*10,[4.,9.,2.],basis(direction),steps=12,stacks=8)
    def bag(self,theta,scale=1.,letter=False):
        m=self.m;d=self.d;key=self.name
        p,u,n=self.bracket(theta,-61.*scale,31.,29.)
        c=p+n*(35*scale)-Z*21.*scale
        rounded_box(m,key,c,[87*scale,37*scale,71*scale],(u,n,Z),.3,36)
        rounded_box(m,key,c+n*(36.*scale)+Z*(22.*scale),[89.*scale,6.,43.*scale],(u,n,Z),.31,30)
        for end in (-1.,1.):
            knot=c+u*(56*end*scale)+n*(44.*scale)
            rounded_box(m,key,knot,[9.1*scale,3.8,46.*scale],(u,n,Z),.22)
            d.buckle(knot-Z*9.+n*4.,12.*scale,13.*scale,1.85,(u,Z,n))
            d.stud(knot+Z*30.+n*4.,n,3.3)
            torus(m,self.tie,c+end*u*(78.*scale)+Z*57.*scale,n,12*scale,2.65)
        if letter:
            # The folded edges and wax seal are in front of the bag flap.
            r=c+n*49.+Z*53.
            x=unit(u*.988+Z*.154);z=unit(np.cross(x,n))
            rounded_box(m,key,r,[66.,2.55,41.],(x,n,z),.19,24)
            for s in [-1,1]:
                rod(m,key,r+n*3.1+x*64*s+z*38,r+n*3.1-z*5,1.12)
                rod(m,key,r+n*3.1+x*64*s-z*37,r+n*3.1-z*3.,.93)
            d.brooch(r+n*4.-z*3,n,13.5,False,key)
        return c
    def courier(self):
        self.bag(.665,1.,True);self.sling(1.)
    def herbs(self):
        m=self.m
        for a,r,h in [(-.64,36,68),(.68,28,52)]:
            q,u,n=self.bracket(a,-h,27)
            c=q+n*(r+3.)
            self.bottle(c,r,True)
        origin=self.d.at(.19,self.belt_z(),self.d.belt_ease+5.)+Y*35.
        tube(m,self.tie,[origin-Y*36.,origin-Z*5.-Y*13.,origin+Z*7.],4.4,steps=12)
        torus(m,self.tie,origin+Z*12.,Z,9.,2.4)
        for j in range(4):
            a=(j-1.5)
            tail=origin+[a*13,42.,85.+13*np.cos(j*4.)]
            tube(m,self.name,[origin,origin+[a*5,29,43],tail],1.7,steps=16,cols=9)
            for b in range(6):
                side=1. if b%2 else -1.
                pt=mix(origin,tail,.58+.079*b)+Y*6.
                tube(m,self.name,[pt,pt+[8*side,2,3],pt+[13*side,1,10]],[.4,4.7,.13],[.4,2.7,.25],pole=Y,steps=11)
    def belt_z(self):return self.b+7.
    def sling(self,sign):
        m=self.m;d=self.d
        t=np.linspace(0.,1.,68)[:,None];u=np.linspace(-1.,1.,10)[None,:]
        x=mix(-sign*85.,sign*93.,t)+u*13.
        z=mix(d.s+31.,self.b-2.,t)+u*7.
        q=d.at_x(x,z,18.)
        # Ends are sewn under the mantle. Follow the visible lower portion of
        # the vest, rather than spanning the gap between two shoulder points.
        shell(m,self.tie,q,4.55,front=Y)
        for side in (0,-1):stitch(m,self.tie,q[:,side],1.3)
        d.buckle(q[-15,5]+Y*2.,17,18,2.7)
    def scout(self):
        m=self.m;key=self.name
        pin,u,n=self.bracket(-.702,-52.,33.,25.)
        c=pin+n*34.
        a=unit(-Z*.93+u*.36)
        lathe(m,key,c,a,[(-76,19),(-72,22),(-56,22),(-52,18),(-42,18),(-39,24),(38,24),
               (41,30),(132,30),(135,35),(160,35),(163,30),(154,29)],steps=46)
        for h,r in [(-73,23),(-52,19),(-24,25),(29,26),(51,31),(117,32),(145,36),(158,36)]:
            torus(m,key,c+a*h,a,r,2.2)
        for k in [0.,67.]:
            torus(m,self.tie,c+a*k,a,26. if not k else 32.,4.)
        self.sling(-1.)

    def smith(self):
        key=self.name;m=self.m;d=self.d
        p,u,n=self.bracket(.66,-53.,36.,27.)
        c=p+n*21.-Z*11
        along=unit(Z-.22*u)
        across=unit(np.cross(n,along))
        lathe(m,key,c,along,[(-316,15),(-310,19),(-300,16),(-45,14),(-10,15),(66,13)],steps=26)
        for z in range(-283,-108,14):torus(m,key,c+z*along,along,15.3,1.45)
        head=c+along*43
        rounded_box(m,key,head,[94,38,37],(across,n,along),.31,36)
        for s in [-1,1]:
            rounded_box(m,key,head+s*across*84,[16.,42.,41.],(across,n,along),.28)
            rounded_box(m,key,head+s*across*42,[8.,41.,39.],(across,n,along),.2)
        torus(m,self.tie,c-along*23,along,19.,5.)
        rod(m,self.tie,p,c-along*25,6.1)
        # Pocket and small crossed tongs mounted on the heavy apron.
        v=np.linspace(0,1,21)[:,None];t=np.linspace(-1,1,16)[None,:]
        x=-63+46*t;z=self.b+40.+v*(99.+8*t)
        panel=d.at_x(x,z,22.+5.*np.cos(PI*t/2))
        shell(m,self.tie,panel,4.,front=Y)
        for q in [panel[:,0],panel[:,-1],panel[-1],panel[0]]:stitch(m,self.tie,q,1.76)
        anchor=panel[-1,8]+Z*21-Y*6
        for s in [-1.,1.]:
            tube(m,key,[anchor+X*22*s-Z*31,anchor,anchor+Z*39-X*15*s,anchor+Z*63-X*9*s],5.3,steps=23,cols=10)
        d.stud(anchor+Y*4,Y,7.6)
    def fruit(self):
        m=self.m;key=self.name
        key=getattr(self.d,'basket',key)
        pin,u,n=self.bracket(.67,-80.,41.,35.)
        c=pin+n*58.-Z*33.
        lathe(m,key,c,Z,[(-45,54),(-39,63),(26,90),(38,92),(39,84),(29,81),(-31,55)],steps=49)
        for j in range(10):
            torus(m,key,c+Z*(8*j-34),Z,67+j*3.1,2.92,steps=49)
        for j in range(21):
            a=j*2*PI/21
            tube(m,key,[c+polar(a)*63.-Z*37,c+polar(a+.038)*79.,c+polar(a)*92.+Z*36.],3.3,steps=12,cols=7)
        for s in [-1,1]:
            q=np.linspace(0,PI,37)
            handle=c+Z*34+u*(90*s)
            rod(m,self.tie,handle,pin-Z*5,4.)
        for j,(x,y,z,r) in enumerate([(-44,18,39,36),(35,26,33,38),(13,-36,46,39),(-14,0,86,35)]):
            core=c+u*x+n*y+Z*z
            self.apple(core,r,j)
    def apple(self,core,r,j):
        m=self.m;key=self.name
        a=np.linspace(0,2*PI,34,endpoint=False);t=np.linspace(-1.,1.,27)[:,None]
        w=r*np.sqrt(np.maximum(.0001,1.-t*t))*(1+.084*t+.031*np.cos(5*a))
        z=r*(t*.985-.22*ramp(.66,1,t)+.094*ramp(-.63,-1.,t))
        rows=core+polar(a)*w[...,None]+z[...,None]*Z
        sweep(m,key,rows,flip=True)
        s=1. if j%2 else -1.
        root=core+Z*r*.72
        tube(m,key,[root,root+Z*15,root+Z*23+X*6*s],1.96,steps=13)
        tube(m,key,[root+Z*15,root+Z*28+X*15*s,root+Z*33+X*30*s],[.7,8.,.45],[1.3,2.1,.44],pole=Y,steps=15)
    def sword(self):
        # Sheathed, without implying a tested gripping pose.
        m=self.m;key=self.name;d=self.d
        pin,u,n=self.bracket(-.65,-19,45,31.)
        direction=unit(np.array([.307,-.031,1.]))
        x=unit(np.cross(n,direction));y=np.cross(direction,x)
        collar=pin+Y*22.+Z*57
        levels=[(-941,5,5),(-911,18,9),(-882,20,12),(-256,30,14),(-46,33,17),(-12,35,17),(0,37,18)]
        q=np.arange(22)*2*PI/22
        rows=np.array([collar+direction*z+x*w*np.sign(np.cos(q))[:,None]*abs(np.cos(q))[:,None]**.62+
                      y*r*np.sign(np.sin(q))[:,None]*abs(np.sin(q))[:,None]**.62 for z,w,r in levels])
        sweep(m,key,rows)
        for j in [1,2,-3,-2]:path_ring(m,key,rows[j],3.55)
        for j in [4,7,17,19]:stitch(m,key,rows[:,j],1.93)
        for side in [-1,1]:
            c=collar+Z*11
            tube(m,key,[c,c+side*47*x-Z*5,c+side*87*x+Z*9,c+side*114*x+Z*32],[16.,13.,11.,4.],[8.,12.,7.,3.],pole=y,steps=28,power=.55)
        d.brooch(collar+y*17,y,25.,True,key)
        lathe(m,key,collar,direction,[(16,22),(43,16),(173,15),(181,18),(206,12)])
        for j in range(11):
            torus(m,key,collar+direction*(42+12*j),direction,16.,2.2)
        ellipsoid(m,key,collar+direction*207.,[21.,17.,27.],(x,y,direction),power=.64)
        for a in [0,1]:
            v=pin-direction*44*a
            tube(m,self.tie,[v-x*34,v+y*20,v+x*34],7.,3.3,pole=direction,steps=23)
    def lute(self):
        # Pear-shaped bowl with a separate fingerboard, six physical strings,
        # bridge and six pegs. Suspended at rest from two leather strap ends.
        m=self.m;key=self.name;d=self.d
        c=np.array([89.,317.,self.b-116])
        a=unit(np.array([-.762,.038,.65]))
        y=unit(Y-a*a[1]);x=unit(np.cross(y,a))
        def place(u=0,v=0,w=0):return c+x*u+y*v+a*w
        ringangle=np.linspace(0,2*PI,84,endpoint=False)
        radius=139.*(1.-.243*np.sin(ringangle)+.10*np.cos(2.*ringangle))
        rim=radius[:,None]*np.cos(ringangle)[:,None]*x+np.sin(ringangle)[:,None]*204.*a
        t=np.linspace(0,1,21)[:,None]
        bowl=c+rim[None]*(np.sin(t*1.57)*.995+.005)[...,None]-y*(np.cos(t*1.57)*111.)[...,None]
        rows=np.concatenate([bowl,(c+rim+32*y)[None],(c+.973*rim+37*y)[None]])
        sweep(m,key,rows,flip=True)
        for row in [rows[-1],rows[-2],rows[-3]]:path_ring(m,key,row,2.9)
        for j in range(0,len(rim),7):stitch(m,key,bowl[:,j],1.28)
        for r in [36.,48.,58.]:torus(m,key,place(0,39.,32.),y,r,1.8)
        for j in range(12):
            ang=j*PI/6
            l=x*np.cos(ang)+a*np.sin(ang)
            tube(m,key,[place(0,40,32)+l*28,place(0,41,32)+l*51,place(0,40,32)+l*69],[1.,5.,.5],2.,pole=y,steps=12)
        rounded_box(m,key,place(0,13,354),[31,24,220],(x,y,a),.24)
        rounded_box(m,key,place(0,41,362),[33,5.2,208],(x,y,a),.25)
        rounded_box(m,key,place(0,12,612),[44,22,63],(x,y,a),.43)
        rounded_box(m,key,place(0,43,-95),[68,13,11],(x,y,a),.32)
        for j in range(12):
            z=197.+j*30.
            rod(m,key,place(-32,48,z),place(32,48,z),1.52)
        for j in range(6):
            s=1. if j%2 else -1.
            rod(m,key,place((j-2.5)*13.,57.,-94),place((j-2.5)*9.1,52.,570),.95)
            z=586.+(j//2)*29.
            rod(m,key,place(29*s,14,z),place(56*s,14,z),5.32)
            ellipsoid(m,key,place(57*s,14,z),[9.,8.,14.],(x,y,a),steps=16)
        # Fold the near end around the waist buckle and mount the far end at the neck.
        end=d.at(.84,self.b,d.belt_ease+6.)
        tube(m,self.tie,[place(113,-35,-78),end+Y*102-X*8,end],13.,3.8,pole=Y,steps=17)
        pin=d.at_x(-91.,d.s+4.,25.)
        tube(m,self.tie,[place(-22,-5,380),pin+[-47,167,-77],pin+[-43,77,-25],pin],11.,3.,pole=Y,steps=24)
    def make(self):
        (self.potter,self.courier,self.herbs,self.scout,self.smith,self.fruit,self.sword,self.lute)[self.i]()
