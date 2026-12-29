"""Named AF surfaces in the evaluated T-pose. Tag tables come from the
generator, before a primitive is subdivided for the editor and game."""
from dataclasses import dataclass
from runtime import CODES,VIEW,join,read,norm,unit,select,native,np,json,Path
from shape import Shape,read_cards
from dress import worn
from locator import locate
from grooming import make_hair

# Stable material regions of the native procedural costume.
PANEL={8:'Outfit.Cover.Shawl',9:'Outfit.Cover.Trim',11:'Outfit.Cover.Lining',
 18:'Outfit.Braid.Red',24:'Outfit.Cover.Clasp',25:'Outfit.Embroidered.Edge',
 31:'Outfit.Blouse',32:'Outfit.Vest',33:'Outfit.Clothes.Hem',34:'Outfit.Sole',
 35:'Outfit.Boot',36:'Outfit.Buckle',37:'Outfit.Cuff',38:'Outfit.Sash',
 40:'Outfit.Equip.Belt',41:'Suit.Clothes.Breeches',42:'Outfit.Seam',
 44:'Outfit.Shoe',46:'Outfit.Cover.Cape',47:'Outfit.Clothes.Overlap',
 48:'Outfit.Hem.Edge',49:'Outfit.Hem.Lining',50:'Outfit.Cover.Braid',51:'Outfit.Cover.Border'}
@dataclass
class Part:
    name:str
    v:np.ndarray
    f:np.ndarray
    material:int
    # Global AF vertex indices for exact skinning. Never bind by proximity.
    source:np.ndarray|None=None
    shut:np.ndarray|None=None
    locks:np.ndarray|None=None

    section:np.ndarray|None=None

    @property
    def mm(self):return self.v['p'].astype('d')*1000.
    def subset(self,idx,f):
        return Part(self.name,self.v[idx],f,self.material,
            self.source[idx] if self.source is not None else None,
            self.shut[idx] if self.shut is not None else None,
            self.locks[idx] if self.locks is not None else None,
            self.section[idx] if self.section is not None else None)

def compact(name,v,f,material):
    idx,local=np.unique(f.reshape(-1),return_inverse=True)
    return Part(name,v[idx],local.reshape(-1,3).astype('u4'),material,idx)

def body_parts(shape,v,f):
    material=shape.surfaceTags
    markers=locate(v,shape,shape.marks)
    eye=np.array(markers['origin'])
    chin=markers['marks']['menton'][2]
    # Cut the connected surface on a single neck ring. Every face is used
    # exactly once. The GM can show the entire bare mannequin beneath clothing.
    face=(v['p'][f,2].min(1)*1000.>chin-24.)&(abs(v['p'][f,0]).max(1)<154.e-3)
    ids=material[f[:,0]];pair=v['p'][f[:,0],0]
    group=np.where(face,1,0)
    group[np.isin(ids,[4,5,6])]=np.where(pair[np.isin(ids,[4,5,6])]<0,2,3)
    for tag,target in [(61,4),(3,5),(62,6),(63,7),(15,8)]:group[ids==tag]=target
    parts=[]
    for j,(name,channel) in enumerate([('Body',1),('Head',1),('Head.GlobeL',2),('Head.GlobeR',2),
                ('Head.Brow',6),('Head.Lash',6),('Head.LashTips',6),('Head.LowerLash',6),('Head.Waterline',6)]):
        t=f[group==j]
        if len(t):parts.append(compact(name,v,t,channel))
    assert sum(len(x.f) for x in parts)==len(f)
    return parts,eye,markers

def outfit(shape,items):
    v,f=items[0];m=shape.surfaceTags
    group=m[f[:,0]]
    parts=[]
    for tag,name in PANEL.items():
        sel=group==tag
        if sel.any():
            if shape.c.pattern!='postCape' and tag not in (31,41):name='Outfit.Boot.'+name.split('.')[-1]
            parts.append(compact(name,v,f[sel],int(v['rgba'][f[sel][0,0],3])))
    assert sum(len(p.f)for p in parts)==int(np.sum((v['part'][f[:,0]]&2)!=0))
    for name,(v,t) in zip(getattr(shape,'panels',[]),items[1:],strict=True):
        name=name if name.startswith('Outfit.') else 'Outfit.'+name
        parts.append(Part(name,v,t,int(v['rgba'][0,3])))
    return parts

class Cast:
    def __init__(self,root,code,*,direct=False):
        self.code=code;self.root=Path(root);self.folder=folder=self.root/'stage'/code
        db=read_cards(self.root/'stage/residents.json')
        self.shape=s=Shape(getattr(db,code));s.publish=True
        from bind_face import attach,prepare
        source=native((self.root/'base/studio-base.buf').read_bytes())
        v,f=s.surface(*source)
        frame,buf=attach(prepare(s.c,*source,False),s,v,f)
        self.chart=np.frombuffer(buf,'<u2',count=8*len(v)).reshape(-1,8)
        self.browSurface=np.frombuffer(buf,'<u2',offset=16*len(v)).reshape(81,289)
        self.rootInk=np.asarray(frame['rootInk'],'<f4')
        start,stop,a,b,d,peak=frame['brow']
        self.measure=np.array([frame['width'],frame['length'],frame['neck'],frame['socket'],
             frame['mouth'],frame['oral'],*frame['reference'][1:],start,peak,stop,frame['ipd'],
             a-s.detail.browHead,b-s.detail.browPeak,d-s.detail.browTail],'<f4')
        assert len(self.measure)==15 and len(self.chart)==len(v)
        self.skin,self.eye,self.marks=body_parts(s,v,f)
        self.lip=self.marks['marks']['stomion'][2]-self.eye[2]
        self.width=(s.m.mouth+s.detail.oralSpan)*.5
        self.chin=self.marks['marks']['menton'][2]-self.eye[2]
        self.optic=getattr(s,'optical',s.eye)-self.eye[2]
        self.pupil=self.marks['ipd']*.5
        if direct:
            from runtime import write
            folder.mkdir()
            write(folder/'left-head.buf',[(v,f)])
        else:
            base,tri=read(folder/'left-head.buf')
            if not np.array_equal(v,base) or not np.array_equal(tri,f):raise ValueError('Head not from current AF build '+code)
        pieces,h=make_hair(s,v,f)
        self.native,self.faces=native((self.root/'base/studio-full.buf').read_bytes())
        items=worn(s,self.native,self.faces,v)
        self.outfit=outfit(s,items)
        self.worn=items[0][0]
        if direct:
            # The resident cache consumes this evaluation directly. Standalone
            # publication still checks both independently exported packets.
            from bind_hair import bind
            data=np.concatenate([a for a,t in (*items,*pieces)])
            bind(folder,s,h,sum(len(a) for a,t in items),vertices=data)
        else:
            data,indices=read(folder/'left-full.buf')
            check,surface=join([*items,*pieces])
            if not np.array_equal(data,check) or not np.array_equal(surface,indices):
                raise ValueError('Rebuild AF mesh and bindings before publishing '+code)
        with np.load(folder/'hair.npz',allow_pickle=False) as hair:
            p=hair['parent'];t=hair['attach']
            paths=hair['guides'].astype('d')-self.eye
            n=len(p);assert n<=1360 and (p<np.arange(n)).all() and (p>=-1).all()
            self.guides=np.column_stack([hair['zone'],hair['mobile'],(np.arange(n)*.61803398875)%1,
                                         paths.reshape(n,-1)]).astype('<f4')
            self.branches=np.column_stack((p,t)).astype('<f4')
            binding=np.zeros((len(data),2),'<u2')
            binding[hair['vertex'],0]=hair['guide']+1
            binding[hair['vertex'],1]=np.rint(hair['t']*65535).astype('u2')
        self.hair=[]
        mid=sum(len(a)for a,t in items)
        for name,(a,t) in zip(h.model.mesh,pieces,strict=True):
            mask=np.arange(mid,mid+len(a));links=binding[mask]
            self.hair.append(Part(name,a,t,int(a['rgba'][0,3]),mask,locks=links))
            mid+=len(a)
        self.layers=[*self.skin,*self.hair,*self.outfit]
        self.parts={p.name:p for p in self.layers}
        assert mid==len(data) and len(self.parts)==len(self.layers)
        self.blink()

    def blink(self):
        from ScaleGM.portrait_data import closure
        surfaces={part.name:(part.mm-self.eye,part.f.astype('i'))for part in self.skin[1:]}
        # Separate lower lashes follow the lower lid, including the roots.
        k='Head.Waterline';extra=surfaces.get('Head.LowerLash')
        size=len(surfaces[k][0])
        if extra:surfaces[k]=(np.vstack([surfaces[k][0],extra[0]]),surfaces[k][1])
        delta=closure(surfaces,self.pupil,self.code)
        if extra:delta['Head.LowerLash']=delta[k][size:];delta[k]=delta[k][:size]
        for part in self.skin[1:]:
            part.shut=delta.get(part.name,np.zeros((len(part.v),2)))
            assert part.shut.shape==(len(part.v),2) and abs(part.shut).max()<32
