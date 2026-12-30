"""Rebuild a skinned biped with the same sculpting primitives as giant fauna."""
import json,sys,time
from pathlib import Path
import numpy as np
from scipy.spatial import cKDTree
from scipy.interpolate import CubicSpline
from saurian import Saurian,Card,normal,smooth
from specimen import pack
from rigging import skeleton,skin
from walk import pose,step,animation
from drape import Drape

palette={'line':0x927e60,'rust':0xd59658,'lip':0xc0a76f,'hide':0x395654,'toe':0x435452,'finger':0x485956,'tail':0x375251,'ivory':0xe7ce98,'copper':0xbf6938,
    'belly':0xe4cf9c,'claw':0x584330,'leather':0x6f4434,'welt':0xb0774e,'red':0x863a29,'russet':0x985237,
    'brass':0xab7536,'gilt':0xe0b061,'thread':0xe0bb8c,'azure':0x189eac,'dark':0x172627,'pupil':0x171410,
    'rim':0x76948a,'amber':0xf5ad30,'light':0xffefd9,'weave':0x57636e,'cloth':0x697886}
def pigment(k):
    rgb=palette[k]
    return np.array([(rgb>>16)&255,(rgb>>8)&255,rgb&255],float)

def surface_color(m,p,n,card):
    q=np.tile(pigment(m),(len(p),1))
    a,b,h=p.T
    if m in ('hide','toe','finger','tail'):
        if m=='hide':
            breast=smooth(11,76,b)*smooth(1045,1220,h)*smooth(1844,1758,h)*smooth(196,132,abs(a))
            chin=smooth(10,87,b)*smooth(1811,1790,h)*smooth(1676,1733,h)
            arm=smooth(226,369,abs(a))*smooth(1628,1537,h)*smooth(1493,1528,h)*smooth(-40,25,b)
            mask=np.maximum.reduce((breast,chin,arm*.68))
        elif m=='tail':
            q0=np.linspace(0,7,1300)
            curve=CubicSpline(np.arange(8),card.centreline())(q0)
            arc=np.r_[0,np.cumsum(np.linalg.norm(np.diff(curve,axis=0),axis=-1))]
            u=arc[cKDTree(curve).query(p)[1]]/arc[-1]
            phase=2*np.pi*(8.7*u+2.5*u*u)+.21*np.sin(h*.081+a*.06)
            mask=smooth(.039,.156,u)*smooth(-.44,.32,np.sin(phase))
            mask=np.maximum(mask*.88,smooth(-.65,-.94,n[:,2])*.86)
        else:mask=np.zeros(len(p))
        q=q*(1.-mask[:,None])+pigment('belly')*mask[:,None]
        ridge=np.sin(.28*h+.082*b)*np.sin(.32*a-.18*b+.4*np.cos(h*.34))
        facet=(np.cos(a*.33+b*.17)+np.cos(h*.28+b*.29-a*.16)+np.cos(h*.28-b*.22+a*.15))
        ridge+=1.94*(smooth(-1.85,-.35,facet)-.57)
        grain=np.sin(a*4.917+h*5.47+b*7.716)
        q*=np.clip(1.+(.11*ridge+.093*grain)*(1.-.6*mask),.72,1.25)[:,None]
        if m=='hide':
            # From shoulder to dorsal surface blend into the darker spine.
            q*=(1.-.13*smooth(0,-80,b)+.09*smooth(300,344,b))[:,None]
            groove=smooth(12.,1.,abs(a))*smooth(84,155,b)*smooth(1614,1550,h)*smooth(1133,1215,h)
            q*=(1.-groove*.26)[:,None]
    elif m in ('leather','weave','russet','cloth','welt','red'):
        grain=np.sin(a*2.411+b*.757+h*.465)
        q*=(.96+.041*grain+.047*np.cos(a*.118-h*.316))[:,None]
    elif m in ('claw','ivory','copper'):q*=(.96+.08*np.sin(a*.43+b*.45+h*.32))[:,None]
    return q

def prepare(c,near):
    model=Saurian(c,near)
    r=skeleton(c)
    def parts():
        for (tag,tone,bone),pieces in model.parts.items():
            index=0;points=[];faces=[]
            for v,f in pieces:
                points.append(v);faces.append(f+index);index+=len(v)
            v=np.vstack(points).astype(float);f=np.vstack(faces);n=normal(v,f)
            weight=skin(v,bone,r,c)
            paint=surface_color(tone,v,n,c)
            yield tag,tone,v,f,n,paint,*weight
    lowest=min(p[:,2].min() for pieces in model.parts.values() for p,f in pieces)
    crown=max(p[:,2].max() for (key,_,_),pieces in model.parts.items() if key=='Hide' for p,f in pieces)
    factor=c.height/float(crown-lowest)*.001
    return model,r,list(parts()),factor,float(lowest)


def dress(model,r,regions,factor,lowest):
    drape=Drape(model,r,skin,animation(r,factor,lowest),factor)
    cloth=[]
    for (tag,tone,v,f,nrm,rgb,ids,weights),(_,_,bone) in zip(regions,model.parts):
        joints,values=drape.bind(tag,bone,v,ids,weights)
        cloth.append((tag,tone,v,f,nrm,rgb,joints,values))
    return drape,cloth


def evaluate(c,out,near,proof=False):
    start=time.monotonic()
    model,r,regions,factor,lowest=prepare(c,near)
    name='M02'+('' if near else '-view')+'.glb'
    meta=dict(units='m',stance='T',crownMm=c.height)
    b,n=pack(out/name,regions,r,factor,lowest,meta,skinned=False)
    if near:
        drape,cloth=dress(model,r,regions,factor,lowest)
        extra=dict(meta,anatomicalJoints=len(r.rest),clothJoints=len(drape.rig.rest)-len(r.rest),NeDO=drape.report)
        print('NeDO',json.dumps(extra,sort_keys=True),flush=True)
        pack(out/'M02-rig.glb',cloth,drape.rig,factor,float(lowest),extra,clip=(drape.times,drape.tracks))
        if proof:
            for frame in [0,9,18,28,41]:
                _,world,_=step(r,frame/48.)
                world=drape.pose(world,frame)
                def posed():
                    for tag,tone,v,f,nrm,rgb,ids,weights in cloth:
                        q,normalPose=pose(v,nrm,ids,weights,drape.rig,world)
                        q[:,1]-=world['pelvis'][0][1]
                        yield tag,tone,q,f,normalPose,rgb,ids,weights
                pack(out/f'M02-s{frame}.glb',posed(),r,factor,float(lowest),meta,skinned=False)
    print(name,len(r.rest),'joints',n,'triangles',b,'seconds',round(time.monotonic()-start,2),flush=True)
    reach=max(float(np.ptp(v[:,0])) for tag,tone,v,*_ in regions if tag in ('Nail','Finger'))*factor*1000
    return b,n,reach

def build(out,c,proof=False):
    out.mkdir(parents=True,exist_ok=True)
    box,n,reach=evaluate(c,out,True,proof);low,preview,other=evaluate(c,out,False)
    error=float(np.max(np.abs(np.array([box['max'],box['min']])-np.array([low['max'],low['min']]))))
    entry=dict(id='M02',name='类人蜥蜴',kind='monster',glb='M02.glb',previewGlb='M02-view.glb',pose='T',heightMm=c.height,
        topMm=box['max'][1],spanMm=reach,lengthMm=box['max'][2]-box['min'][2],
        topLabel='含冠棘最高点',boundsMm=box,previewTriangles=preview,triangles=n,revision='AF · 双足及尾链',lodMm=error)
    print('maximum dimension change (mm)',error)
    (out/'index.json').write_text(json.dumps(dict(version=1,units='m',items=[entry]),ensure_ascii=False,indent=2)+'\n')
    if max(error,abs(other-reach))>5:raise ValueError('LOD shift exceeds 5 mm')
if __name__=='__main__':build(Path(sys.argv[1]),Card(),'--proof' in sys.argv)
