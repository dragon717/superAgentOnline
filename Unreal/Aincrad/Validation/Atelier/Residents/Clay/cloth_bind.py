"""Build all fabric transfer maps from current AF geometry and its T-pose joints."""
from pathlib import Path
import json,sys,hashlib
import numpy as np
from scipy.ndimage import map_coordinates,gaussian_filter1d
from scipy.spatial import cKDTree
from atelier import CODES,unit,norm,bell,ramp
from inspect_mesh import read
from resident_scale import intersection

W,H,CW,CH,N=9,16,17,19,24
TAU=2*np.pi
def lattice(surface,y,x,cyclic=False):
    xy=np.broadcast_arrays(y*(len(surface)-1),x*(surface.shape[1]-int(not cyclic)))
    return np.stack([map_coordinates(surface[:,:,i],xy,order=1,mode='grid-wrap' if cyclic else 'nearest') for i in range(3)],-1)

def section_ring(v,f,k,z,center,radius):
    e=intersection(v,f,z,k)
    e=e[norm(e-center)<radius]
    assert len(e)>7,(k,z,center,len(e))
    a,b=[j for j in range(3) if j!=k]
    e=e[:,[a,b]]
    origin=(e.max(0)+e.min(0))*.5
    p=e-origin
    angle=np.arctan2(p[:,1],p[:,0])
    target=np.arange(N)*TAU/N
    rho=gaussian_filter1d(np.interp(target,angle,norm(p),period=TAU),.68,mode='wrap')
    ray=np.zeros((N,3))
    ray[:,a]=np.cos(target);ray[:,b]=np.sin(target)
    o=np.array(center,float);o[[a,b]]=origin;o[k]=z
    return o,ray,o+ray*rho[:,None]

class Map:
    def __init__(self,root,code,af=None,record=None):
        self.code=code;self.i=CODES.index(code)
        self.file=root/'residents'/(code+'.glb')
        self.path=root/'cloth';self.path.mkdir(exist_ok=True)
        self.m=read(self.file)
        if record is None:
            records=json.loads((root/'residents/index.json').read_text())['items']
            record=next(row for row in records if row['id']==code)
        if record.get('source')!='AetherForge':raise ValueError('Expected AF dimensions')
        self.j={name:np.asarray(v,'d')[[0,2,1]]*[1.,-1.,1.]for name,v in record['jointsMm'].items()}
        self.af=af;self.uvmap={}
        self.cape='Outfit.Cover.Cape' in self.m
        self.v,self.f,_=self.m['Body']
        self.rig=[];self.bands=[]
        self.materials=[]
    def add(self,*x):
        for item in x:self.rig.extend(np.array(item).ravel().tolist())
    def build(self):
        j=self.j
        self.add(2601,self.i,int(self.cape),j['pelvis']*.001)
        for side in ['_l','_r']:
            for name in ['upperarm','lowerarm','hand']:self.add(j[name+side]*.001)
        mass=[1.06,.91,.97,1.05,1.19,.96,1.08,.93][self.i]
        for side in ['_l','_r']:
            hip,knee,heel,toe=[j[k+side]*.001 for k in ['thigh','calf','foot','ball']]
            self.add(hip,knee,.086*mass,.057*mass)
            self.add(knee,heel,.053*mass,.041*mass)
            self.add(heel,toe,.043*mass,.031*mass)
        h=j['pelvis']*.001
        self.add(h+[-.046,-.025,-.015],h+[.046,-.025,-.015],.091*mass,.091*mass)
        self.add(h,h+[0.,0.,.122],.078*mass,.061*mass)
        if self.code=='A02':
            # The AF courier uses an angular skirt chart and a rotated
            # satchel. A rectangular wardrobe grid loses the back seam.
            self.rig[0]=2602
            self.waist=float(self.m['Outfit.Clothes.Hem'][0][:,2].max())
            self.armBase=577;self.capeBase=1097;self.bandBase=1420
            self.add(np.zeros(576*4+323*3,'f'))
        else:self.panels()
        self.pressure()
        rig=np.asarray(self.rig,'<f4').tobytes()
        if self.code=='A02':
            if self.af is None:raise ValueError('Use the AF publisher to re-evaluate the courier UVs')
            from meshes import bind_figure,VIEW
            c=self.af
            src=c.native.copy()
            ids=c.shape.nativeIndex
            src['p'][ids]=c.worn['p'][:len(ids)]*1000
            baked=np.zeros(len(src),VIEW)
            rig=bind_figure(None,src,baked,{},True,template=self.rig)
            for part in c.outfit:
                track=baked[ids[part.source]]
                if not np.any(track['weights']):continue
                self.uvmap[part.name]=np.column_stack([track['indices'],track['weights'].view('<u2')])
        (self.path/(self.code+'.rig')).write_bytes(rig)
    def panels(self):
        self.waist=float(self.m['Outfit.Equip.Belt'][0][:,2].mean())
        # The original patterns are 61-row cloth strips. Cut into four
        # angular panels; duplicate only the physical stitching lines.
        folded=self.i==7
        surface=self.m['Outfit.Clothes.Hem'][0]
        cols=159 if folded else 168
        raw=surface[:61*cols].reshape(61,cols,3).astype(float)
        grid=[]
        upper=self.m['Suit.Clothes.Breeches'][0].astype(float)
        tree=cKDTree(upper)
        for panel in range(4):
            c=(np.arange(W)/(W-1)+panel%2)*.25
            if not folded:c=np.mod(.5+(1 if panel>=2 else -1)*c,1.)
            elif panel<2:c=1.-c
            points=lattice(raw,np.linspace(0,1,H)[:,None],c[None,:],not folded)
            for pt,gap in zip(points.reshape(-1,3),tree.query(points.reshape(-1,3))[0]):
                # Only the available exterior space is free for inward travel.
                self.add(pt*.001,np.clip((gap-9.)*.72,0.,115.)*.001)
            grid.append(points)
        self.hem=np.array(grid).reshape(-1,3);self.hemTree=cKDTree(self.hem)
        self.armBase=1+len(self.hem);self.capeBase=self.armBase+4*130
        self.bandBase=self.capeBase
        if self.cape:
            raw=self.m['Outfit.Cover.Cape'][0][:95*55].reshape(55,95,3)
            self.back=lattice(raw,np.linspace(0,1,CH)[:,None],np.linspace(0,1,CW)[None,:]).reshape(-1,3)
            self.add(self.back*.001);self.backTree=cKDTree(self.back);self.bandBase+=len(self.back)
    def pressure(self):
        j=self.j
        self.nodes=self.bandBase+5*N
        # Soft limits are local art controls in mm, not medical material data.
        limits=[8.8,5.6,6.9,5.3,9.1,5.5,5.9,5.0][self.i]
        self.band(2,self.waist,[0.,18.,self.waist],288.,limits,33.,1.5)
        for sg,s in [(-1,'_l'),(1,'_r')]:
            pos=j['hand'+s].copy();pos[0]-=sg*68.
            self.band(0,pos[0],pos,118.,min(3.7,limits*.46),24.,.75)
        for sg,s in [(-1,'_l'),(1,'_r')]:
            pos=j['thigh'+s].copy();pos[2]-=156.
            self.band(2,pos[2],pos,125.,limits*.72,44.,1.2,sg)
    def band(self,k,z,o,r,cap,width,gap,side=0):
        v,f=self.v,self.f
        if side:f=f[(v[f,0]*side>=-.1).all(1)]
        center,ray,points=section_ring(v,f,k,z,o,r)
        self.add(gap*.001)
        for n,v in zip(ray,points):
            limit=cap*(.83+.17*n[1]) if k==2 else cap*(.94+.06*n[2])
            if side:limit*=.62+.38*ramp(-.85,-.08,side*n[0])
            self.add(v*.001,n,limit*.001)
        self.bands.append((k,center,width,side))
    def encode(self,name,v):
        # Four sparse interpolation weights per vertex. Signed weights allow
        # adjacent soft tissue to move outward as a narrow band compresses.
        ix=np.zeros((len(v),4),'H');w=np.zeros((len(v),4),'f')
        x,y,z=v.T
        base=name.split('.')[-1]
        pressure=name=='Body' or name.startswith(('Suit.','Outfit.'))
        layers={'Hem','Overlap','Tunic','Apron','Edge','Tie','Faulds','HemGilt','Satchel','SatchelEdge','Pennon'}
        hard={'Sole','Welt','Last','Piping','Top','Fasten','Pauldron','Plate','ShoulderPlate','PlateInset','PlateEdge','Clasp','Chain','Greaves','Rivets','PlateCuff','Vambrace','Straps','Letter','Hammer','Pot','Spyglass','Phial','Fruit','Holder','Buckles','Fixings','CuffBinding'}
        if not pressure:return
        if name in self.uvmap:return self.uvmap[name].astype('<u2')
        if base in hard:return
        if pressure:
            for ind,(axis,o,width,side) in enumerate(self.bands):
                d=(v[:,axis]-o[axis])/width
                region=(abs(d)<3.7)
                if axis==0:
                    region&=np.hypot(y-o[1],z-o[2])<105.
                elif side:
                    if name not in ('Body','Suit.Clothes.Breeches'):continue
                    region&=(x*side>0)&(np.hypot(x-o[0],y-o[1])<144.)
                else:
                    region&=(np.hypot(x-o[0],y-o[1])<280.)
                ids=np.flatnonzero(region)
                if not len(ids):continue
                a,b=[k for k in range(3) if k!=axis]
                angle=np.mod(np.arctan2(v[ids,b]-o[b],v[ids,a]-o[a]),TAU)*N/TAU
                lo=np.floor(angle).astype('i')
                ix[ids,:2]=self.bandBase+ind*N+np.column_stack([lo,(lo+1)%N])%N
                q=d[ids]
                # A broad return lobe redistributes indentation on both sides.
                strength=(np.exp(-q*q)-.42*(np.exp(-((q-1.73)/1.12)**2)+np.exp(-((q+1.73)/1.12)**2)))/.923
                if side:strength*=ramp(1.,35.,abs(x[ids]))
                if axis==0:strength*=ramp(23.,38.,abs(self.j['hand_r'][0])-abs(x[ids]))
                if base in ('Belt','Loops','Sash'):strength=np.maximum(strength,.67)
                w[ids,:2]=np.column_stack([1.-(angle-lo),angle-lo])*strength[:,None]
        if self.code!='A02' and (base in layers or base in ('Cape','Braid','CapeGilt')):
            if base in ('Cape','Braid','CapeGilt'):
                if not self.cape:return
                tree=self.backTree;offset=self.capeBase
            else:tree=self.hemTree;offset=1
            dist,marks=tree.query(v,k=4)
            influence=1./(dist**2+10.)
            gain=1. if base!='Faulds' else .42
            if base=='Braid':gain=gain*ramp(70.,29.,dist[:,0])
            if base in ('Apron','Tie') and self.i==4:gain=ramp(215.,12.,dist[:,0])
            if base=='Tie':gain=.61
            weight=influence/influence.sum(1)[:,None]*np.broadcast_to(gain,len(v))[:,None]
            full=np.all(w[:,:2]==0,axis=1)
            ix[full]=marks[full]+offset;w[full]=weight[full]
            short=~full
            ix[short,2:]=marks[short,:2]+offset
            w[short,2:]=weight[short,:2]*np.sum(weight[short],1)[:,None]/np.maximum(weight[short,:2].sum(1)[:,None],1.e-8)
        if name=='Outfit.Blouse' or base in ('Drape','DrapeBand','DrapeGilt','Roll','RollEdge'):
            # Bind sleeves along the actual upper and lower humeral chains.
            for s,side in enumerate(['_l','_r']):
                sg=1 if s else -1
                for j,(pa,pb) in enumerate([('upperarm','lowerarm'),('lowerarm','hand')]):
                    a,b=self.j[pa+side],self.j[pb+side];delta=b-a
                    t=(x-a[0])/delta[0]
                    drape=base in ('Drape','DrapeBand','DrapeGilt')
                    ok=(t>=0)&(t<1.)&((abs(z-a[2])<155)|drape)
                    ids=np.flatnonzero(ok)
                    height=z[ids]-a[2]
                    if drape:height=np.maximum(-67.,height)
                    arc=np.mod(np.arctan2(y[ids]-a[1],height*sg),TAU)*12/TAU
                    col=np.minimum(11,np.floor(arc).astype(int))
                    row=9*t[ids];r=np.minimum(8,np.floor(row).astype(int))
                    ix[ids,2:]=self.armBase+(s*2+j)*130+np.column_stack([r*13+np.rint(arc).astype(int),(r+1)*13+np.rint(arc).astype(int)])
                    w[ids,2:]=np.column_stack([1-row+r,row-r])*.67
        if not np.any(w):return
        assert int(ix.max())<self.nodes and np.max(abs(w))<=1.01
        # Quantization at ~0.003% of one correction.
        packed=np.column_stack([ix,np.rint(w*32000).astype('<i2').view('<u2')]).astype('<u2')
        return packed
    def save(self):
        self.build()
        offset=0
        with (self.path/(self.code+'.map')).open('wb') as out:
            for k,(v,t,n) in self.m.items():
                block=self.encode(k,v.astype(float))
                if block is None:continue
                self.materials.append(dict(name=k,offset=offset,count=len(v)))
                block.tofile(out);offset+=block.nbytes
        meta=dict(id=self.code,nodes=self.nodes,parts=self.materials,mapBytes=offset,
                  meshBytes=self.file.stat().st_size,sha256=hashlib.sha256(self.file.read_bytes()).hexdigest(),
                  hasCape=self.cape,waistMm=self.waist)
        (self.path/(self.code+'.json')).write_text(json.dumps(meta,separators=(',',':'))+'\n')
        print(self.code,self.nodes,len(self.materials),offset,flush=True)
