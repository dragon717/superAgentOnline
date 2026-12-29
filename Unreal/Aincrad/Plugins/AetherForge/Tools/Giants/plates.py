from faces import *
from armour import *

def pilgrim_shell(m):
    mantle(m);bracers(m)
    # Heavy tail. Successive plates scale with each articulated segment.
    def tail(t):
        return P(-11.05-12.86*t,.36*np.sin(t*4.25),9.15-4.97*t**2.27)
    steps=np.linspace(0.,1.,19)
    m.path('08 尾 / 柔性尾根',[tail(v) for v in steps],[(4.59*(1-v)**.74+.31,3.16*(1-v)**.87+.17) for v in steps],
           'shade','tail',n=36,steps=88,guide=y,rings=.092,rough=.034)
    for j in range(10):
        t=j/10.;r=1-t
        for sign in (0,1,-1):
            q=tail(t)+z*(2.44*r*(1-.46*abs(sign)))+y*sign*3.5*r
            tip=tail(t+.141)+z*(2.7*r*(1-.73*abs(sign)))+y*sign*3.03*r
            m.leaf('08 尾 / 覆瓦',q+x*1.18*r,tip,x*.09+y-z*.38*sign,z+y*sign,2.98*r+.26,.89*r+.19,'plate','tail',seed=j+sign*.57,kind=2)
def warden_shell(m):
    mantle(m);bracers(m)
    # The dorsal knives lean back. Long anterior facets, a concave back and
    # lateral buttresses are all cut from one closed sculpted volume.
    blades=[(8.75,6.48,9.11,13.23,1.33),(6.54,2.96,9.21,15.951,2.117),
           (4.04,.52,9.27,15.03,2.031),(1.18,-1.48,9.11,13.7,1.786),
           (-.95,-3.48,8.92,12.48,1.72),(-3.01,-5.14,8.82,11.82,1.67),
           (-4.92,-6.62,8.54,10.92,1.36),(-6.47,-7.98,8.30,10.14,1.23),
           (-7.81,-9.08,7.82,9.24,1.02),(-8.96,-10.44,7.28,8.21,.936)]
    def dorsal(i,base,tip,width,thick,seed,tag,side=0.,key='body'):
        t=np.linspace(0.,1.,39);q=np.arange(28)[None,:]*2*pi/28
        rows=[]
        for u in t:
            k=(1.-u)**.851+.004
            v=base+(tip-base)*P(.232*u+.768*u**1.96,u**.91,u)
            xx=skew(np.cos(q.ravel()),.89)
            yy=skew(np.sin(q.ravel()),.91)
            win=1.-.084*np.sin(2*pi*u)
            long=xx*(width*k*win)
            ridge=(.51+.38*(1.-abs(xx))+.118*np.cos(xx*14.28-1.37*u)+.037*np.cos(34.*xx+2.6*u))
            th=yy*thick*((1.-u)**.87+.003)*ridge
            g=v+long[:,None]*x+th[:,None]*y
            g+=z*(long*(.17+.087*math.cos(4*u)))[:,None]
            g+=x*(.036*np.sin(7*u+24*xx)*(1.-u))[:,None]
            rows.append(g)
        m.lathe(tag,rows,'crest' if not side else 'scale',key)
        for j in [6,8,20,22]:
            pts=np.array(rows)[:,j,:]
            m.path(tag+' / 窄脊',pts,[.04*thick,.065*thick,.039*thick,.004],'plate',key,n=6)
    for i,(xb,xt,zb,zt,w) in enumerate(blades):
        pivot=P(xb,0,zb-.48)
        dorsal(i,pivot,P(xt,0,zt),w,1.1-.05*i,i,'08 背棘 / 主刀锋')
        for s in [-1.,1.]:
            if i<8:
                tip=P(xt+.33,s*(1.69-.088*i),zb+(zt-zb)*.694+.34)
                dorsal(i,pivot+P(.26,s*(1.13-.05*i),-.28),tip,w*.8,.625-.031*i,i,'08 背棘 / 分刃',s)
            def seat(u,v,g):
                return pivot+np.stack([1.84-u*3.72,s*(.61+.73*v+.93*u),.61+.32*np.sin(u*pi)-.42*v],-1)+P(0,.45*s,1.)*g[...,None]
            tile(m,'08 背棘 / 甲座',seat,'plate','body',seed=42+i,stone=False,width=.59,grooves=False)
    # Tip coils up in plan and profile. Keep the tail grounded by inertia,
    # taper every succeeding row, and keep the underside free to bend.
    def tail(t):
        return P(-6.14-15.13*t,1.17*math.sin(t*pi),6.18-2.52*math.sin(t*1.73)**1.5+1.98*t**11)
    t=np.linspace(0.,1.,27)
    m.path('09 尾 / 长肌',[tail(k) for k in t],[(2.43*(1-u)**1.26+.081,2.169*(1-u)**1.23+.06) for u in t],
           'shade','tail',n=32,steps=112,guide=y,rings=.073,rough=.018)
    for j in range(16):
        t=.932*(1-(1-j/16.)**1.29);r=1.-t
        for side in [-1.,1.,0.]:
            def tailScale(u,w,g):
                param=np.clip(t-.033*r+u*(.155*r+.048),0.,.991)
                base=np.array([tail(n) for n in param])
                phi=1.11+.89*w+.21*u if side!=0 else .78*w
                height=2.01*(1.-param)**1.31+.06
                thickness=2.46*(1.-param)**1.26+.08
                return base+np.stack([-.767*u*r,(side if side else 1.)*np.sin(phi)*(thickness+g),np.cos(phi)*(height+g)],1)
            tile(m,'09 尾 / 侧棱',tailScale,'scale' if j%2 else 'plate','tail',seed=int(12*side+j+1),stone=False,width=.569*r+.052,grooves=j<10)
        if 0<j<13:
            q=tail(t)+z*1.42*r
            dorsal(j,q,q+P(-2.047*r,0,2.348*r),.942*r,.524*r,120+j,'09 尾 / 尾棘',0.,'tail')
