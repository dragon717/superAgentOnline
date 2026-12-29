"""Volumetric, tapered groups with an individual hairline on each sculpt.
Unit coordinates are mm relative to the orbital line. All locks are solid."""
from pose import *
from scipy.ndimage import gaussian_filter
class Hair:
    def __init__(self,p,m):
        self.p=p;self.i=p.i;self.m=m
        self.o=location(p);self.rng=np.random.default_rng(6509+131*p.i)
        self.male=p.i>=4
        self.s=np.array([[1,.98,.98],[1.026,.967,.986],[.977,1.,1.],[1.02,1.026,.99],
                 [1.031,1.104,1.039],[1.,1.053,1.041],[1.001,1.12,1.054],[.969,1.09,1.046]][p.i])
        self.C=np.array([0.,-70.,22.])
        v,f,n=m.combined(['Head'])
        q=(v-self.o)/self.s-self.C
        # Map each scalp triangle to its angular footprint, splitting the back meridian.
        r=norm(q);a=np.arctan2(q[:,0],q[:,1]);u=np.arccos(np.clip(q[:,2]/r,-1,1))
        xyz=np.c_[a*100,r,u*100]
        split=np.ptp(a[f],axis=1)>PI
        side=xyz[f[split]].copy();side[:,:,0]%=2*PI*100
        n=len(xyz)
        v=np.vstack((xyz,side.reshape(-1,3),side.reshape(-1,3)-[2*PI*100,0,0]))
        t=np.vstack((f[~split],n+np.arange(len(side)*6).reshape(-1,3)))
        dep=surface_depth(v,t,2,324,0,254)
        # Do not graft the cap to the helix or collar.
        self.depth=gaussian_filter(np.where(dep>0,np.minimum(dep,129),102.),(2.5,3.2))
        self.count=0
        self.part=[-21.,5.,-7.,21.,-23.,-8.,-34.,-11.][self.i]
        self.gap=[]
    def project(self,v):
        q=unit(np.array(v)-self.C)
        az=np.arctan2(q[...,0],q[...,1]);theta=np.arccos(np.clip(q[...,2],-1,1))
        return self.sample(az,theta)
    def sample(self,az,theta):
        az,theta=np.broadcast_arrays(az,theta)
        az=(az+PI)%(2*PI)-PI
        return map_coordinates(self.depth,[np.minimum(theta,2.52).ravel()*200.,(az.ravel()*100.+324.)*2],order=1,mode='nearest').reshape(az.shape)
    def ball(self,az,t,h=0):
        az,t=np.broadcast_arrays(az,t)
        q=polar(az)*np.sin(t)[...,None]+Z*np.cos(t)[...,None]
        return self.C+q*(self.sample(az,t)+h)[...,None]
    def on(self,v,h=0):
        v=np.array(v);return self.C+unit(v-self.C)*(self.project(v)+h)[...,None]
    def W(self,l):return self.o+np.asarray(l)*self.s
    def root(self,a,theta,h=0):
        return self.ball(a,theta,h)
    def lock(self,path,w,d,normal=Y,twist=0.,*,seated=True,loft=True,end=.045,kind='Hair.Waves',
             n=36,free=.9,sharp=.0,shape=None,edges=False):
        ctrl=np.asarray(path,dtype=float)
        if seated:
            ctrl=ctrl.copy()
            ctrl[0]=self.on(ctrl[0],-.94)
        t=np.linspace(0,1,n)
        p=spline(ctrl,n)
        if len(ctrl)<=6:
            # A soft guide follows the hull at the crown and only approaches
            # the terminal control point. Keep contact in the first ring.
            from math import comb
            L=len(ctrl)-1
            q=np.stack([comb(L,j)*((1-t)**(L-j))*(t**j) for j in range(L+1)],1)@ctrl
            c={'Hair.Temple':.66,'Hair.Front':.59,'Hair.Nape':.72,'Hair.Crown':.79,'Hair.Part':.81,'Hair.Bob':.52}.get(kind,.16)
            p=mix(p,q,c)
        rng=np.random.default_rng(4012+self.i*433+self.count*49)
        if kind in ('Hair.Front','Hair.Temple','Hair.Crown','Hair.Nape'):
            p+=np.sin(t[:,None]*np.pi)*np.sin((1.22+t[:,None])*np.pi*1.84)*rng.uniform(-4,4,3)
            if kind=='Hair.Front':
                p[:,1]-=ramp(0,1,t)*ramp(-7,24,p[:,1])*4.
                if self.i==4:p[:,2]+=ramp(.41,1.,t)*7.
            d*=.80
            w*=1.19 if kind!='Hair.Front' else 1.13
            if kind=='Hair.Nape' and self.i==0:
                p+=np.sin(t[:,None]*np.pi*.7)*np.array([rng.uniform(-9,9),rng.uniform(-8,8),rng.uniform(-16,14)])

        if shape is None:
            amp=section([.065,.83,1.,.82,.61,.326,end*.38],n)
            if sharp:amp*=1.-sharp*t
        else:amp=section(shape,n)
        if loft:
            diff=self.project(p)-norm(p-self.C)
            lift=ramp(-.02,.235,t)*ramp(free+.21,free,t)*(d*.55+3.2)
            correction=np.maximum(0,diff+lift)
            correction=gaussian_filter1d(correction,max(.89,.066*n))
            p+=unit(p-self.C)*((correction*ramp(0,.063,t)*ramp(free+.18,free,t))[:,None])
            p[1:-1]=gaussian_filter1d(p,1.25,axis=0,mode='nearest')[1:-1]
        # Coarse bundles flow over one continuous crown, down to the
        # temporal line. Tuck side locks behind the front plane of the eye.
        i=self.i
        xx,yy,zz=p.T.copy()
        if loft and kind not in ('Hair.Length','Hair.Chignon'):
            away=ramp(25,62,abs(xx))*ramp(-82,-14,yy)*ramp(62,-4,zz)*ramp(.0,.6,t)
            if i==0:
                p[:,1]-=away*np.where(xx>0.,42.,31.)*ramp(-109,-33,zz)
                p[:,0]*=1.-ramp(.25,.6,t)*ramp(57,5,zz)*.078
            if i in (1,2,3,7):
                p[:,1]-=away*(17. if i in (1,3) else 21.)*ramp(-112,-23,zz)
            if i in (4,5,6):
                p[:,1]-=away*(21. if i!=6 else 37.)
            if i in (4,5) and kind in ('Hair.Front','Hair.Sweep'):
                eye=ramp(61,14,zz)*ramp(-8,24,yy)*ramp(14.,27.,abs(xx))*ramp(53.,44.,abs(xx))
                p[:,2]+=eye*(10. if i==4 else 8.)
            if i==7:
                p[:,0]-=ramp(54,14,zz)*ramp(-3,26,yy)*ramp(45,14,abs(xx))*ramp(.1,.68,t)*14.
            # Profile the dome by a smooth envelope, limiting protruding
            # ridges while keeping the part and crown relief.
            top_cap=ramp(60.,122.,zz)
            limit=[15,17,13,17,19,23,22,17][i]
            body=self.project(p)
            excess=norm(p-self.C)-body-limit
            p-=unit(p-self.C)*(np.maximum(excess,0)*top_cap*.83)[:,None]
            if kind in ('Hair.Part','Hair.Crown'):
                ww=ramp(.55,1.,t)*ramp(-45,-112,yy)
                if i in (1,2,3,7):
                    p-=unit(p-self.C)*(ww*19.)[:,None]
                if i in (0,4,5):
                    p[:,2]-=ww*8.
            p[1:-1]=gaussian_filter1d(p,1.06,axis=0,mode='nearest')[1:-1]
        if seated:self.gap.append(float(norm(ctrl[0]-self.C)-self.project(ctrl[0])))
        self.count+=1
        rough=self.rng.uniform(.075,.112)
        if np.ndim(twist)==0:twist=[0.,.28*twist,twist]
        s,b,_=axes(p,normal,twist)
        if loft and kind in ('Hair.Crown','Hair.Nape','Hair.Front','Hair.Temple'):
            near=unit(p-self.C)
            alt=unit(np.cross(near,unit(np.gradient(p,axis=0))))
            if np.sum(alt[n//2]*s[n//2])<0:alt*=-1.
            sign=np.where(np.sum(alt*s,axis=1)>=0,1.,-1.)
            rot=ramp(.0,.23,np.abs(np.sum(alt*s,axis=1)))*ramp(.92,.5,t)*.76
            s=unit(gaussian_filter1d(mix(s,alt*sign[:,None],rot[:,None]),1.55,axis=0))
            b=unit(np.cross(unit(np.gradient(p,axis=0)),s))
        cols=22 if w>6 else 12 if w>1.7 else 8
        a=np.linspace(0,2*PI,cols,endpoint=False)[None,:]
        ridge=1+rough*(np.sin(6*a+t[:,None]*1.2)+.33*np.sin(8*a-.7*t[:,None]))
        # Lenticular section, asymmetric spine, staggered points.
        width=(np.cos(a)*amp[:,None]*w)
        thick=(np.sin(a)*(.54+.46*np.abs(np.sin(a)))*ridge*amp[:,None]*d)
        pts=p[:,None,:]+s[:,None]*width[...,None]+b[:,None]*thick[...,None]
        sweep(self.m,kind,self.W(pts))
        # Relief lines follow the actual exterior face of the lock, with
        # independent width and taper instead of repeated round cylinders.
        if w>5. and loft:
            for j in range(2 if w>11 else 1):
                theta=(1.2+j*1.14)+rng.uniform(-.42,.29)+.38*np.sin(PI*t+rng.uniform(-1,1))
                inv=1. if np.dot(b[n//2],p[n//2]-self.C)>0 else -1.
                q=p+s*(w*amp*np.cos(theta))[:,None]+b*(inv*np.sin(theta)*(.56+.44*np.abs(np.sin(theta)))*amp*d)[:,None]
                extent=amp*(.65+rng.random()*1.21)+.06
                tube(self.m,kind,self.W(q),extent,extent*.71,pole=normal,cols=7)
        if edges:
            for side in [-1,1]:
                if self.rng.random()<.08:continue
                over=self.rng.uniform(.68,.955);tilt=self.rng.uniform(-.5,.5)
                j=np.sin(PI*t)
                q=p+s*((w*over*side*amp)+(side*(1.5+1.1*abs(tilt))*j*t*3.3))[:,None]
                q+=b*(amp*(.67*d+.68)+1.9*j*t)[:,None]
                q+=Z*((self.rng.uniform(-5.,10.))*t**3)[:,None]
                extent=self.rng.uniform(.55,1.28)
                tube(self.m,kind,self.W(q),[.18,extent,.68*extent,.11],cols=7)
        return p
    def cap(self):
        i=self.i
        az=np.linspace(-PI,PI,140,endpoint=False)
        height=np.interp(abs(az),[0,.38,.64,.92,1.22,1.48,1.77,2.12,2.5,PI],
                          [1.02,1.015,1.1,1.24,1.43,1.39,1.375,1.84,2.12,2.26])
        height+=.024*np.sin(5*az+i)+.013*np.cos(11*az+i)
        height-=.085*np.exp(-((az-self.part/70)/.23)**2)
        layers=np.linspace(0,1,47)[:,None]
        sphere=height[None]*layers
        angle=az[None]+(.1+.06*np.sin(az*2+i))*(1-layers)
        volume=[10.5,10.,11.,13.,13.,14.,12.,11.][i]
        high=(2.+volume*(1.-.58*layers**2)+.87*np.cos(17.*angle+layers*2)*np.sin(sphere))*(1.-ramp(.79,1.,layers))
        # Keep the edge buried and collapse the cap only on the inside.
        high+=np.where(layers>.965,-1.4,0)
        rows=self.ball(angle,sphere,high)
        rows[0]=self.C+Z*(SCULPT[i][3]/self.s[2]-22.+volume+3)
        rows[1:4]=np.linspace(rows[0],rows[4],5)[1:4]+Z*np.array([.2,.46,.1])[:,None,None]
        inner=self.ball(angle[-1],sphere[-1],-8.)
        v=np.vstack((rows[0,0],rows[1:].reshape(-1,3),inner,self.C))
        w=len(az);a,b=wrap_faces(w);bottom=len(v)-1
        f=np.vstack((np.stack((a*0,b+1,a+1),axis=1),
           1+grid(len(rows),w),np.stack((a+bottom-w,b+bottom-w,a*0+bottom),axis=1)))
        # Correct inter-ring winding and keep both poles closed.
        # grid ends at the interior ring; fan on its final row.
        self.m.add('Hair.Cap',self.W(v),f)
    def crown(self):
        i=self.i;rand=self.rng.uniform
        # Broad sweeps from a displaced parting, merging behind the ear.
        sweepback=i==6
        for side in (-1.,1.):
            for j in range(12):
                f=(j+.34)/12
                a=side*(.78+2.32*f);b=side*(1.+2.11*f)
                k=rand(-1,1)
                src=self.on([self.part+side*4.,-2.-139*f,93+37*np.sin(f*PI)])
                head=self.root(a*.80,.42+.19*f,16+rand(0,7))
                high=self.root(a*.96,.89+f*.10,19+rand(-3,6))
                elbow=self.root(b,1.26+f*.53,13+rand(-3,7))
                end=self.root(b+side*.18,1.46+.76*f,5+rand(0,4))
                if i in (1,3,7,2):
                    elbow=self.root(a*.65+side*1.,1.27+.61*f,14+5*k)
                    end=self.root(a*.49+side*1.52,1.39+.58*f,7)
                if sweepback:
                    head+=np.array([13*side,-19,5.])
                    high+=np.array([7*side,-21,5.])
                    elbow+=np.array([7*side,-22,10.]);end+=np.array([11*side,-30,24.])
                if i in (4,5):
                    high+=np.array([6*side,0.,8.+3*k])
                    elbow+=np.array([rand(3,14)*side,-7.,rand(-9,9)])
                    end+=np.array([rand(4,21)*side,-rand(4,24),rand(-19,19)])
                if j<3:elbow[2]+=5;end[2]+=12
                normal=unit(np.array([side*.46,.31-f,1]))
                self.lock([src,head,high,elbow,end],rand(11,19),rand(4.,7.2),normal,side*rand(-.7,.85),
                      free=.7,edges=j%3==1,kind='Hair.Crown')
        # Crown ridges over the central part, with shorter counter locks.
        for j in range(5):
            off=(j-2)*8
            self.lock([[self.part*.5+off,-27,110],[self.part+off,-75,145+rand(1,5)],
                [off,-149,106+rand(1,6)],[off+rand(-12,14),-181,52+rand(-7,14)],
                [off-10,-177,-8+rand(-7,25)]],9+rand(1,5),4.,Z,-.38,free=.8,kind='Hair.Crown')
    def nape(self):
        rand=self.rng.uniform;i=self.i
        if i==2:return
        if i in (1,3,7):
            # Converging arcs trace the occiput into each fastening.
            aim=np.array({1:[30,-178,101],3:[59,-157,-32],7:[43,-181,30]}[i])
            for s in (-1,1):
                for j in range(15):
                    f=j/14
                    a=s*(1.54+1.51*f);k=rand(-1,1)
                    path=[self.root(a,1.+.97*f),self.root(a+.26*s,1.31+f*.76,13),
                        self.root(a+.57*s,1.70+.44*f,14.),self.root(a+.83*s,1.65+.23*f,11.),
                        aim-(aim-self.C)*.054+[9*k,4,7*k],aim+[6*k,-3,9*k]]
                    if i==3:
                        path[3]=self.root(a+.77*s,2.05+.11*f,8.)
                        path[4]=[16+37*k,-163.-4*k,-25.+2*k]
                    if s>0 and j<5 and i!=3:path[1][2]+=14.
                    self.lock(path,rand(9.,15.),rand(3.,6.1),[s,-.42,.45],rand(-.42,.48),n=46,
                        kind='Hair.Gather',free=.78,edges=j%7==2)
            return
        for j in range(17):
            f=j/16.;a=1.39+f*(PI*2-2.78)
            q=abs(np.sin(a));sx=np.sign(np.sin(a));r=rand(-1,1)
            if i in (1,3,6):a+=.22*sx
            path=[self.root(a+.09,.71),self.root(a,.98,12.+rand(-1.,6.)),
                  self.root(a+.1,1.51,15.+rand(-1,5)),self.root(a+.12,1.93,14.+rand(-3,6))]
            end=self.root(a+.21,2.24,9.)
            if i==0:
                path[2]+=np.array([8*np.sin(a),9*np.cos(a),4.])
                path[3]+=np.array([12*np.sin(a),8*np.cos(a),-22.])
                end=np.array([np.sin(a+.27)*73+8,-70+62*np.cos(a+.27),-89+15*r-13*q])
            elif i in (4,5,6):
                path[3]+=np.array([7*np.sin(a),-9.,7+8*r])
                end+=np.array([sx*(5+9*r),-rand(4.,20.),(-27 if i==6 else -28 if i==4 else 1)+r*18])
                if q>.83:end[2]+=26
                if i==6:path[2][1]-=20;path[3][1]-=24;end[1]-=16;end[0]+=sx*11
            elif i in (1,3,7):
                goal={1:[22,-182,99],3:[46,-177,-21],7:[34,-186,23]}[i]
                aa=abs(np.remainder(a+PI,2*PI)-PI)
                a=sx*(1.49+.74*(aa-1.36))
                path=[self.root(a,1.48),self.root(a+.19*sx,1.82,7.+rand(-1.,4.)),
                      self.root(a+.37*sx,1.94,7),self.root(a+.66*sx,1.74 if i!=3 else 1.96,8)]
                end=np.array(goal)+np.array([rand(-17,17),rand(-12,7),rand(-17,17)])
            else:end[2]-=46+rand(0,27)
            normal=unit(polar(a)+Z*.22)
            self.lock(path+[end],rand(9,17),rand(4.7,9.),normal,rand(-.75,.87),free=.75,edges=j%4==0,kind='Hair.Nape')

    def fringe(self):
        i=self.i;rand=self.rng.uniform
        # Each section specifies an actual part, bow, turn and terminal tip.
        # No hair cards or alpha-cut edges. Mark the eye openings explicitly.
        def tress(path,w,d,twist=.3,accents=True,kind='Hair.Front'):
            self.lock(path,w,d,Y,twist,free=.55,edges=accents,kind=kind)
        if i in (0,1,2,3,7):
            for s in [-1.,1.]:
                for j in range(7):
                    v=j/6.;k=rand(-1,1)
                    f=self.part+v*21*s
                    top=[f,-57-v*41,126]
                    arch=[self.part+s*(21.+47*v),6-79*v,121+k*6]
                    point=[s*(52+44*v),31-73*v,68+14*k]
                    ear=[s*(74+18*v),8-89*v,11+7*k]
                    end=[s*(79+14*v),-29.-103*v,-21+28*k]
                    if i==0:
                        arch=[self.part+41*s+41*v*s,12.-85*v,110.+11*k]
                        point=[s*(47+47*v)-9,36-83*v,51+13*k]
                        ear=[s*(73+22*v),13-106*v,-13+11*k]
                        end=[s*(74+12*v+4*k),3.-114*v,-99.-v*22+11*k]
                        if s>0:
                            point[0]-=17*(1-v);point[2]+=8
                            ear[1]-=24;ear[2]+=31;end[1]-=49;end[2]+=41
                    elif i==1:
                        point[1]+=6;point[2]+=10
                        ear[2]+=12;ear[1]-=32;end[1]-=44;end[2]+=45
                        if j>3:ear[1]-=26
                    elif i==2:
                        point[0]+=s*4;point[2]+=15
                        ear[2]+=9.;end[1]-=47;end[2]+=16
                    elif i==3:
                        arch[0]-=22
                        point[0]-=13;point[1]+=2;point[2]+=10;ear[2]+=21
                        ear[1]-=19;end[1]-=54;end[2]+=6
                    elif i==7:
                        point[0]+=s*3;point[1]+=7;ear[1]+=4;end[2]-=35
                    tress([top,arch,point,ear,end],(13.-v*2.)+rand(-2.,2.),rand(4.,7.),s*rand(-.81,.6),j%2==0)
            if i==0:
                tress([[-22,-52,126],[-11,17,104],[39,37,49],[69,9,20],[91,-56,-11]],14,6,-.65)
                tress([[-26,-48,127],[-29,19,101],[-57,28,57],[-79,14,-17],[-59,24,-83]],11.,5.,.25)
                tress([[-22,-48,126],[-29,20,88],[-61,30,33],[-64,24,-11],[-34,31,-49]],3.6,1.85,-.45)
                tress([[-25,-45,126],[-9,20,87],[35,40,36],[61,21,18],[60,16,-9]],2.3,1.2,.33)
                tress([[-18,-52,119],[-49,15,91],[-86,9,29],[-96,-8,-51],[-78,-5,-121]],7,4,.21)
                tress([[-8,9,93],[25,29,67],[55,24,43],[75,8,10],[68,-1,-20]],3.3,1.6,.48,False)
            if i==1:
                tress([[1,-26,114],[-11,10,93],[-18,32,61],[-11,40,34],[1,36,20]],5.2,2.9,.56)
                tress([[-11,-36,118],[13,23,83],[21,30,52],[16,38,31],[9,33,24]],3.4,1.58,.33)
                tress([[7,-32,119],[34,17,94],[56,32,58],[67,14,20],[59,28,-4]],6.1,3.,-.52)
            if i==2:
                tress([[-12,-44,120],[-28,9,102],[-58,23,52],[-64,17,7],[-50,21,-49]],4.7,2.65)
                tress([[-5,-39,111],[13,12,90],[44,24,60],[65,16,21],[62,18,-24]],3.6,1.41,-.17)
            if i==3:
                tress([[27,-44,122],[6,12,113],[-25,34,78],[-77,25,42],[-102,-43,56]],12.,5.2,-.75)
                tress([[24,-31,124],[-8,25,92],[-47,33,51],[-64,18,27],[-61,21,12]],5.7,2.4,.41)
                tress([[21,-48,122],[44,19,107],[69,16,62],[78,-31,32],[101,-79,36]],9.,4.,-.6)
                tress([[22,-34,116],[34,27,83],[39,33,56],[27,34,38],[15,43,25]],2.,1.1,.8)
            if i==7:
                tress([[-8,-37,116],[-19,22,104],[-25,38,64],[-31,39,23],[-54,28,-27]],6.4,3.6,-.38)
                tress([[2,-42,120],[20,17,106],[39,39,55],[51,26,19],[49,18,6]],4.9,2.2,.36)
                tress([[-12,-32,117],[-34,19,89],[-60,26,16],[-55,25,-32],[-31,37,-68]],5.4,2.8,.58)
            if i!=0:
                for s in (-1,1):
                    for j in range(3):
                        p=rand(-1,1)
                        end=[s*(70+10*p),9+16*p,-76-21*p-j*15]
                        if i in (2,7) and j==0:end[2]-=78;end[1]-=16
                        if i==3:end[2]+=32;end[1]-=26
                        tress([[self.part+39*s,-53,98],[70*s,2,64],[s*(76+5*p),4+8*p,12],
                            [s*(65+6*p),17+6*p,-32],end],[4.1,1.85,1.02][j],[2.15,1.12,.5][j],-.36*s,j==0)
        if i==4:
            for j in range(12):
                u=j/11;w=rand(-1,1)
                a=(2*u-1)
                x=8+69*a
                r=[-20+48*a,-47-39*abs(a),129-22*abs(a)]
                apex=[x*.87,-11-38*abs(a)**3,125+11*w]
                t=[x+28,40.-33*a*a,77+21*w]
                mid=[a*89+11,29-24*a*a,43+21*w]
                end=[a*98-9,24-44*a*a,-10+24*w-8*a*a]
                if 16<abs(end[0])<49:end[2]=13+8*w
                if j in (5,6,7):end[0]+=4;end[2]-=9
                if j==6:end[0]=10;end[2]=-17
                tress([r,apex,t,mid,end],rand(7.,14.5),rand(3.2,7.8),rand(-1.,1.),j%2==0)
            tress([[-35,-62,123],[-3,8,138],[35,34,80],[63,15,37],[111,-27,8]],10.,5.4,-1.1)
            tress([[18,-66,125],[68,-16,123],[82,18,75],[68,22,33],[42,42,9]],9.,4.,.51)
            for j in range(2):
                a=rand(-51,17)
                tress([[a,-68,121],[a+12,-39,139+j*3],[a+52,-22-j*7,147+j*4],[a+83,-53,123+j*4]],rand(2.,6.),1.75,.8,True)
        if i==5:
            for s in [-1,1]:
                for j in range(8):
                    u=j/7;k=rand(-1,1)
                    end=[s*(18.+77*u)+8,28.-56*u*u,22.-23*u+16*k]
                    if 16<abs(end[0])<43:end[2]=25+3*k
                    tress([[-12+31*s*u,-45-28*u,119],
                     [-8+s*(33.+50*u),-9.-30*u,128+12*k],
                     [s*(35.+41*u),32.-23*u,87.+23*k],
                     [s*(26.+52*u)+12,32-27*u,44.+12*k],end],rand(7.,15.),rand(4.1,7.38),s*rand(-1.,.82),j%2==0)
            tress([[-9,-66,118],[-27,17,138],[-13,52,78],[8,44,34],[14,31,1]],8.5,4.4,-.26)
            tress([[2,-52,133],[14,7,126],[27,43,90],[11,36,57],[-24,42,22]],5.1,2.5,-.46)
            tress([[23,-44,120],[42,9,143],[68,8,112],[88,10,71],[79,7,51]],9,4,.7)
        if i==6:
            for j in range(11):
                u=j/10.;k=rand(-1,1)
                tress([[-32+u*25,-34.-62*u,105+u*13],
                       [-8+31*u,13.-67*u,131.+15*u+7*k],
                       [46+29*u,34.-59*u,85.+51*u+10*k],
                       [83+11*u,0.-87*u,49.+45*u+18*k],
                       [98.-38*u,-77-118*u,42.+54*u+18*k]],
                     rand(9,16),rand(4.6,8.1),-.94+u*.67,j%2==0)
            for j in range(6):
                k=j/6.;tress([[-29,-36.-61*k,112],[-63-14*k,11-47*k,104+12*k],
                    [-84-8*k,-18-43*k,69+12*k],[-76,-69-51*k,38+2*k],[-79+24*k,-111-76*k,8+31*k]],10,5.,.76,j%2==0)
            tress([[-26,-34,118],[-36,14,109],[-25,31,63],[-21,35,51],[-18,38,25]],4.6,2.9,-.2)
            tress([[-21,-43,127],[6,30,92],[37,35,55],[78,11,20],[95,-62,8]],7.1,3.3,1.05)
            tress([[-26,-39,123],[-57,28,104],[-66,24,39],[-61,19,32],[-52,34,20]],3.1,1.5,-.15)
        if self.male and i!=7:
            for s in [-1,1]:
                for j in range(7):
                    a=j/6.;r=rand(-1,1)
                    top=[s*(31.+12*a),-59.-46*a,110.]
                    ear=[s*(83+13*a),-27-53*a,27.+8*r]
                    point=[s*(72.+20*a),-29-94*a,-42.+57*a+15*r]
                    if i==6:point[1]-=24;point[2]+=21
                    if i==4:point[0]+=s*13*a
                    path=[top,[s*(75.+18*a),-8-68*a,93.+8*r],
                          [s*(84+4*r),4-49*a,63.+8*r],ear,point]
                    self.lock(path,rand(6,12),rand(3.1,5.),[s,.4,.2],r*.92,free=.68,edges=j%2==0,kind='Hair.Temple')
                for j in range(5):
                    z=rand(-9.,32.)
                    self.lock([[s*42,-67,98],[s*79,-44,80],[s*94,-81,36.+z],
                        [s*(87+rand(-11,11)),-134,28+z],[s*rand(58,92),-162,z+rand(-24,24)]],
                        rand(4,11),rand(2.,5.),[s,0,.5],.66*s,free=.51,edges=j%2==1,kind='Hair.Temple')

    def part_line(self):
        # Tufts are planted in staggered rows along the part, then travel along
        # the skull. Their root width is small and the tips diverge in layers.
        i=self.i;rand=self.rng.uniform
        for side in (-1,1):
            for j in range(15):
                f=(j+.47)/15
                size=rand(6.,17.)
                source=self.on([self.part*(1.-.72*f)+side*rand(-3,6),15-140*f,79+48*np.sin(PI*f)])
                start=source.copy()
                x=side*(43+18*f)
                dest=self.root(side*(1.21+f*1.74),1.41+f*.43,12)
                if i in (1,3,6,7):dest[1]-=27;dest[2]+=16
                end=dest+np.array([side*rand(-13,11),-rand(19,40),rand(-24,6)])
                mid=self.on([x,19-157*f,91.8+13*np.sin(f*PI)],rand(14.,23.))
                if i==6 and side==1:
                    mid[2]+=12;end[2]+=19
                if i==0 and side==-1 and f<.33:end[1]+=33;end[2]-=31
                path=[start,source+np.array([side*21,rand(-6,9),rand(9.,16.)]),
                      mid,dest,end]
                self.lock(path,size,rand(2.8,5.7),[side*.4,.74-f,1],side*rand(-.8,.63),loft=True,
                    free=.67,n=43,kind='Hair.Part',edges=j%4==2)
        # Narrow counter-flow through the crown and into the nape.
        for j in range(12 if i not in (1,2,3,7) else 0):
            a=(j-5.5)/5.5;f=rand(-5,7)
            self.lock([[self.part*.25+a*15,-75+f,128],[a*49,-113,140.+f],[a*77,-157,82.+f],
                [a*76+9,-175.+34*a*a,3+f],[a*77+18,-161.+41*a*a,-38.-f*2.]],
                rand(7.,16.),rand(3.,6.),-Y,.4*a,kind='Hair.Part',free=.85)
    def accents(self):
        i=self.i;rand=self.rng.uniform
        if i==0:
            # Tips fold around the jaw; the trimmed side exposes the ear.
            for side in [-1,1]:
                for j in range(11):
                    a=j/10.;k=rand(-1,1)
                    path=[[self.part+28*side,-32.-83*a,118],
                     [side*(75+10*k),14.-107*a,106.+13*k],
                     [side*(102+5*k),34-123*a,45+8*k],
                     [side*(91+5*k),22-148*a,-47+15*k],
                     [side*(55+19*a+6*k),29-146*a,-90+17*k],
                     [side*(31+21*a+6*k),18-137*a,-98+17*k]]
                    if side>0 and a<.47:
                        path[2][1]-=28.;path[3][1]-=54;path[3][2]+=42;path[4][1]-=82;path[4][2]+=7;path[5][1]-=70
                    self.lock(path,rand(5,12.),rand(2.3,5.4),[side,.6,.18],side*rand(-1,1),free=.59,edges=j%3==2,kind='Hair.Bob')
        if i in (1,2,3,7):
            for side in [-1,1]:
                for j in range(5):
                    f=j/4.;k=rand(-1,1)
                    start=np.array([self.part,6.-4*j,89.+j*7])
                    path=[start,[self.part+side*(22.+24*f),32.-7*j,102+10*k],
                          [side*(48+18*f),31-9*f,63+5*k],[side*(74.+9*f),10.-21*f,31.+7*k],
                          [side*(78.+7*f),-28.-18*f,13.+4*k],[side*(79.+15*f),-85.,24.+14*k]]
                    if i==7:
                        path[2][2]-=17;path[3][2]-=20;path[4][2]-=37;path[5][2]-=63
                    if i==3 and side==-1:
                        path[1][0]+=17.;path[2][2]-=20;path[3][2]-=12.
                    if i==1 and side==1:path[2][0]+=8.;path[4][1]-=26.
                    self.lock(path,rand(3.8,9.6),rand(2,5.3),[side*.4,.77,.4],rand(-.8,.6),free=.53,n=40,edges=j%2==1,kind='Hair.Wisps')
        if i in (4,5,6):
            for s in [-1.,1.]:
                for j in range(8):
                    f=j/7.;k=rand(-1,1)
                    start=[self.part+s*19,-32.-84*f,117.+9*k]
                    bow=[s*(54.+23*f),6-93*f,123+17*k]
                    turn=[s*(93+14*k),11-97*f,73+18*k]
                    tip=[s*(97+21*k),-34-87*f,12+38*k]
                    if i==6:
                        tip[1]-=53;tip[2]+=42;turn[1]-=30
                        if s<0:bow[0]-=23;tip[2]-=27
                    if i==4:
                        turn[0]+=16*s;turn[2]-=12.;tip[2]-=22;tip[1]+=17
                    if i==5:turn[1]+=13.;turn[0]+=8*s;bow[0]+=12*s;bow[2]+=14
                    self.lock([start,bow,turn,tip],rand(3.6,13.9),rand(2.6,6.8),[s,.57,.48],rand(-.9,.9),free=.51,n=34,
                              edges=j%3==1,kind='Hair.Sweep')
            if i==4:
                for j in range(6):
                    f=j/5.;r=rand(-1.,1.)
                    self.lock([[-26+f*13,-62.,116.],[-22+31*f,13,134.+4*r],
                      [3.+46*f,37,72.+8*r],[2.+66*f,35,28.],[1.+81*f,27,-6.+r*22.]],
                      rand(4.,8.),rand(2.7,5.2),Y,-.68+.3*r,free=.57,kind='Hair.Sweep')
            if i==5:
                for s in (-1.,1.):
                    for j in range(3):
                        f=j/3
                        self.lock([[-9+s*14,-33,119],[s*42.,18.,131.+7*j],[s*48.,37,76.],
                          [s*19.+s*15*f,41,45.],[s*(2+7*f),36,26.-9*j]],6.4-j,2.3,Y,.33*s,
                                  free=.53,edges=True,kind='Hair.Sweep')
    def pony(self):
        i=self.i;rand=self.rng.uniform;bard=i==7
        start=np.array([38.,-158.,29.] if bard else [23.,-148.,87.])
        root=start+np.array([14.,-33.,6. if bard else 24.])
        for j in range(21):
            a=j*2.4;d=rand(.12,1.);r=rand(-1.,1.)
            w=np.cos(a)*d;b=np.sin(a)*d
            if not bard:
                path=[start+[w*12,0,b*9],root+[w*17,0,b*13],
                    [78+41*w,-227+28*b,142+27*b],
                    [103+57*w,-244+46*b,54+33*r],
                    [125+53*w+22*r,-244+44*b,-71+42*r],
                    [122+47*w+8*r,-225+56*b,-173+34*r],
                    [134+66*w-25*r,-189+42*b,-246+51*r],
                    [173+58*w-14*r,-215+42*b,-319+72*r]]
            else:
                path=[start+[w*11,0,b*11],root+[w*15,0,b*14],
                   [64.+w*28,-223.+28*b,6.+r*12],[57.+w*33,-222+27*b,-132+r*26],
                   [25.+w*44,-211+29*b,-235+r*36],[18.+w*41,-220+24*b,-383+r*35],
                   [-4.+w*55,-236+24*b,-495+r*62],[-44.+w*56,-198+25*b,-558+r*69]]
            self.lock(path,rand(8.,18.),rand(5.8,11.5),[w,.2+b,.64],rand(-1.1,1.1),seated=True,loft=False,
                n=72,shape=[.33,.69,.97,1.,.83,.66,.52,.29,.02],edges=j%4==0,kind='Hair.Tail')
        # A bound ring encircles the full root. The two ends share one knot.
        direction=unit(root-start)
        key='Trim.Jewels'
        for t in [-5,0,5]:
            torus(self.m,key,self.W(root+direction*t),direction,24.,3.75,ellip=.94)
        ellipsoid(self.m,key,self.W(root),[25,18,24],basis(direction),steps=32)
        for s in (-1,1):
            size=27 if bard else 62
            a=root+np.array([s*21,0.,14.])
            b=root+np.array([s*(size+21),-12.,42.+s*10.])
            self.lock([a,b+Z*9,b-X*8-Z*11,a-Z*16],14,3.,Y,.9*s,seated=False,loft=False,
                     end=.68,kind=key,shape=[.45,1.,.92,1.,.45])
            if bard:
                path=[a,root+[s*28,-36,-55],root+[s*63,-78,-153],root+[s*49,-127,-303],root+[s*23,-105,-353]]
            else:
                path=[a,root+[s*41,9,15],root+[s*70,-12,-38],root+[s*89+33,-28,-127],root+[s*85+61,-53,-181],root+[s*73+66,-56,-220]]
            self.lock(path,9.4 if bard else 15,1.9,[.25,1,.4],[0,1.09*s,-.86,1.27*s],seated=False,
                      loft=False,end=.9,n=48,kind=key,shape=[.54,.73,1.,.91,.76])
    def bun(self):
        rand=self.rng.uniform;key='Hair.Chignon'
        knot=np.array([21.,-139.,129.])
        ellipsoid(self.m,key,self.W(knot),[61.,55.,54.],steps=54,stacks=34)
        for j in range(11):
            t=np.linspace(0,1,57);a=2*PI*j/11+3.8*t
            z=-np.cos(PI*t)
            bulk=60.*np.sin(PI*t)**.75
            path=knot+np.column_stack([np.cos(a)*bulk,np.sin(a)*bulk*.98,z*56.])
            self.lock(path,rand(12.,20.),rand(6.,12.),[np.sin(a[3]),np.cos(a[3]),.6],1.1,loft=False,seated=False,n=55,
                      shape=[.49,.8,1.,1.,.94,.65,.11],kind=key,edges=j%3==1)
        for j in range(22):
            a=j/21.*2.-1
            r=rand(-1.,1.)
            path=[[a*41,-107.,102],[a*79,-171+19*a*a,67],
                  [a*90,-182+50*a*a,-26+11*r],[a*99,-177+21*a*a,-138+31*r],
                  [a*104,-196+7*a*a,-242+12*r],[a*119-16,-223,-346+37*r],
                  [a*109-31,-193,-475+18*r],[a*132-5,-198+15*r,-587+61*r]]
            self.lock(path,rand(9.,20.),rand(5.5,12.),-Y,.45*a+.31*r,n=68,loft=False,
                    shape=[.31,.72,1.,.89,.91,.76,.64,.42,.03],edges=j%3==0,kind='Hair.Length')
        for s in [-1,1]:
            for j in range(3):
                self.lock([[s*37.,-40,97],[s*86.,-13.,46.],[s*(86.+5*j),-8.,-62.],
                          [s*(68.+6*j),-14.,-119],[s*(84.+7*j),21.,-185.],
                          [s*(87+7*j),75.,-283.],[s*(69+9*j),74.,-396+32*j]],
                          9.-j*2,4.-.6*j,Y,.7*s,free=.28,n=54,kind='Hair.Length',edges=j==1)
    def braid(self):
        # Three strands alternate fore and aft through the plait. The tail
        # travels over the right shoulder, not through the base of the neck.
        t=np.linspace(0.,1.,155)
        spine=spline([[45,-148,-24],[81,-141,-43],[100,-101,-56],[111,-50,-71],
             [118,13,-93],[128,64,-153],[128,105,-234],[119,132,-313],[106,117,-399]],len(t))
        s,b,_=axes(spine,[.32,-.6,1.],[0.,.26,.5,.62])
        rad=section([9,18,17,16,14,12,10],len(t))
        for j in range(3):
            angle=t*25.1+j*2*PI/3
            center=spine+s*(rad*np.cos(angle))[:,None]+b*(rad*.58*np.sin(2.*angle))[:,None]
            self.lock(center,14.8,13.45,[.3,.8,1.],.42,loft=False,seated=False,n=138,
                      shape=[.54,1.13,1.09,1.,.95,.88,.63],edges=True,kind='Hair.Plait')
            for offset in [-1,1]:
                q=center+s*(offset*.42*rad)[:,None]+b*(offset*.37*rad)[:,None]
                self.lock(q,7.,6.,[.5,.4,1.],.59,loft=False,seated=False,n=146,
                          shape=[.52,1.03,1.16,1.,.79,.68,.47],kind='Hair.Plait')
        k=spine[-1];key='Trim.Jewels'
        for j in range(4):torus(self.m,key,self.W(k+[0,0,3-5*j]),Z,20.-.5*j,3.1)
        for j in range(8):
            a=2*PI*j/8;x,y=np.sin(a),np.cos(a)
            self.lock([k,k+[x*12,y*10,-25],k+[x*18+11,y*12,-56],k+[x*14+25,y*17,-103+7*np.sin(4.5*j)]],
              8,7,Y,.81*x,loft=False,seated=False,kind='Hair.Plait')

    def jewellery(self):
        i=self.i;m=self.m;key='Trim.Jewels'
        head=m.combined(['Head'])[0]
        if i in [0,1,2,4,7]:
            for side in [1,-1]:
                if i in (4,7) and side<0:continue
                ear=head-self.o
                v=ear[(ear[:,0]*side>65)&(ear[:,2]<-19.)&(ear[:,2]>-48.)&(ear[:,1]<-57)]
                anchor=(v+cKDTree(v).data*0.)[np.argmin(norm(v-[side*78,-87 if i<4 else -98,-31]))]+self.o
                face=unit(np.array([side,.62,.0]));pin=anchor+face*3.
                rod(m,key,anchor-face*4,pin,1.6)
                ellipsoid(m,key,pin,[3.3,3.3,3.3],steps=16,stacks=10)
                if i==4:continue
                torus(m,key,pin-4.*Z,face,5.,.96,steps=27)
                end=pin-17*Z+face*1.6
                rod(m,key,pin-Z*8,end,1.07)
                if i==7:
                    torus(m,key,end-Z*4,face,6.,1.22,ellip=.86)
                    for j in range(13):
                        dir=polar(2*PI*j/13)
                        tube(m,key,[end-8*Z+dir,end-22*Z+dir*3.9,end+dir*6-Z*(42.+np.sin(j*1.7)*6.)],[1.,1.28,.46],steps=8,cols=8)
                else:
                    ellipsoid(m,key,end-Z*8,[5.6 if i==0 else 4.7,4.8,10.6] if i!=1 else [3.1,3.1,5.6],steps=24)
        if i in (0,1,2,3,7):
            # Seat the comb in the actual hair surface. The prongs pass
            # through the lock; the decorative plate rests on the outside.
            hair=m.combined([k for k in m.mesh if k.startswith('Hair.')])[0]-self.o
            n=unit(np.array([1.,.68,.34]))
            pos=self.on([74.,1.,53.],14.)*self.s
            if i==1:pos=np.array([67.,-116.,109.]);n=unit(np.array([1.,.0,.6]))
            if i==2:pos=np.array([63.,21.,61.]);n=unit(np.array([.57,.94,.19]))
            if i==3:pos=np.array([76.,-138.,-15.]);n=unit(np.array([1.,-.73,.23]))
            if i==7:pos=np.array([78.,-133.,41.]);n=unit(np.array([1.,-.52,.21]))
            local=hair-pos;axial=local@n
            pick=np.flatnonzero((abs(axial)<46)&(norm(local-axial[:,None]*n)<5.))
            a=hair[pick[np.argmax(axial[pick])]] if len(pick) else hair[np.argmin(norm(local))]
            center=self.o+a+n*1.8
            u=unit(np.cross(Z,n));v=unit(np.cross(n,u))
            rod(m,key,center-n*27,center+n*1.1,2.)
            if i==0:
                along=unit(u-v*.53);short=unit(np.cross(n,along))
                rounded_box(m,key,center,[19.,6.2,2.35],(along,short,n),.33)
                for j in [-12.,0.,12.]:
                    k=center+along*j
                    ellipsoid(m,key,k+2.35*n,[2.7,2.7,1.1],(along,short,n),steps=18,stacks=10)
                    rod(m,key,k-n*1.,k-n*18+short*4.,1.3)
                anchor=center+along*13.-short*5.
                rod(m,key,anchor,anchor-6.*Z,.85)
                ellipsoid(m,key,anchor-Z*8.,[2.6,2.6,4.8])
            elif i==2:
                # Real overlapping petals and a pierced pin through the chignon.
                for j in range(5):
                    angle=2*PI*j/5.+.16
                    cross=u*np.cos(angle)+v*np.sin(angle);up=unit(np.cross(n,cross))
                    a,t=np.meshgrid(np.linspace(-1,1,11),np.linspace(.01,.999,16))
                    long=21.+3*np.sin(j*4.)
                    petal=center+(t*long)[...,None]*cross+(a*9.1*np.sin(PI*t)**.51)[...,None]*up+(1.8+4*t**2+3*a*a+1.3*np.sin(PI*t))[...,None]*n
                    shell(m,key,petal,1.,front=n)
                ellipsoid(m,key,center+5.6*n,[4.8,4.,4.5])
                top=self.W([14.,-139.,133.]);axis=unit([1.,.17,.25])
                rod(m,key,top-100*axis,top+112*axis,2.8)
                ellipsoid(m,key,top+99*axis,[6.,8.,17.],basis(axis))
                for j in [0,1,2]:
                    b=top+axis*(94+7*j);end=b-Z*(33+12*j)
                    rod(m,key,b,end,.8);ellipsoid(m,key,end,[3.2,3.2,6.6])
            else:
                torus(m,key,center,n,10.,1.64)
                ellipsoid(m,key,center,[7,7,3.7],(u,v,n))
                for s in [-1.,1.]:
                    d=unit(u*s+v*.52)
                    tube(m,key,[center,center+d*11+v*4.,center+d*26.+v*3.],[2.6,5.,.26],[1.7,2.3,.26],pole=n,steps=15)
                if i==1:
                    rod(m,key,center-7*v,center-27*Z,.8);ellipsoid(m,key,center-29*Z,[3.,3.,5.])
        if key not in m.mesh:raise RuntimeError('accessory layer')
    def make(self):
        self.cap();self.crown();self.nape();self.fringe();self.part_line();self.accents()
        if self.i in (1,7):self.pony()
        if self.i==2:self.bun()
        if self.i==3:self.braid()
        if self.i not in (5,6):self.jewellery()
        self.m.report['scalp']={'planted':len(self.gap),'root_offset_mm':[min(self.gap),max(self.gap)]}
