from forms import *
# In neutral pose the two axes below go through the glenoid and the hip socket.
def stance(key,idx):
    return tuple(P(*point) for point in CARDS[key].leg(idx))
def relief(v,f,scale=1.):
    a,b,c=v.T
    # Wrinkle fields follow the changing direction of the limb. Single furrows
    # have a soft raised edge, not uniform noise or a painted bump map.
    return (.016*np.sin(a*4.4+b*2.3+np.cos(c*4.2))*np.cos(c*5.1-b)+
        .011*np.sin(9*a-2*b+2*c)*np.sin(7*b+2*c)+.006*np.cos(21*a+7*b+.36*c)+
        .004*np.cos(33*b+14*c+2*a))*scale
def body(model,fac):
    species=model.name;A=species=='A'
    card=model.card
    volume=Volume(card.bounds,card.spacing*fac)
    pad=volume.pad;muscle=volume.muscle
    for center,radii,softness,tilt,power in card.trunk:
        if tilt:
            pad(center,radii,softness,rot(0,tilt))
        elif power:
            pad(center,radii,softness,power=power)
        else:
            pad(center,radii,softness)
    for j in range(4):
        shoulder,knee,hock,foot=stance(species,j);s=1 if not j%2 else -1
        front=j<2
        if A:
            pad(shoulder,(3.86 if front else 3.72,2.77,4.09),1.69)
            muscle(shoulder+z*.52,knee,2.68,2.79,1.03)
            muscle(shoulder+x*.93+y*s*.29,knee+x*.65,1.66,1.83,.54)
            pad(knee,(2.40,2.38,2.45),1.19)
            muscle(knee,hock,2.21,2.29,.85)
            pad(hock,(2.08,2.14,2.03),.83)
            muscle(hock,foot+z*.86,2.10,2.12,.73)
            pad(foot+z*1.01+x*.31,(2.87 if front else 2.68,2.52,1.24),.68,power=2.22)
            pad(hock-z*.98+x*.29,(2.43,2.32,1.84),.58)
            muscle(hock-x*.46,foot+z*1.35-x*.47,1.94,1.82,.79)
            # Skin volume over digit roots and the characteristic deep divisions.
            for n in range(4):
                off=(n-1.5)*1.21
                center=foot+P((2.54 if front else 2.49)-.16*off**2,off,.8)
                pad(center,(1.52,.723,1.19),.268,rot(0,.18,off*.12),power=2.43)
        else:
            pad(shoulder,(2.54,1.91,2.54),.834)
            muscle(shoulder+z*.31,knee,1.82,1.91,.87)
            muscle(shoulder+x*.65+z*.53,knee+x*.35,1.35,1.31,.51)
            pad(knee,(1.55,1.515,1.56),.55)
            muscle(knee,hock,1.302,1.25,.48)
            pad(hock,(1.148,1.16,1.08),.47)
            muscle(hock,foot+z*.63,1.04,1.15,.39)
            pad(foot+z*.83,(1.54,1.46,.96),.59,power=2.4)
            for n in range(4):
                off=(n-1.5)*.865
                center=foot+P(1.27-.31*off**2,off,.54)
                pad(center,(1.14,.421,.807),.24,rot(0,.19,off*.23),power=2.34)
    def warp(v,no):
        a,b,c=v.T
        h=relief(v,no,1.14 if A else .72)
        lateral=smooth(.35,.82,np.abs(no[:,1]))
        mid=np.exp(-((a/(6.7 if A else 4.))**4))
        # Vertical load folds near the legs and horizontal ones below the flank.
        q=a*(3.2 if A else 4.5)+np.sin(c*.88+b*.67)+np.sin(a*1.19)
        h+=lateral*mid*(.078*np.cos(q)+.036*np.sin(2.13*q+.8*np.sin(c*.9)))
        h+=lateral*mid*.079*np.sin(c*6.-.46*a+.12*a**2)*smooth(9,4,c)
        for j in range(4):
            shoulder,knee,hock,foot=stance(species,j)
            u=a-hock[0];w=b-hock[1]
            rr=np.hypot(u,w)
            ph=np.arctan2(w,u);dist=smooth(4.2 if A else 2.9,1.,rr)
            k=(c+np.cos(ph*2+.86)*.155+np.sin(ph*3+c*1.3)*.066+np.sin(ph*5+c)*.048)
            section=(np.sin(k*(7.8 if A else 11.)+.39*np.sin(k*2.35))*.5+.5)
            crease=-.146*section**6+.063*np.sin(k*6.)+.032*np.sin(k*15.2+1.3)
            h+=dist*crease*smooth(.24,1.24,c)*smooth(8.5 if A else 5.5,2.,c)
            h+=dist*np.sin(ph*11+c*2.1)*.023
        n=(c+.36*np.sin(a*1.4)+.17*np.cos(b*1.6))
        h+=.071*np.sin(n*7.37)*smooth(8 if A else 4,13.3 if A else 7.7,a)*lateral
        v=v+no*(h*smooth(.05,.61,c))[:,None]
        # The ground terminates all four pads. No creature-specific float offset.
        v[:,2]=np.maximum(0.,v[:,2])
        return v
    # Plane cut before tessellation avoids a fan of zero-area faces on the sole.
    zed=volume.origin[-1]+np.arange(volume.f.shape[2])*volume.step
    np.maximum(volume.f,(-zed)[None,None,:],out=volume.f)
    volume.finish(model,'01 皮层 / 连续躯干与四肢','skin','soft',warp)
    for j in range(4):
        for n in range(4):digit(model,j,n)
        knuckles(model,j)
        # Articulated stone guards are generated against the finished leg volume.

def digit(m,j,num):
    a=m.name=='A';front=j<2
    shoulder,knee,hock,foot=stance(m.name,j);side=-1. if j%2 else 1.
    key='foot%d'%j
    if a:
        off=(num-1.5)*1.242
        root=foot+P((2.54 if front else 2.49)-.16*off**2,off,.80)
        u=rot(0,0,off*.12)@x
        def groove(p,ang,q):
            p[...,0]+=.031*np.sin(p[...,1]*34+ang*1.23)*np.cos(p[...,1]*7)
            p[...,2]=np.maximum(-.744,p[...,2]);return p
        m.lump('06 足趾 / 厚角质',root+u*1.19+z*.068,(.72,.613,.905),'hoof',key,n=25,m=17,pow=.73,R=rot(0,.28,off*.12),warp=groove)
        for k in range(3):
            aa=np.linspace(-.7,.7,10)
            centers=[root+u*(1.885-.21*v*v)+z*(v*.62-.11)+y*((k-1)*.24+.027*np.sin(v*5+k)) for v in aa]
            m.path('06 足趾 / 竖沟',centers,[.005,.02,.024,.006],'groove',key,n=5)
    else:
        off=(num-1.5)*.865;root=foot+P(1.27-.31*off**2,off,.54)
        u=rot(0,0,off*.25)@x
        m.lump('06 趾节 / 末节甲',root+.43*u+.23*z,(.81,.475,.538),'plate',key,n=15,m=10,R=rot(0,.37,off*.25))
        m.path('06 钩爪 / 指骨', [root+.65*u+.19*z,root+1.16*u+.132*z,root+1.66*u-.03*z,root+2.06*u-.49*z],
               [(.357,.431),(.349,.414),(.213,.267),(.018,.021)],'tusk',key,n=22,steps=18,guide=y,flute=.073,rings=.027)
        for zt in range(2):
            m.path('06 趾节 / 皮褶',[root+u*(.83-zt*.21)+P(0,-.32,.23),root+u*(.79-zt*.21)+P(0,0,.54),root+u*(.83-zt*.21)+P(0,.32,.23)],.043,'shade',key,n=7,steps=11)

def knuckles(m,j):
    """Bound digit pads, hard nail walls and short creases at the joint."""
    g,k,h,f=stance(m.name,j);large=m.name=='A';front=j<2;bone='foot%d'%j
    for n in range(4):
        off=(n-1.5)*(1.21 if large else .865)
        axis=rot(0,0,off*(.13 if large else .255))@x
        w=np.cross(z,axis)
        if large:
            p=f+P((2.51 if front else 2.42)-.16*off**2,off,.79)
            m.path('06 趾骨 / 承重趾垫',[p-axis*.915+z*.235,p+axis*.44+z*.35,p+axis*1.13+z*.22,p+axis*1.539+z*.14],[(.69,.91),(.736,1.016),(.639,.828),(.568,.657)],'skin',bone,n=25,steps=20,guide=w,facet=.839,rings=.038,rough=.037)
            for t in range(4):
                points=[p+axis*(.34+.247*t)+w*.622*math.sin(q)+z*(.435+(.946-.093*t)*math.cos(q)) for q in np.linspace(-1.37,1.37,11)]
                m.path('06 趾骨 / 弧褶',points,[.017,.065,.042,.011],'shade',bone,n=6)
        else:
            p=f+P(1.27-.31*off**2,off,.54)
            for i in range(3):
                q=p+axis*(.77-.35*i)+z*(.179+i*.114)
                m.path('06 趾骨 / 鳞鞘',[q-axis*.336+z*.11,q+z*.057,q+axis*.238],[(.365,.334),(.474,.47),(.403,.4)],'plate' if not i%2 else 'scale',bone,n=16,steps=8,guide=w,facet=.737,rough=.035)
                pts=[q+axis*.157+w*.408*math.sin(t)+z*(.462*math.cos(t)) for t in np.linspace(-2.,2.,18)]
                m.path('06 趾骨 / 角质缘',pts,[.01,.047,.035,.01],'bone',bone,n=5)
