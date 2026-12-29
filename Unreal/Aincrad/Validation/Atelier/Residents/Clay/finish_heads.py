"""Resident art palette and deterministic strand sampling."""
import numpy as np
from atelier import mix,unit,ramp
from likeness import STUDIES

PALETTE=[
 ('e7ad8c','211b23','633822','1b5756','cba167','a94f43'),
 ('efbea5','4d3025','583b2a','812327','e3ad54','bf5a50'),
 ('f1c5b8','2d222e','67412b','8aaccc','e3be72','b45256'),
 ('cd8762','bea288','b97826','213836','b8914a','9c4742'),
 ('e6b9a6','27243d','5c5868','712431','a58255','994f4a'),
 ('f3c9ac','73452b','758342','384a33','bb9458','b36852'),
 ('e7bfbb','aea8bf','5384b2','1b2a45','c6b38e','9b565b'),
 ('edc0b0','50304f','a97531','44294b','e4b669','ab5a50')]
def col(hexcode):
    x=np.array(list(bytes.fromhex(hexcode)))/255.
    return np.where(x<.04045,x/12.92,((x+.055)/1.055)**2.4)
def tint(rgb,c,w):
    return mix(rgb,col(c) if isinstance(c,str) else c,np.clip(w,0.,1.)[:,None])
def eye_paint(i,k,v):
    s=STUDIES[i];side=1 if k.endswith('R') else -1
    x=v[:,0]-side*(s.pupils*s.mm*.5-.26);z=v[:,2]-.09
    a=np.arctan2(z,x);r=np.hypot(x,z)/(s.iris*1.088)
    tint0=col(PALETTE[i][2])
    glint=.83+.18*np.cos(a*44.+r*5.)+.12*np.sin(a*29-r*8)
    iris=(tint0[None,:]*(.32+1.17*ramp(.81,-.75,z/s.iris)[:,None]))*glint[:,None]
    iris=tint(iris,'341f25',ramp(.74,.974,r)*.88)
    iris=tint(iris,'130d15',ramp(.575,.439,r))
    iris=tint(iris,'d9ccbf',np.maximum(ramp(.98,1.089,r),ramp(6,1,v[:,1])))
    iris*=1.-.36*ramp(1.,5.3,z)[:,None]
    return iris
def strands(pts,center,count,rng):
    n,colcount,_=pts.shape
    t=np.linspace(0.,1.,n)
    waves=[]
    for j in range(count):
        f=(j+rng.random())*colcount/count+rng.uniform(-.7,.7)*t
        a=np.floor(f).astype(int)
        u=np.arange(n)
        q=mix(pts[u,a%colcount],pts[u,(a+1)%colcount],(f-a)[:,None])
        delta=q-center
        h=(.41+rng.random()*1.46)*np.sin(t*3.14159)
        wild=(j%11==0)
        if wild:h+=rng.uniform(2.1,6.8)*np.sin(t*3.14159)**2
        q+=unit(delta)*h[:,None]
        q+=np.sin(t[:,None]*3.14159)*np.sin(t[:,None]*9.+rng.random()*3.)*rng.uniform(-.48,.48,(1,3))
        if wild:q+=t[:,None]**4*rng.uniform(-6.,6.,(1,3))
        waves.append(np.stack([np.interp(np.linspace(.04,.989,16),t,x) for x in q.T],1))
    return waves
