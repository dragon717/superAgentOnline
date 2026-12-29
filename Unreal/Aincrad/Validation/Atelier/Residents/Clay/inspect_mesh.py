"""Run with Blender in background. Inspect delivered GLB bytes, not the modelling cache."""
import sys,struct,json
from pathlib import Path
import numpy as np
def read(file):
    with open(file,'rb') as q:
        magic,version,size,jlen,jtyp=struct.unpack('<4sIIII',q.read(20))
        assert magic==b'glTF' and version==2 and size==file.stat().st_size
        d=json.loads(q.read(jlen));q.read(8);blob=q.read()
    def data(which,dtype,cols):
        rec=d['accessors'][which];b=d['bufferViews'][rec['bufferView']]
        return np.frombuffer(blob,dtype,rec['count']*cols,b['byteOffset']+rec.get('byteOffset',0)).reshape(-1,cols)
    parts={}
    for m in d['meshes']:
        primitive=m['primitives'][0]
        a=data(primitive['attributes']['POSITION'],'<f4',3)
        v=(a[:,[0,2,1]]*[1000.,-1000.,1000.]).astype('f')
        n=data(primitive['attributes']['NORMAL'],'<f4',3)
        t=data(primitive['indices'],'<u4',1).reshape(-1,3).astype('i')
        assert np.isfinite(v).all() and np.isfinite(n).all() and t.max()<len(v)
        parts[m['name']]=(v,t,n)
    return parts
def verify_sculpt(folder,source,sculpt,o):
    """The signed-off eye region, disconnected components and seams stay fixed.
    Only A01 has a further local relief pass. Validate both mesh exports.
    """
    a,f,n=source
    b,t,m=sculpt
    assert np.array_equal(f,t) and a.shape==b.shape
    locked=a[:,2]>=a[2978,2]
    same=np.array_equal(a[locked],b[locked]) and np.array_equal(n[locked],m[locked])
    if not same:
        assert folder.name=='A01' and (folder/'Fit.glb').is_file()
        assert all(np.array_equal(x,y) for x,y in zip(sculpt,read(folder/'Fit.glb')['Head']))
        changed=locked & np.any(a!=b,axis=1)
        x,y,z=(a[changed]-o).T
        # Positions outside the lower face, eyes included, remain bit-exact.
        assert len(x)>0 and np.all((abs(x)<65.) & (y>-50.) & (z< -5.) & (z> -98.))
        assert np.linalg.norm(a[changed]-b[changed],axis=1).max()<11.1
        # Smooth normals can extend over adjacent triangles.
        ring=changed.copy()
        for _ in range(2):ring[f[ring[f].any(1)].ravel()]=True
        normals=locked & ~ring
        assert np.array_equal(n[normals],m[normals])
    return same

def audit(file):
    from mathutils.bvhtree import BVHTree
    parts=read(file)
    bvh={}
    report={'file':str(file),'surfaces':{},'intersections':{},'seam':{}}
    def tree(k):
        if k not in bvh:
            v,t,_=parts[k]
            bvh[k]=BVHTree.FromPolygons(v.tolist(),t.tolist(),all_triangles=True)
        return bvh[k]
    borders={}
    for name,(v,t,n) in parts.items():
        q=v[t];areas=np.linalg.norm(np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]),axis=-1)*.5
        ed=np.stack((t,t[:,[1,2,0]]),axis=-1).reshape(-1,2)
        code=np.minimum(ed[:,0],ed[:,1])*np.int64(len(v))+np.maximum(ed[:,0],ed[:,1])
        _,ix,count=np.unique(code,return_index=True,return_counts=True)
        borders[name]=np.unique(ed[ix[count==1]])
        tri_unique=len(np.unique(np.sort(t,axis=1),axis=0))
        report['surfaces'][name]=dict(vertices=len(v),faces=len(t),border=int((count==1).sum()),over=int((count>2).sum()),
            collapsed=int((areas<=0.).sum()),duplicates=len(t)-tri_unique,normal_error=float(np.max(np.abs(np.linalg.norm(n,axis=1)-1))))
    body,bf,bn=parts['Body'];head,hf,hn=parts['Head']
    i=borders['Head'];j=borders['Body']
    err=np.linalg.norm(head[i,None]-body[j],axis=-1)
    match=j[np.argmin(err,axis=1)]
    report['seam']=dict(pairs=len(match),maximum_mm=float(err.min(axis=1).max()),normal_error=float(np.max(abs(hn[i]-bn[match]))))
    if any(k.startswith('Suit.') for k in parts):
        # Ignore shared edges, including the split head/shoulder border.
        # Audit non-neighbour contact before the rig test.
        cross=tree('Head').overlap(tree('Body'))
        map_h=np.arange(len(head))+len(body)
        map_h[i]=match
        def independent(x,y,overlaps):
            pairs=np.asarray(overlaps,int).reshape(-1,2)
            if len(pairs)==0:return 0
            a,b=pairs.T
            return int(np.sum(~(x[a,:,None]==y[b,None,:]).any(axis=(1,2))))
        report['headBodyCross']=independent(map_h[hf],bf,cross)
        report['selfCross']={}
        for name in parts:
            if name not in ('Head','Body') and not name.startswith('Suit.'):continue
            faces=parts[name][1]
            hits=[(a,b) for a,b in tree(name).overlap(tree(name)) if a<b]
            report['selfCross'][name]=independent(faces,faces,hits)
    for garment in parts:
        group=garment.split('.')[0]
        if group not in ('Clothes','Boots','Equip','Cover','Hair','Suit'):continue
        checks=['Body'] if group=='Hair' else ['Body','Head']
        if group=='Hair':checks.extend(k for k in parts if k.startswith('Suit.'))
        for bare in checks:
            pairs=tree(bare).overlap(tree(garment))
            if len(pairs):
                samples=parts[garment][0][parts[garment][1][np.unique([p[1] for p in pairs])]].reshape(-1,3)
                box=np.array([samples.min(0),samples.max(0)])
                zones=np.unique(np.round(samples/50.).astype(int)*50,axis=0)
                report['intersections'][garment+' / '+bare]=dict(triangles=len(pairs),bounds=box.round(1).tolist(),zones=zones.tolist())
    return report
if __name__=='__main__':
    for arg in sys.argv[sys.argv.index('--')+1:]:
        f=Path(arg);report=audit(f)
        print(f.parent.name,'contacts',[(k,v['triangles']) for k,v in report['intersections'].items()],'defects',[(k,v['border'],v['over'],v['collapsed']) for k,v in report['surfaces'].items() if v['collapsed'] or v['over'] or (v['border'] and k not in ['Body','Head'])],flush=True)
        (f.parent/(f.stem+'.audit.json')).write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
