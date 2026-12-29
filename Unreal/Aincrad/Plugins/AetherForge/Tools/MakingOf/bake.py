"""Stage the real courier surfaces and samples for an isolated making-of shoot.

The actor is evaluated from its procedural recipe. No authored model,
recording, reference illustration or foreign source is read here.
"""
from pathlib import Path
import argparse,sys,struct,subprocess,hashlib,json,re,shutil
import numpy as np
args=argparse.ArgumentParser()
args.add_argument('--plugin',required=True,type=Path)
args.add_argument('--out',required=True,type=Path)
args.add_argument('--gm',required=True,type=Path)
args.add_argument('--bin',required=True,type=Path)
a=args.parse_args()
root=a.plugin.resolve()
sys.path.insert(0,str(root/'Tools/CharacterRoom'))
from meshes import SOURCE,generated,simulate
dest=a.out.resolve()
dest.mkdir(exist_ok=True,parents=True)
for f in Path(__file__).resolve().parent.iterdir():
    if f.suffix in ('.js','.html','.glsl'):shutil.copyfile(f,dest/f.name)
data={}
def raw(full=True,tail=1.,tier='preview'):
    b=subprocess.check_output([str(a.bin),'--out','-','--wear','full' if full else 'base','--hair','on' if full else 'off','--tier',tier,'--tail',str(tail)])
    magic,n,nt,w=struct.unpack_from('<4I',b)
    assert (magic,w)==(0x31524641,SOURCE.itemsize)
    return np.frombuffer(b,SOURCE,n,16),np.frombuffer(b,'<u4',nt,16+n*w)
def write(name,s,idx,mesh,variation=None):
    dtype=np.dtype([('xyz','<3f4'),('n','<3f4'),('color','4u1'),('uv','<2f4'),('offset','<3f4'),('pins','4<u2'),('weights','4<i2'),('mask','4u1'),('exp','<3f4')])
    out=np.zeros(len(s),dtype=dtype)
    assert dtype.itemsize==80
    out['xyz']=s['p']*.001;out['n']=s['n'];out['color']=s['rgba'];out['uv']=s['uv']
    if variation is not None:out['offset']=variation*.001
    if mesh:
        assert np.allclose(mesh.v['p'],out['xyz'])
        out['pins']=mesh.v['indices'];out['weights']=mesh.v['weights']
        out['mask'][:,0]=mesh.v['cavity']
    out['exp']=s['expr']*.001
    # Smooth membership across the axillary fold. Exclude the cape and fitted bodice.
    pos=s['p'];x=np.abs(pos[:,0]);z=pos[:,2];m=s['rgba'][:,3]
    arm=np.clip((x-102)/80,0,1)*np.clip((92-np.abs(z-1301))/38,0,1)
    arm[np.isin(m,[1,2,8,9,11,16,18,24,25,33,46,47,48,49,50,51])]=0
    arm[(m==32)&(x<250)]=0
    arm[(m==31)&(x>176)]=1
    out['mask'][:,1]=np.rint(255*arm*arm*(3-2*arm))
    # Distinguish wrist braces from the boots, and the letter bag from the hem.
    leg=((m==41)|((m>=32)&(m<=44)&(z<387))|(z<878 if name=='base' else False))
    out['mask'][:,2]=np.rint(255*np.clip((966-z)/142,0,1)*leg)
    out['mask'][:,3]=255*((m==16)|(m==1)|(m==2)|(((m==8)|(m==9)|(m==18))&(z>1418)))
    idx=idx.reshape(-1,3)
    # Exclude only the mechanical eye interior when deriving airborne points.
    path=dest/(name+'.mesh')
    with path.open('wb') as fh:
        fh.write(struct.pack('<4I',0x31474d41,len(out),idx.size,dtype.itemsize))
        fh.write(out.tobytes());fh.write(idx.tobytes())
    data[name]={'vertices':len(out),'triangles':len(idx),'sha256':hashlib.sha256(path.read_bytes()).hexdigest()}
    print(name,data[name],flush=True)
base,bi=raw(False)
write('base',base,bi,None)
def rings():
    # Take the actual section planes and bisect triangles, rather than
    # projecting rings around an image. A 2-D polar sort is sufficient
    # within these convex planes; the torso and arm are sampled separately.
    p=base['p'];t=bi.reshape(-1,3)
    t=t[(base['rgba'][t,3]==0).all(1)]
    edges=np.concatenate((t[:,[0,1]],t[:,[1,2]],t[:,[2,0]]))
    p0,p1=p[edges[:,0]],p[edges[:,1]]
    def section(i,h,filter_fn):
        v=(p0[:,i]<=h)&(p1[:,i]>h)
        q=p0[v];q=q+(p1[v]-q)*((h-q[:,i])/(p1[v,i]-q[:,i]))[:,None]
        q=q[filter_fn(q)]
        if not len(q):return []
        # Resample by radial direction. Preserve the outer point when the
        # same ray strikes more than once (e.g. near the ears).
        k=0 if i==2 else 2
        c=q[:,[k,1]].mean(0)
        r=q[:,[k,1]]-c
        phi=np.arctan2(r[:,1],r[:,0])
        qq=q[np.argsort(phi)]
        return (np.round(qq*10)*.1).astype(float).round(1).tolist()
    data['trunk']=[section(2,z,lambda q:np.abs(q[:,0])<151) for z in [880,916,953,992,1028,1062,1107,1149,1178,1206,1240,1266,1302,1324,1344,1351,1370,1390]]
    data['arm']=[section(0,x,lambda q:q[:,2]>1150) for x in range(185,666,34)]
    data['leg']=[section(2,z,lambda q:q[:,0]>0) for z in range(796,60,-38)]
    data['skull']=[section(2,z,lambda q:np.abs(q[:,0])<88) for z in range(1415,1624,12)]
rings()
def full(tier,name):
    s,idx=raw(tier=tier);long,j=raw(tail=1.28,tier=tier)
    assert len(long)==len(s) and np.array_equal(idx,j)
    m=generated(a.bin,a.gm,True,{'hair':1},tier)
    off=long['p']-s['p']
    print(name,'tail',np.max(np.linalg.norm(off,axis=1)),len(m.fibres)//512,flush=True)
    print('tail coverage',np.unique(s['rgba'][np.linalg.norm(off,axis=1)>1,3],return_counts=True))
    if name=='actor':
        report,wind=simulate(a.gm,m,1.85)
        wind.astype('<f4').tofile(dest/'wind.f32');data['simulation']=report
        hairs=np.frombuffer(m.fibres,'<f4').reshape(-1,32,4)
        hairs=hairs[(hairs[:,0,3]>0)&(np.linalg.norm(hairs[:,0,:3]-hairs[:,-1,:3],axis=1)>.052)]
        print('long guides',len(hairs))
        data['guides']=np.round(hairs[np.linspace(0,len(hairs)-1,104,dtype=int),::2,:3]*1.e3,2).tolist()
        # Front embroidery samples in the author's own XZ plane.
        trim=(np.isin(s['rgba'][:,3],[24,25])&(s['p'][:,1]>4)&(s['p'][:,2]<1421))
        threads=s['p'][trim][::2]
        data['embroidery']=np.round(threads.astype(float),2).tolist()
        hem=s[(s['rgba'][:,3]==46)&(s['uv'][:,1]>.999)]
        data['hem']=[[round(float(k),4),round(float(hem['p'][np.argmin(abs(hem['uv'][:,0]-k)),2])*.001,5)] for k in np.linspace(0,1,5)]
        write(name,s,idx,m,off)
    else:
        # Preserve fine facial topology for the macro lens without keeping
        # a second million triangles below its crop.
        ids=idx.reshape(-1,3);keep=ids[s['p'][ids,2].max(1)>672]

        use,remap=np.unique(keep,return_inverse=True)
        m.v=m.v[use];write(name,s[use],remap.ravel().astype('<u4'),m,off[use])
        data['studioTriangles']=len(idx)//3
full('preview','actor')
full('studio','portrait')
sources=['CoreLib/src/Figure.cpp','CoreLib/src/Capelet.cpp','CoreLib/include/af/PortraitFinish.h','CoreLib/include/af/Auricle.h','Examples/Courier.h','Examples/CourierHair.h','Examples/Bust.h','CoreLib/include/af/Figure.h','CoreLib/src/GeoSynth.cpp','CoreLib/include/af/CharacterControls.def','Tools/CharacterRoom/studio.js']
data['code']={Path(src).name:(root/src).read_text().splitlines() for src in sources}
(dest/'shot.json').write_text(json.dumps(data,ensure_ascii=False,separators=(',',':')))
