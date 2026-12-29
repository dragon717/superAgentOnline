"""Loopback adapter for the shared AF resident workbench. No game assets are overwritten."""
import copy,functools,hashlib,json,struct,subprocess,sys,tempfile,threading
from pathlib import Path
import numpy as np
from runtime import UE,CODES,HERE,Mesh,read,write,native,select,STUDIES,PLATES
from shape import Shape,read_cards
from grooming import make_hair,dress_fibres
from dress import worn
from features import validate,GROUPS
from locator import locate
from bind_hair import bind as bind_locks
from model import glb
NATIVE=UE/'Validation/Atelier/Residents/NeDO'
sys.path.append(str(NATIVE))
import bind as contact
import solve as takes
import bind_face

WEB={'/residents/recipe.js':'recipe.js','/residents/recipe.css':'recipe.css','/residents/sculpt.js':'sculpt.js','/residents/sculpt.vert':'sculpt.vert','/residents':'desk.html','/residents/':'desk.html','/residents/desk.js':'desk.js',
     '/residents/desk.css':'desk.css','/residents/hair.js':'hair.js',
     '/residents/review.js':'review.js','/residents/field.js':'field.js','/residents/terms.js':'terms.js','/residents/concept.js':'concept.js'}
MIME={'.vert':'text/plain; charset=utf-8','.js':'text/javascript; charset=utf-8','.css':'text/css; charset=utf-8','.html':'text/html; charset=utf-8'}
BIN='application/octet-stream'
def encoded(v):return json.dumps(v,ensure_ascii=False,separators=(',',':'),allow_nan=False).encode('utf-8')
def pack(meta,*blocks):
    data=encoded(meta);data+=b' '*(-len(data)%4)
    return b''.join([struct.pack('<I',len(data)),data,*blocks])
def packet(v,t):return Mesh(v,t.reshape(-1)).packet()

class Room:
    def __init__(self,binary,work):
        self.binary=binary
        self.cards=read_cards()
        self.work=Path(work);self.work.mkdir(exist_ok=True,parents=True)
        self.lock=threading.RLock()
        self.compile_lock=threading.Lock()
        self.names=tuple(CODES)
        self.clips={name:takes.inputs(name).astype(float).tolist() for name in ('turn','stop','gust')}
        self.seeds={k:vars(validate(getattr(self.cards,k).detail)) for k in self.names}
        self.data=dict(rows=GROUPS,defaults=self.seeds,clips=self.clips,
            names={k:getattr(self.cards,k).name for k in self.names})
        self.data['art']={k:[p.cx,study.eye,study.chin,study.mm,(p.oblique[0]+p.oblique[1])*.5,
                              p.oblique[2],p.tip_x,p.profile[1],study.projection]
                          for k,p,study in zip(self.names,PLATES,STUDIES)}
        self.revision=hashlib.sha256()
        for f in [binary,UE/'Source/Aincrad/Play/AF/ResidentCards.inl',*sorted(HERE.glob('*.py')),
                  NATIVE/'bind.py',NATIVE/'solve.py',
                  *sorted((NATIVE.parent/'Clay').glob('*.py')),NATIVE.parent/'Clay/ScaleGM/guide_data.py']:
            self.revision.update(f.read_bytes())
        self.cache=self.work/self.revision.hexdigest()[:15]
        self.cache.mkdir(exist_ok=True)
        # Two most recent custom builds live only for this editing session.
        # The export, portrait and solver views must see the same evaluation.
        self.drafts=functools.lru_cache(maxsize=2)(self._draft)
    @functools.lru_cache(maxsize=4)
    def base(self,dressed,tier):
        b=subprocess.check_output([self.binary,'--out','-','--wear','full' if dressed else 'base',
                 '--hair','off','--tier',tier],timeout=25)
        return native(b)
    @functools.lru_cache(maxsize=4)
    def chart(self,code,dressed):
        return bind_face.prepare(getattr(self.cards,code),*self.base(dressed,'studio'),dressed)
    def _object(self,data):
        k=data.get('code')
        if not isinstance(k,str) or k not in self.names:raise ValueError('code')
        card=copy.copy(getattr(self.cards,k))
        changes=data.get('values',{})
        if type(changes) is not dict:raise ValueError('values')
        card.detail=validate({**self.seeds[k],**changes})
        return Shape(card)
    def _normalized(self,shape):
        return vars(shape.detail)==self.seeds[shape.c.id]
    def _default(self,k):return self.cache/k
    def _head(self,shape,tier='studio'):
        v,f=self.base(False,tier)
        mesh=shape.surface(v,f)
        return mesh,shape.marks
    def _make(self,folder,shape):
        folder.mkdir(parents=True,exist_ok=True)
        (v,t),marks=self._head(shape)
        write(folder/'left-head.buf',[(v,t)])
        layers,h=make_hair(shape,v,t)
        body=worn(shape,*self.base(True,'studio'),v)
        write(folder/'left-full.buf',[*body,*layers])
        bind_locks(folder,shape,h,sum(len(v) for v,t in body))
        info=contact.write_binding(folder,folder/'bind.bin')
        record=folder/'complete.tmp'
        record.write_bytes(encoded(dict(marks=marks,**info)))
        record.replace(folder/'meta.json')
    def _draft(self,code,values):
        shape=self._object(dict(code=code,values=dict(values)))
        work=tempfile.TemporaryDirectory(dir=self.cache)
        try:self._make(Path(work.name),shape)
        except BaseException:
            work.cleanup()
            raise
        return work
    def _full(self,shape):
        if not self._normalized(shape):
            return Path(self.drafts(shape.c.id,tuple(vars(shape.detail).items())).name)
        folder=self._default(shape.c.id)
        if not (folder/'meta.json').is_file():self._make(folder,shape)
        return folder
    def _tags(self,shape,mesh,marks):
        return dict(code=shape.c.id,height=shape.b.height,chin=shape.chin,**locate(mesh[0],shape,marks))
    def _mesh(self,shape,kind,tier):
        k=shape.c.id
        fixed=self._normalized(shape)
        store=self._default(k)
        if kind=='head':
            if fixed and tier=='studio' and (store/'meta.json').is_file():
                mesh=read(store/'left-head.buf')
                marks=json.loads((store/'meta.json').read_text())['marks']
            else:
                mesh,marks=self._head(shape,tier)
            v,f=mesh
            # Crop below the collar for the interactive portrait only.
            cut=shape.eye*.001-.251
            valid=(v['p'][:,2]>cut)&(abs(v['p'][:,0])<.265)
            sub,tri=select(v,f,valid)
            meta=self._tags(shape,mesh,marks)
            data=packet(sub,tri);stream=b''
            if tier=='studio':
                subset=np.unique(f[valid[f].all(1)])
                meta['faceChart'],stream=bind_face.attach(self.chart(k,False),shape,v,f,subset)
                meta['meshBytes']=len(data)
            return pack(meta,data,stream)
        # Always fit new guides and collision surfaces after a structural edit.
        with tempfile.TemporaryDirectory(dir=self.cache) as tmp:
            path=self._full(shape)
            if kind=='glb':
                dest=Path(tmp)/'resident.glb'
                glb(k,path/'left-full.buf',dest)
                return dest.read_bytes()
            info=json.loads((path/'meta.json').read_text())
            meta=self._tags(shape,read(path/'left-head.buf'),info['marks'])
            if kind=='full':
                v,f=read(path/'left-full.buf')
                v=v.copy()
                with np.load(path/'hair.npz',allow_pickle=False) as d:dress_fibres(v,f,d)
                meta['faceChart'],stream=bind_face.attach(self.chart(k,True),shape,v,f)
                data=packet(v,f);meta['meshBytes']=len(data)
                return pack(meta,data,stream)
            return self._hair(path,info,meta)
    def _hair(self,path,info,meta):
        # Freeze the actual global vertex map before clipping, not after.
        # The unused pin attributes store an exact guide number and the
        # IEEE-754 parameter split into two 16-bit halves.
        v,f=read(path/'left-full.buf')
        v=v.copy()
        with np.load(path/'hair.npz',allow_pickle=False) as d:
            dress_fibres(v,f,d)
            ids=d['vertex'];typ=d['zone']
            assert np.all(v['part'][ids]&1)
            v['indices'][ids,0]=(d['guide']+1).astype('u2')
            binary=d['t'].astype('<f4').view('<u4')
            v['indices'][ids,1]=binary&65535
            v['indices'][ids,2]=binary>>16
            v['indices'][ids,3]=typ[d['guide']]
            meta['zones']=np.bincount(typ,minlength=8).tolist()
            meta['branches']=int((d['parent']>=0).sum()) if 'parent' in d else 0
            meta['tips']=(d['guides'][:,-1]*.001).astype('f').tolist()
        meta.update(pivot=info['pivot'],guides=info['guides'],knots=info['knots'])
        # Keep the full T-pose sleeves. A lateral crop exposes open arm
        # sections when the studio camera looks across the shoulder.
        clip=v['p'][:,2]>(meta['origin'][2]-860)*.001
        data=packet(*select(v,f,clip|((v['part']&1)>0)))
        meta['meshBytes']=len(data)
        return pack(meta,data,(path/'bind.bin').read_bytes())
    def request(self,data):
        if not isinstance(data,dict) or set(data)-{'code','values','kind','tier'}:raise ValueError('request')
        target=data.get('kind','head');tier=data.get('tier','studio')
        if target not in ('head','full','hair','glb') or tier not in ('preview','studio'):raise ValueError('mode')
        shape=self._object(data)
        if self._normalized(shape) and (self._default(shape.c.id)/'meta.json').exists():
            return self._mesh(shape,target,tier)
        with self.lock:return self._mesh(shape,target,tier)
    def file(self,key):
        if key in WEB:
            path=HERE/WEB[key]
            if path.name=='sculpt.vert':
                field=(UE/'Source/Aincrad/Play/AF/Field.inl').read_bytes()
                return path.read_bytes().replace(b'// INSERT_AF_FIELD',field),MIME[path.suffix]
            return path.read_bytes(),MIME[path.suffix]
        if key=='/residents/controls.json':return encoded(self.data),'application/json; charset=utf-8'
        if key=='/residents/Groom.wasm':
            with self.compile_lock:
                out=self.work/'native';wasm=out/'Groom.wasm'
                dep=[NATIVE/'Groom.cpp',NATIVE/'build.zsh',UE/'Source/Aincrad/Deform/Groom.h']
                if not wasm.is_file() or any(p.stat().st_mtime_ns>wasm.stat().st_mtime_ns for p in dep):
                    subprocess.run(['zsh',NATIVE/'build.zsh',out],check=True,timeout=180)
                return wasm.read_bytes(),'application/wasm'
        if key.startswith('/residents/art/'):
            parts=key.split('/')
            if len(parts)!=5 or parts[3] not in self.names or parts[4] not in ('head','full'):
                raise KeyError(key)
            sheet='Hair' if parts[4]=='full' else 'Bare'
            file=UE/'Design/Residents/FirstFloor/HeadStudies'/sheet/(parts[3]+'.png')
            return file.read_bytes(),'image/png'
        raise KeyError(key)
