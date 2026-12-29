from anatomy import *
def surface_skin(v,n):
    a,b,c=v.T
    furrow=relief(v,n,.75)+.008*np.sin(30*a+.51*np.cos(6*c)+2*b)*np.cos(18*c)
    angle=np.arctan2((c-10.85),np.abs(b)-1.85)
    r=np.hypot((c-10.85)*.98,(np.abs(b)-1.85))
    brow=smooth(14.,17.,a)*smooth(20.5,18.,a)
    wrinkle=.028*np.sin(14*r+.8*np.sin(angle*3.07)+np.cos(4.7*r)+a*.9)
    wrinkle+=.013*np.sin(22*c+.92*np.cos(b*2.22)+2.1*a)*np.sin(a*4)
    return v+n*(furrow+wrinkle*brow)[:,None]
def eyes(m,base,s,yaw,sz,soft=False):
    n=P(math.cos(yaw),math.sin(yaw)*s,.035);n=unit(n);u=P(-math.sin(yaw),math.cos(yaw)*s,0)
    root=np.array(base);a=sz;angle=.15 if soft else -.29
    R=rot(0,0,yaw*s)@rot(angle*s,0,0)
    m.lump('03 眼 / 眼窝',root-n*.18*a,(.38*a,.89*a,.53*a),'groove','head',n=28,m=16,R=R)
    m.lump('03 眼 / 眼球',root+n*.034*a,(.35*a,.678*a,.374*a),'eye','head',n=28,m=16,R=R)
    m.lump('03 眼 / 虹膜',root+n*.295*a-u*(.239 if soft else .137)*a,(.106*a,.298*a,.259*a),'iris','head',n=26,m=13,R=R)
    m.lump('03 眼 / 瞳孔',root+n*.355*a-u*(.271 if soft else .163)*a,(.067*a,(.13 if soft else .086)*a,.188*a),'black','head',n=21,m=12,R=R)
    m.lump('03 眼 / 高光',root+n*.388*a-u*(.27 if soft else .159)*a+z*.101*a,(.047*a,.062*a,.052*a),'shine','head',n=10,m=7)
    for k in (1,-1):
        pts=[root+(u*t*.86+n*(.26-.33*(t**2))+z*(.316*(1-t*t)*k+((.096 if soft else .242)*t)))*a for t in np.linspace(-1.,1.,16)]
        m.path('03 眼 / 睑缘',pts,np.array([.042,.142,.146,.123,.04])*(1.26 if k==1 else .81)*a,'skin' if soft else 'scale','head',n=11,guide=n)
        m.path('03 眼 / 接触阴影',[p-k*z*.087*a-n*.014 for p in pts],[.014,.035,.015],'groove','head',n=6)
    for j in range(3):
        pts=[root+(u*(.36+t*.87)+n*(.03-.5*t)+z*(-.15*j-.12+.37*t-.29*t**2))*a for t in np.linspace(0,1,9)]
        m.path('03 眼 / 眼角细纹',pts,[.013,.037,.012],'shade','head',n=6)
def ears(m,s):
    # Whorled, hollow fan, a rolled cartilage edge and three branched ribs.
    a=np.linspace(0.,1.,31)[:,None]
    q=np.linspace(0,2*pi,40,endpoint=False)[None,:]
    def evalfield(t,k):
        return P(15.76,0,11.29)+x*(-4.19*t**1.47+(.78+.32*t)*k)-z*(.792*t)+y*s*(2.57+6.36*t-.32*k)
    def outline(t):
        return 1.79*(.34+np.sin(pi*t)**.68)*np.sqrt(1.-t)+.117
    def profile(t,k):
        return evalfield(t,k)+z*(k*outline(t)+.36*np.sin(5.4*t+1.1)-.25*t)+x*(k*k*.89-.11)
    rings=[]
    for t in a.ravel():
        k=np.sin(q.ravel())
        v=np.asarray([profile(t,u) for u in k])
        dim=(.45+.47*np.sin(pi*t))*(1.-t)**.44+.044
        v+=x*(dim*np.cos(q.ravel())*.38)[:,None]
        v+=x*(.09*np.sin(14*k+.87*t)*np.sin(pi*t))[:,None]
        rings.append(v)
    bone='ear%d'%(1 if s>0 else 0)
    m.lathe('03 耳 / 展开的耳廓',np.asarray(rings),'skin',bone)
    for k in (-1.,1.):
        pts=[profile(t,k)+x*.05 for t in np.linspace(0,1,30)]
        m.path('03 耳 / 厚耳轮',pts,[.26,.215,.14,.04],'plate',bone,12)
    for k in (-.77,-.38,.13,.58):
        pts=[profile(t,(t+.15)*k)+x*(.39*(1-t)+.056) for t in np.linspace(.12,.947,24)]
        m.path('03 耳 / 耳筋',pts,[.027,.084,.053,.017],'shade',bone,n=8)
def pilgrim_head(m,fac):
    vol=Volume(((9.3,-5.7,5.25),(21.9,5.7,16.63)),.054*fac);pad=vol.pad
    pad((14.77,0,10.85),(3.72,3.56,3.32),.82)
    pad((15.41,0,11.99),(3.1,3.67,2.21),.79,power=2.36)
    pad((17.0,0,9.39),(2.94,3.21,2.65),.75)
    pad((17.68,0,8.09),(2.49,2.33,1.29),.46,power=2.54)
    pad((18.51,0,9.82),(2.13,2.23,1.34),.48,power=2.7)
    pad((18.44,0,10.75),(1.31,1.38,1.29),.58)
    for s in (-1.,1.):
        pad((15.57,2.68*s,10.95),(2.38,1.28,2.32),.71)
        pad((17.23,2.18*s,10.13),(1.7,1.42,1.75),.38)
        pad((16.74,2.2*s,12.07),(1.87,1.61,.8),.41,rot(-.13*s,.12,-s*.34))
        pad((18.29,2.29*s,11.28),(.778,.91,.586),.18,rot(0,.04,s*.63),True)
        pad((19.51,1.07*s,10.36),(1.16,.97,.79),.29,rot(0,.19,.24*s))
        pad((20.26,1.32*s,10.52),(.573,.507,.257),.14,rot(-.18*s,.37,s*.58),True)
        pad((17.60,2.65*s,9.62),(1.04,.88,.94),.45)
        pad((16.43,2.93*s,9.98),(1.09,.63,1.52),.31,rot(0,.37,.3*s))
    pad((20.28,0,8.82),(1.04,3.04,.133),.086,rot(0,.091),True)
    vol.finish(m,'02 头 / 额骨与厚唇','skin','head',surface_skin)
    for s in (-1.,1.):
        eyes(m,P(18.034,2.363*s,11.256),s,.45,.872,True)
        m.lump('02 鼻 / 鼻孔',P(19.96,1.18*s,10.45),(.39,.421,.181),'groove','head',R=rot(-.17*s,.29,.58*s))
        # Deep upper creases reflect the load of a sloping horn root.
        for i in range(5):
            points=[P(17.68-.072*i,2.07*s,10.93-.096*i),P(17.31,2.86*s,10.93-.127*i),
                   P(16.81,3.47*s,11.04-.13*i),P(15.84-.15*i,3.77*s,10.96-.18*i)]
            m.path('02 头 / 颧纹',points,[.023,.074,.081,.017],'shade','head',n=7,steps=21)
        # Outer-upward arc with a hooked final third, continuous taper through the tip.
        points=[P(17.15,2.43*s,10.14),P(17.96,2.83*s,9.55),P(19.13,3.36*s,8.54),P(20.46,3.44*s,8.17),
            P(21.68,3.14*s,8.43),P(22.46,2.29*s,8.952),P(22.86,1.29*s,9.946)]
        m.path('04 象牙 / 双弯长牙',points,[1.018,.98,.779,.614,.467,.294,.024],
            'tusk','head',n=36,steps=68,guide=y,flute=.018,rings=.026,rough=.021)
        tangent=unit(points[2]-points[0])
        for i in range(4):
            m.torus('04 象牙 / 齿根',blend(points[0],points[1],.73+i*.16),(1.02-i*.025,1.05-i*.025),.076-i*.009,'shade','head',tangent,36,8)
        for ii in range(3):
            m.leaf('03 头甲 / 额缘',P(12.2-.86*ii,2.05*s,13.51-.10*ii),P(16.68-.71*ii,4.81*s,12.34-.45*ii),x-.4*z,
                   y*s+z,1.715,.84,'plate','head',seed=ii+s,kind=2)
        ears(m,s)
    m.path('02 嘴 / 唇线',[P(18.86,2.19,8.6),P(19.88,1.52,8.77),P(20.25,0,8.75),P(19.88,-1.52,8.77),P(18.86,-2.19,8.6)],
           [.058,.103,.085,.103,.058],'groove','head',n=11,steps=35)
    for j in (0,1,2):
        m.leaf('03 头甲 / 眉心',P(13.2-.78*j,0,14.17-.07*j),P(18.88-.67*j,0,12.0+.69*j),y,z+x*.4,
               2.06+.51*j,.74,'plate','head',seed=14+j,kind=2)
    # Volume comes from interleaved flowing bundles. Strands are tapered tubes
    # so they hold their silhouette when viewed from the back.
    rng=m.rng
    for j in range(102):
        a=rng.uniform(-1.,1.);fy=1.87*a;length=(2.917+1.62*(1-abs(a)))*rng.uniform(.6,1.23)
        fx=18.12-1.16*a*a+rng.uniform(-.89,1.08)
        pos=P(fx,fy,7.63+.32*a*a)
        wiggle=rng.uniform(0,6.28)
        pts=[pos+P(-.71*t+.123*np.sin(10*t+wiggle),.135*np.sin(t*11+wiggle)-fy*.44*t,-length*t) for t in np.linspace(0,1,8)]
        w=.116*rng.uniform(.36,1.28)
        m.path('03 须 / 流束',pts,[w,w*1.19,w*.58,.017],'crest' if j%4 else 'shade','beard',n=7,steps=19,flute=.07)
def warden_head(m,fac):
    vol=Volume(((3.12,-4.7,3.14),(13.84,4.7,11.8)),.048*fac)
    pad=vol.pad
    pad((7.41,0,7.2),(3.02,3.25,2.63),.82,power=2.24)
    pad((9.03,0,7.37),(2.76,2.31,1.82),.54,rot(0,.15))
    pad((10.59,0,6.53),(2.72,1.49,1.02),.42,rot(0,.14),power=2.64)
    pad((12.32,0,6.46),(.81,1.325,.647),.28,power=2.88)
    for s in [-1.,1.]:
        pad((8.43,1.97*s,6.76),(1.97,1.18,1.52),.41)
        pad((9.17,1.92*s,7.87),(1.92,.98,.51),.33,rot(0,.39,-s*.28))
        pad((9.74,2.18*s,7.26),(.956,1.084,.64),.16,rot(0,.04,s*.52),True)
        pad((12.86,.93*s,6.54),(.49,.38,.23),.122,rot(0,.16,.57*s),True)
    vol.finish(m,'02 颅骨 / 颊沟与吻部','shade','head',lambda v,n:v+n*relief(v,n,.69)[:,None])
    m.path('02 下颌 / 颌骨',[P(7.5,0,5.93),P(8.84,0,5.55),P(10.61,0,4.61),P(11.75,0,4.46),P(12.64,0,4.63)],
           [(1.82,.82),(1.714,.84),(1.68,.594),(1.32,.405),(1.149,.351)],'scale','jaw',n=26,steps=28,guide=y,facet=.77,rough=.031)
    m.path('02 下颌 / 口腔',[P(7.52,0,5.92),P(9.24,0,5.69),P(11.58,0,4.69),P(12.49,0,4.76)],
        [(1.61,.46),(1.58,.59),(1.16,.23),(.77,.061)],'black','jaw',n=22,steps=17,guide=y)
    for s in [-1.,1.]:
        eyes(m,P(9.97,s*2.32,7.31),s,.644,.97,False)
        m.lump('02 鼻 / 鼻孔',P(12.66,.92*s,6.48),(.32,.275,.155),'black','head',R=rot(0,.21,s*.56))
        # Paired ramming horns, projected forward and down. Root diameter and
        # arch curvature follow the same centreline from all four cameras.
        points=[P(7.19,1.46*s,8.071),P(8.03,2.27*s,9.127),P(9.72,3.24*s,9.28),P(11.56,3.96*s,9.084),
                P(13.06,4.01*s,8.47),P(14.39,3.59*s,7.557),P(15.12,2.89*s,7.087)]
        radii=[(1.21,1.39),(1.12,1.153),(.982,1.026),(.855,.848),(.562,.591),(.281,.32),(.019,.019)]
        m.path('04 撞角 / 象牙质主刃',points,radii,'tusk','head',n=42,steps=102,guide=y,flute=.044,rings=.059,rough=.037)
        for i in range(6):
            at=blend(points[1],points[2],.154*i)
            m.torus('04 撞角 / 生长环',at,(1.047-i*.021,1.113-i*.015),.057,'bone','head',unit(points[2]-points[1]),40,6)
        for k in range(4):
            m.leaf('03 颊甲 / 鳃盖',P(9.54-.44*k,2.03*s,7.41-.35*k),P(5.41-.59*k,s*(4.14-.09*k),9.04-.93*k),
                  x*.41+z,y*s,1.06,.56,'plate' if k%2==0 else 'scale','head',seed=10+k)
        # Unequal cusps interlock instead of making a perfect white zipper.
        for upper in [True,False]:
            for i in range(9):
                v=i/8.
                px=9.32+v*3.19+(.158 if not upper else 0.)
                py=s*(1.398-.118*v-.334*v*v)
                pz=5.97-.261*v+.113*np.cos(v*5.3) if upper else 5.67-.816*v-.232*np.sin(pi*v)
                h=(.538 if i%3 else .761)*(.8+.26*v)*(.89+.2*m.rng.random())
                r=.132+.042*(i%3==0)
                t=-1 if upper else 1
                points=[P(px,py*.87,pz-.31*t),P(px,py,pz+.06*t),P(px-.154,py*.93,pz+t*h)]
                m.path('02 颌齿 / 交错犬齿',points,[r*1.37,r*.99,.009],'tusk','head' if upper else 'jaw',n=10,steps=8,guide=y,flute=.056)
        for i in range(3):
            q=P(7.95-1.11*i,2.6*s,5.37)
            m.leaf('03 喉 / 鳞鬣',q,q+P(-.94,.37*s,-1.31),x,y*s,.61,.41,'shade','head',seed=i,detail=.65)
    for side in [-1,1]:
        m.path('02 下颌 / 下唇',[P(9.18,1.32*side,5.888),P(10.28,1.45*side,5.46),P(11.36,1.321*side,4.993),P(12.33,1.026*side,4.73),P(12.69,.44*side,4.638),P(12.7,0,4.61)],
            [(.251,.11),(.228,.155),(.23,.154),(.2,.163),(.176,.142),(.194,.12)],'shade','jaw',n=15,steps=26,guide=z)
        m.path('02 吻 / 上唇',[P(9.28,1.49*side,5.94),P(10.28,1.44*side,5.88),P(11.26,1.272*side,5.805),P(12.29,1.004*side,5.827),P(12.73,.48*side,5.829),P(12.81,0.,5.928)],
            [(.24,.13),(.216,.154),(.196,.177),(.142,.143),(.159,.108),(.142,.12)],'shade','head',n=14,steps=25,guide=z)
    for j in range(5):
        m.leaf('03 头甲 / 额嵴',P(11.3-1.34*j,0,7.42+j*.56),P(13.35-1.31*j,0,6.7+j*.618),y,z,
               1.23+j*.131,.633,'plate','head',seed=1.13*j,kind=2)

def refinement(m):
    from armour import tile
    isA=m.name=='A'
    if isA:
        # Fold the zygomatic planes down and out from the eyebrow.
        for side in (-1.,1.):
            for j in range(3):
                def cheek(t,u,h):
                    xyz=np.stack([18.21-.39*j-.11*u-2.78*t,side*(2.23+.18*j+1.57*t),11.01-.40*j+.34*u-.29*t+.24*t*t],-1)
                    return xyz+P(.58,.81*side,.05)*h[...,None]
                tile(m,'03 脸 / 颧褶',cheek,'skin','head',seed=5+j,stone=True,width=.326,grooves=False)
            def brow(t,u,h):
                base=np.stack([18.42-2.2*t-u*.31,side*(.17+3.72*t+.46*u),12.24+u*.663-.42*t+.58*np.sin(t*3.14)],-1)
                return base+P(.67,side*.31,.39)*h[...,None]
            tile(m,'03 脸 / 岩眉',brow,'scale','head',seed=33,stone=True,width=.78)
            m.path('02 头 / 重眉弓',[P(18.41,side*.19,11.73),P(18.51,side*1.13,11.92),P(18.34,side*2.12,12.063),
                P(17.92,side*2.96,12.08),P(16.54,side*3.37,12.1)],
                [(.15,.33),(.57,.57),(.48,.55),(.358,.51),(.082,.31)],'skin','head',n=22,steps=28,guide=z,facet=.72,rough=.04)
            m.path('02 头 / 颊褶',[P(18.12,side*1.39,11.13),P(18.08,side*2.09,10.80),P(17.86,side*2.8,10.82),
                P(17.29,side*3.19,10.73),P(16.25,side*3.58,10.48)],[(.11,.24),(.24,.34),(.22,.35),(.29,.26),(.04,.09)],'skin','head',n=16,steps=24,guide=z,rough=.067)
            for n in range(3):
                m.path('02 吻 / 皮褶',[P(20.18-.16*n,.12*side,10.79+.14*n),P(19.94-.26*n,.58*side,11.02+n*.137),
                   P(19.66-.21*n,1.19*side,10.86+n*.17),P(19.24-.17*n,side*1.62,10.58+n*.16)],
                   [.042,.13,.092,.033],'skin','head',n=8,steps=19)
            for n in range(3):
                q=P(17.86,side*.28,13.17+n*.42)
                def skull(t,u,h):
                    return q+np.stack((-1.13+1.91*t-1.40*u*u-.83*n,side*2.07*u,.41-.65*t-.41*u*u),-1)+P(.4,0.,.89)*h[...,None]
                tile(m,'03 脸 / 眉心岩甲',skull,'plate','head',seed=11+n,width=.72,stone=True)
        # Short and fine beard bundles curl below a solid chin.
        for (name,mat,bone),parts in m.parts.items():
            if bone in ['head','ear0','ear1','beard'] and not name.startswith('13'):
                for v,tri in parts:
                    v[:,0]=v[:,0]*1.025+.86
                    v[:,2]+=1.02-.078*(v[:,0]-17.)
                    if bone=='beard':
                        v[:,0]=v[:,0]*.96+.98
                        v[:,2]-=smooth(8.3,3.5,v[:,2])*.58
        return
    for sign in [1.,-1.]:
        # Sword-like orbital crest, layered cheek planes. Behind them the
        # jaw hinge is visibly recessed and the working teeth meet each other.
        def brow(t,u,h):
            p=np.stack([12.79-5.46*t-.69*u,sign*(1.+1.53*t-.59*u),6.74+2.59*t+u*.208],-1)
            return p+P(.04,.46*sign,.76)*h[...,None]
        tile(m,'03 眉 / 压眉刃',brow,'plate','head',seed=66,stone=False,width=.925)
        for k in range(3):
            def cheek(t,u,h):
                p=np.stack([10.35-.24*k-3.91*t+.24*u,sign*(1.84+1.34*t+.22*k),6.42-.32*k+.61*t+u*.422],-1)
                return p+P(.24,.864*sign,.22)*h[...,None]
            tile(m,'03 颧 / 盾鳞',cheek,'scale' if k else 'plate','head',seed=1+k,stone=False,width=.559)
        for k in range(6):
            def nasal(t,u,h):
                a=12.92-.85*k
                p=np.stack([a-1.1+t*1.45-.66*np.abs(u),sign*(.55+.54*k/6+u*.91),7.17+.55*k-.57*t-.29*u],-1)
                return p+P(.54,.19*sign,.76)*h[...,None]
            tile(m,'03 额甲 / 层片',nasal,'crest' if k%2 else 'scale','head',seed=k+7,stone=False,width=.56)
        # Interlocking incisor row along the front edge of the muzzle.
        for j in range(3):
            u=.209+j*.396
            for upper in [True,False]:
                base=P(12.796-.376*u**2 if upper else 12.536-.19*u*u,sign*(u if upper else u+.145),5.88 if upper else 4.74)
                d=-1. if upper else 1.
                m.path('02 齿 / 门牙',[base-z*.16*d,base+z*.12*d,base+z*(.651+.153*(j%2))*d-x*.096],[.144,.176,.011],'tusk','head' if upper else 'jaw',n=10,steps=9,guide=y)
        for j in range(3):
            q=P(9.32-j*.57,1.39*sign,5.4+.23*j)
            m.leaf('03 颌 / 下颌刃',q+x*.89,q+P(-2.14,sign*.42,-1.14),x-z,y*sign,.83,.426,'crest','jaw',seed=22+j)
    for i in range(4):
        def helm(t,u,h):
            p=np.stack([13.56-1.15*i-1.96*(1.-t)-.77*abs(u),u*(1.12+.26*i),6.53+i*.67+1.22*(1.-t)-.47*abs(u)],-1)
            return p+P(.53,0,.72)*h[...,None]
        tile(m,'03 额甲 / 矢纹',helm,'plate','head',seed=272+i,stone=False,width=.87)
