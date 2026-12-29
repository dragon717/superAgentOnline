from plates import *
def small_bell(m,at,scale,key,tag='10 钟楼 / 钟'):
    ratios=[[0.,.11],[-.03,.16],[-.12,.18],[-.17,.26],[-.21,.29],[-.31,.3],[-.51,.35],[-.69,.392],[-.79,.47],[-.86,.535],[-.92,.56],[-.96,.51],[-.94,.44],[-.84,.42],[-.74,.336],[-.55,.29],[-.24,.24]]
    m.path(tag,[at+z*h*scale for h,r in ratios],[r*scale for h,r in ratios],'bronze',key,n=30,guide=x)
    m.path(tag+'舌',[at,at-z*1.1*scale],scale*.063,'iron',key,n=9)
    m.lump(tag+'舌',at-z*1.08*scale,(.103*scale,)*3,'bronze',key,n=12,m=8)
    for h,r in [(.283,.3),(.601,.376),(.652,.388),(.875,.546)]:
        m.torus(tag+'腰线',at-z*h*scale,(r*scale,r*scale),.017*scale,'rim',key,z,28,6)
def arch(m,base,angle,span,h,side,n=13,broken=0):
    U=rot(0,0,angle)@x;V=rot(0,0,angle)@y
    p=base+z*h;radius=span*.5
    for k in range(n-broken):
        a=(k+.5)*pi/n
        d=U*np.cos(a)+z*np.sin(a)
        big=k==n//2
        for inner,band in enumerate([(radius,.76,.9),(radius-.45,.167,1.06),(radius+.41,.16,1.07)]):
            r,w,depth=band
            if span<3.7:r=radius+(r-radius)*.76;w*=.74
            size=(w*(1.29 if big and not inner else 1.),depth*(1.077 if big else 1.),r*pi/n*1.01)
            M=rot(0,0,angle)@rot(0,-a,0.)
            m.block('11 拱廊 / 拱券' if not inner else '11 拱廊 / 束带',p+d*r,size,
                    'stone' if (k+side)%3 else 'stone2','body',.041 if not inner else .023,M,.193)
    # Recessed stone over the arch, keep an open passage and no blind box.
    if not broken:
        for k in range(10):
            off=(k-4.5)*.1*span
            roof=(radius+.256)
            rim=math.sqrt(max(0.,(radius+.32)**2-off**2))
            if roof>rim:
                m.block('11 拱廊 / 肩墙',p+U*off+z*((roof+rim)/2),(span*.101,.676,roof-rim+.19),'stone2','body',.031,rot(0,0,angle),.23)
def pillar(m,base,height,w,idx):
    # Alternating drums with a stepped foot, capital and narrow flutes.
    for i in range(4):
        h=(height-.66)/4.
        m.block('11 拱廊 / 叠石方柱',base+z*(.35+h*(i+.5)),(w,w*1.02,h-.01),
                'stone' if idx%2 or i%2 else 'stone2','body',.074,None,.21)
    for i,(lift,width,h) in enumerate(((.076,1.36,.16),(.209,1.24,.125),(.363,1.15,.203),
                      (height-.36,1.12,.19),(height-.231,1.16,.103),(height-.094,1.34,.162),(height+.04,1.39,.094))):
        m.block('11 拱廊 / 柱础与柱头',base+z*lift,(w*width,w*width,h),'pale' if i%2 else 'stone2','body',.029,None,.17)
    for a in np.arange(4)*pi*.5:
        v=unit(x*np.cos(a)+y*np.sin(a))
        m.path('11 拱廊 / 肋', [base+v*w*.5+z*t for t in [.51,height-.53]],.059,'pale','body',n=7)
    for s in [-1,1]:
        at=base+P(0,.671*s*w,height-.33)
        m.torus('11 拱廊 / 柱头纹饰',at,(.158,.158),.041,'stone','body',y,16,6)
def finial(m,at,d):
    m.path('12 钟阁 / 风标',[at+z*q for q in [0,.29*d,.58*d]],[.117*d,.069*d,.013*d],'bronze','body',n=9)
    m.lump('12 钟阁 / 风标',at+z*.21*d,(d*.12,)*3,'rim','body',n=12,m=7)
def ruins(m):
    rng=m.rng
    # 24 m saddle, anchored in the shoulders, rear cut back to follow the hip.
    for i in range(14):
        u=i/13.;xp=-12.17+i*1.817
        half=4.59-.79*(max(0.,.29-u)/.29)**2
        for sy in (-1,1):
            m.block('10 鞍座 / 边梁',P(xp,sy*(half-.34),16.38),(1.82,.986,1.27),'stone2' if i%2 else 'stone','body',.084,None,.32)
            for h,w in [(15.74,1.19),(16.97,1.12),(17.99,1.19)]:
                m.block('10 鞍座 / 压檐',P(xp,sy*(half-.34),h),(1.801,w,.218),'pale','body',.046,None,.19)
            for n in range(2):
                m.block('10 鞍座 / 腰石',P(xp,sy*(half-.34),17.28+.433*n),(1.782,.985,.425),
                      'stone' if (n+i)%2 else 'stone2','body',.055,None,.26)
        for j in range(5):
            m.block('10 鞍座 / 铺石',P(xp,(j-2)*(half-.64)*.404,17.38),(1.81,(half-.64)*.41,1.26),
                    'stone' if (i+j)%4 else 'stone2','body',.06,None,.32)
    for i in range(9):
        m.block('10 鞍座 / 埋脚石',P(-11.35+i*2.67,0,15.49), (2.68,8.36,2.01),'stone2','body',.157,None,.20)
    lo=-7.98;space=5.25;high=2.425;zbase=18.055;half=3.18
    for n,s in enumerate((-1,1)):
        for j in range(4):
            at=P(lo+space*j,s*half,zbase)
            pillar(m,at,high,1.51,j)
            if j<3:arch(m,at+x*space/2,0,space,high,n)
        for j in range(15):
            at=P(lo-.248+(j+.5)*(3*space+.49)/15,s*half,zbase+high+3.06)
            m.block('11 拱廊 / 檐石',at,(1.074,1.36,.32),'stone','body',.051,None,.23)
            if j not in (3,7,12) and j%2==0:m.block('11 拱廊 / 残垛',at+z*.432,(.739,.86,.617),'stone2','body',.071,None,.33)
    # The one frontal opening and two narrower rear openings share corners
    # with the same three longitudinal bays.
    arch(m,P(lo+space*3,0,zbase),pi/2,2*half,high-.218,1,15)
    pillar(m,P(lo,0,zbase),high,1.02,2)
    for s in [-1,1]:arch(m,P(lo,s*half/2,zbase),pi/2,half,high,1,9)
    for j in range(19):
        pt=P(lo,0,21.71)+P(0,((j%6)-2.5)*1.178,.77*(j//6))
        if j//6==1 and j%6==4:continue
        m.block('11 拱廊 / 后墙',pt,(1.012,1.17,.77),'stone','body',.064,None,.33)
    for j in range(17):
        for k in range(6):
            if 4<j<14 and 0<k<5:continue
            m.block('11 拱廊 / 露台',P(lo+.39+j*.947,(k-2.5)*1.104,23.55),(.931,1.088,.316),'stone2' if k%3==0 else 'stone','body',.039,None,.25)
    center=P(-6.19,0,23.67)
    for zz,rad,th in [(0,1.94,.25),(.21,1.91,.132),(1.98,1.92,.25),(2.15,1.96,.17)]:
        m.path('12 钟阁 / 八角承台',[center+z*zz,center+z*(zz+th)],rad,'stone','body',n=8,guide=x)
    for i in range(8):
        theta=i*pi/4
        point=center+P(math.cos(theta),math.sin(theta),0)*1.59
        m.path('12 钟阁 / 细柱',[point+z*.245,point+z*2.064],.192,'pale','body',n=10)
        for level in [.408,1.86]:
            m.path('12 钟阁 / 柱头',[point+z*(level-.081),point+z*(level+.084)],.273,'stone','body',n=8)
        m.path('12 钟阁 / 伞脊',[point+z*2.27,center+z*3.66],[.078,.04],'iron','body',n=6)
    m.path('12 钟阁 / 锥顶',[center+z*2.24,center+z*2.35,center+z*3.06,center+z*3.78],
        [1.991,2.047,.824,.126],'roof','body',n=8,guide=x)
    for i in range(8):
        d=P(np.cos(i*pi/4),np.sin(i*pi/4),0.)
        m.path('12 钟阁 / 锥顶棱',[center+z*2.35+d*2.047,center+z*3.06+d*.824,center+z*3.76+d*.132],[.081,.057,.032],'bronze','body',n=7)
    finial(m,center+z*3.75,.91)
    small_bell(m,center+z*2.02,1.36,'body')
    # Hollow broken turret, individual stones with an interrupted upper rim.
    for k in range(4):
        for i in range(12):
            if k==3 and i in (1,2,3,6,7,8,9,10,11):continue
            if k==2 and i in (8,9,10):continue
            theta=(i+.5*(k%2))*pi/6
            pos=P(5.66,1.33,23.96+.54*k)+P(np.cos(theta),np.sin(theta),0)*1.41
            m.block('12 遗迹 / 断塔',pos,(.61,.77,.546),'stone2' if i%3==0 else 'stone','body',.077,rot(0,0,theta),.32)
    for j,(px,py,h) in enumerate([(-8.964,-3.1,2.04),(-1.42,-3.15,1.18),(4.21,-3.11,3.06)]):
        base=P(px,py,23.64)
        m.path('13 经幡 / 杆',[base,base+z*h],[.087,.052],'iron','body',n=8)
        finial(m,base+z*h,.49)
        for section in [0.,-.285]:
            rows=[]
            for t in np.linspace(0,1,32):
                p=base+P(-4.88*t,.24*np.sin(t*10+px),h-.28+section-.51*t-.49*t**2+.11*np.sin(t*10.1+section*3+px))
                a=(.108+.228*(1.-t))*(1.-.52*t)
                rows.append([p+P(.01,k*.023,l*a) for k,l in [(-1,-1),(1,-1),(1,1),(-1,1)]])
            m.lathe('13 经幡 / 长尾',np.array(rows),'flag','flag')
    for side in [-1,1]:
        for idx,px in enumerate([-8.65,-2.77,3.02,9.37]):
            pos=P(px,side*4.76,18.117)
            m.strap('13 锚具 / 铁搭扣',[pos+P(.0,-side*.69,.02),pos+P(0,0,-.27),pos+P(.04,side*.25,-1.03),
                pos+P(.21,side*.76,-1.854)],.312,.145,y*side,'iron','body')
            m.lump('13 锚具 / 铜钉',pos+P(.02,side*.367,-.467),(.157,.184,.179),'rim','body',n=14,m=8)
            r=pos+P(.13,side*.91,-2.134)
            m.torus('13 锚具 / 承重扣',r,(.615,.473),.143,'bronze','body',y,26,9)
            if idx in (0,2):
                chain=[r-z*.451,r+P(-.36,side*1.29,-.961),r+P(-.82,side*3.26,-2.86),r+P(-1.08,side*4.18,-5.47)]
                m.path('13 锚具 / 钟带',chain,[(.206,.085)]*4,'iron','body',n=8,steps=19,guide=x,facet=.58)
                small_bell(m,chain[-1],1.19,'body','13 锚具 / 腰铃')
            else:
                m.strap('13 锚具 / 短绸',[r-z*.433,r+P(-.21,side*.86,-.97),r+P(-.19,side*1.22,-1.874)],.387,.053,x,'flag','body',11)
    for side in (1,-1):
        for i in range(22):
            xx=rng.uniform(-12.,8.07)
            # Swept roots and a few house-leek leaves break the regular masonry.
            p=P(xx,side*4.12,16.69);steps=int(rng.integers(4,11))
            vine=[p]
            for j in range(steps):
                v=vine[-1]+P(rng.normal(-.073,.18),side*(.22+rng.random()*.18),-.22-rng.random()*.18)
                vine.append(v)
                if j>1 and rng.random()>.52:
                    m.leaf('14 植生 / 叶片',v,v+P(.24*math.cos(i*j),side*.193,-.268),x,y*side,.144,.106,'vine','body',seed=i+j,detail=.6)
            m.path('14 植生 / 垂根',vine,[.095,.071,.017],'vine','body',n=6,steps=steps*2)
    for side in [-1,1]:
        chain=[P(12.11,side*3.51,11.61),P(12.98,side*3.95,8.53),P(13.47,side*2.57,6.47),P(13.73,0.,6.05)]
        m.path('13 颈钟 / 皮带',chain,[(.22,.13)]*4,'iron','head',n=10,steps=31,guide=x)
    small_bell(m,P(13.73,0,6.04),1.53,'neckbell','13 颈钟 / 钟')
