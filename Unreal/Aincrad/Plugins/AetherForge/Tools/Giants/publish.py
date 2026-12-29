"""Publish from the saved and re-opened Blender scene, in its own units."""
from exchange import *
from anatomy import CARDS,stance
from forms import smooth
from scipy.spatial import cKDTree
import math
GAMEROOT=R
DATA=GAMEROOT/'Art'/'Tide'
DATA.mkdir(exist_ok=True)
BONES={'body':0,'head':1,'jaw':2,'ear0':3,'ear1':4,'beard':5,'neckbell':6,'flag':7}
PIGMENTS={
 'skin':0x938d81,'shade':0x726d63,'scale':0xaaa397,'plate':0xccc5b3,'crest':0x888573,'groove':0x473d36,'seam':0x5a5347,'tusk':0xe4d5b5,
 'rim':0xe2c997,'stone':0xcac0aa,'stone2':0xada48e,'pale':0xe1d3ba,'flag':0xbd6340,'vine':0x64684a,'roof':0x595f60,'iron':0x60554c,'bronze':0xb4854d,
 'bone':0xd9d3bd,'hoof':0x564e43,'eye':0x473723,'iris':0xf7ad35,'black':0x1e1b17,'shine':0xfff7d1
}
NIGHT=dict(PIGMENTS,skin=0x4b5560,shade=0x343e48,scale=0x63707d,plate=0x8f979d,crest=0x586473,rim=0xb6c6c8,eye=0x17434d,iris=0x77f3e2,groove=0x212e3a,black=0x0a212a,hoof=0x414b53,seam=0x354554)
CLAY={'skin':.51,'shade':.40,'scale':.58,'plate':.694,'crest':.49,'groove':.21,'seam':.243,'tusk':.85,'stone':.68,'stone2':.534,'bronze':.42,'rim':.81,'pale':.77,'roof':.29,'flag':.41,'vine':.35,'eye':.36,'iris':.123,'black':.032,'shine':1.,'hoof':.27,'iron':.23}
def load(k,suffix):
    p=np.load(R/'versions'/(k+'-'+suffix+'.npz'),allow_pickle=False)
    groups=[]
    for j,(name,material,bone) in enumerate(p['parts'].tolist()):
        raw=p['v'+str(j)].copy();tri=p['f'+str(j)].copy()
        assert np.isfinite(raw).all() and tri.max()<len(raw)
        groups.append((name,material,bone,raw,tri))
    return groups
def keep_landmarks(full,preview,key):
    assert len(full)==len(preview)
    apex=None
    for (tag,mat,bone,ref,f),(n,m,b,low,g) in zip(full,preview):
        assert (tag,mat,bone)==(n,m,b)
        lo,hi=ref.min(0),ref.max(0)
        np.clip(low,lo,hi,out=low)
        locks=set()
        # Pin actual extrema, not a fitted scale. Omitting a layer in the
        # viewer cannot reveal a different ground plane on a hidden body.
        if len(low)>18:
            for axis in range(3):
                locks.add(int(np.argmin(ref[:,axis])));locks.add(int(np.argmax(ref[:,axis])))
        if bone=='soft':
            dx=CARDS[key].front[0][0]
            test=(np.abs(ref[:,0]-dx)<CARDS[key].shoulder_window)&(np.abs(ref[:,1])<.36)
            index=int(np.argmax(np.where(test,ref[:,2],-1.)))
            apex=ref[index].copy()
            locks.add(index)
            for leg in range(4):
                target=stance(key,leg)[-1]
                nearby=np.linalg.norm(ref[:,:2]-target[:2],axis=1)<1.68
                locks.add(int(np.argmin(np.where(nearby,ref[:,2],1000.))))
        if locks:
            seen=set();tree=cKDTree(low)
            for idx in sorted(locks):
                point=ref[idx]
                distances,inds=tree.query(point,k=min(8,len(low)))
                q=next((k for k in np.atleast_1d(inds) if int(k) not in seen),None)
                if q is not None and np.linalg.norm(low[q]-point)<.46:
                    low[q]=point;seen.add(int(q))
    return apex
def split(v,f,crease):
    # Split normals at true bevels, keep smooth muscle and horn surfaces indexed.
    base=normal(v.astype(float),f)
    if not crease:return v,f,base
    xyz=v[f];n=np.cross(xyz[:,1]-xyz[:,0],xyz[:,2]-xyz[:,0])
    n=n/np.maximum(np.linalg.norm(n,axis=1,keepdims=True),1e-10)
    idx=np.einsum('ijk,ik->ij',base[f],n)<.78
    which=np.nonzero(idx)[0]
    if not len(which):return v,f,base
    t=f.copy();t[idx]=np.arange(len(which))+len(v)
    return np.vstack((v,v[f[idx]])),t,np.vstack((base,n[which]))
def groups(k,parts):
    for j,(tag,mat,bone,v,f) in enumerate(parts):
        ruined=k=='A' and tag[:2] in ['10','11','12','13','14']
        crest=k=='B' and tag.startswith('08 ')
        prefix='Ruins.' if ruined else 'Spines.' if crest else 'Body.'
        vv,ff,n=split(v,f,mat in ('stone','stone2','pale','plate','scale','iron','crest','roof','rim'))
        grey=CLAY.get(mat,.55)
        if k=='B' and mat not in ('shine','tusk','eye','iris','black','bone'):grey*=.68
        yield prefix+str(j).zfill(3)+'.'+tag,vv,ff,n,grey
def skin(k,bone,v):
    # up to four influences at the shoulder: thorax and a bent three-link chain.
    ids=np.zeros((len(v),4),np.uint8);w=np.zeros((len(v),4),float);w[:,0]=1.
    A=k=='A';X,Y,Z=v.T
    if bone in BONES:ids[:,0]=BONES[bone]
    elif bone=='tail':
        start,span=CARDS[k].tail
        t=np.clip((-X-start)/span*8,0,7.999)
        leading=np.floor(t).astype(int)
        ids[:,0]=np.where(leading==0,0,23+leading)
        ids[:,1]=24+leading;w[:,0]=1-(t-leading);w[:,1]=1-w[:,0]
    elif bone.startswith('foot'):ids[:,0]=11+4*int(bone[-1])
    elif bone=='soft' or bone.startswith('leg'):
        blendHead=smooth(10.5 if A else 4.85,15.9 if A else 7.73,X)*smooth(4.31 if A else 3.,8.3 if A else 5.14,Z)
        if bone=='soft':
            ids[:,1]=1;w[:,1]=blendHead;w[:,0]=1-blendHead
        for j in range(4):
            g,h,v0,f=stance(k,j);d=8+4*j
            if bone=='soft':
                mask=((Y>0)==(j%2==0))&((X>(-.53 if A else -.29))==(j<2))
                wleg=smooth(g[2]+1.88,h[2]-.66,Z)*smooth(1.,3.9 if A else 2.36,abs(Y))
                axis=np.interp(Z,[f[2],v0[2],h[2],g[2]],[f[0],v0[0],h[0],g[0]])
                dist=np.hypot(X-axis,Y-np.interp(Z,[f[2],v0[2],h[2],g[2]],[f[1],v0[1],h[1],g[1]]))
                wleg*=smooth(6.7 if A else 4.31,3.6 if A else 2.67,dist)
                wleg=np.maximum(wleg,smooth(4.1 if A else 2.89,2.0 if A else 1.4,Z))
                mask&=wleg>.001
            elif int(bone[-1])==j:
                mask=np.ones(len(v),bool);wleg=np.ones(len(v))
            else:continue
            if not np.any(mask):continue
            vals=Z[mask];a=wleg[mask]
            u=smooth(h[2]+1.04,h[2]-.92,vals)
            l=smooth(v0[2]+.69,v0[2]-.68,vals)
            foot=smooth(v0[2]-.025,v0[2]*.43,vals)
            # Two neighbouring bones plus a shoulder influence. The very
            # bottom of the paw is completely locked to the contact frame.
            link=np.where(u<1.,0,np.where(l<1.,1,2))
            frac=np.where(link==0,u,np.where(link==1,l,foot))
            ids[mask,0]=0;ids[mask,1]=d+link;ids[mask,2]=d+link+1
            w[mask,0]=1-a;w[mask,1]=a*(1-frac);w[mask,2]=a*frac
    else:raise ValueError(bone)
    quant=np.rint(w*255).astype(int);major=np.argmax(quant,axis=1)
    quant[np.arange(len(v)),major]+=255-quant.sum(1)
    assert (quant>=0).all() and (quant.sum(1)==255).all() and ids.max()<32
    return ids,quant.astype(np.uint8)
def write_runtime(k,parts):
    target=DATA/(k+'.mesh')
    dtype=np.dtype([('p','<f4',3),('n','<f4',3),('ink','<u4'),('id','u1',4),('w','u1',4)])
    assert dtype.itemsize==36;out=[];index=[];n=0
    for (tag,mat,bone,v,f),(_,verts,faces,norm,c) in zip(parts,groups(k,parts)):
        data=np.empty(len(verts),dtype)
        data['p']=verts;data['n']=norm
        data['ink']=(PIGMENTS if k=='A' else NIGHT)[mat]+(0xff000000 if mat=='iris' else 0)
        data['id'],data['w']=skin(k,bone,verts)
        out.append(data);index.append((n+faces).astype('<u4'));n+=len(verts)
    idx=np.concatenate(index).ravel();data=np.concatenate(out)
    assert idx.max()<len(data)
    with target.open('wb') as d:
        d.write(struct.pack('<4sIII',b'TIDE',2,len(data),len(idx)));d.write(data.tobytes());d.write(idx.tobytes())
    print('game',k,len(data),len(idx)//3,flush=True)
def publish_both():
    items=[]
    for i,k in enumerate('AB'):
        full=load(k,'full');small=load(k,'lod')
        mark=keep_landmarks(full,small,k)
        dense=list(groups(k,full));preview=list(groups(k,small))
        origin=min(float(v[:,2].min()) for _,v,_,_,_ in dense)
        bare=max(float(v[:,2].max()) for name,v,_,_,_ in dense if name.startswith('Body.'))
        info=specimen(i,dense,float(mark[2]),origin,'四视雕刻 · '+(sys.argv[1] if len(sys.argv)>1 else '01'),bare,preview)
        info['shoulderPointMm']=[-float(mark[1])*1000,(float(mark[2])-origin)*1000,-float(mark[0])*1000]
        info['previewTriangles']=sum(len(e[2]) for e in preview)
        info['description']='前腿根上方量兽身中线，不计甲片、鬃棘和建筑。'
        items.append(info)
        write_runtime(k,small)
    publish(items)
if __name__=='__main__':publish_both()
