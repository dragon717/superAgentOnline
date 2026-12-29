"""Portable coloured GLB for static review, from the same generated comparison buffer."""
from runtime import *
def glb(code,source,dest):
    vertices,tri=read(source)
    label=vertices['rgba'][:,3]
    ids=np.where(vertices['part']&1,3,np.where(vertices['part']&2,4,0))
    ids[(label==2)]=1;ids[(label==6)]=2;ids[(label==4)]=5
    group=ids[tri[:,0]]
    binary=bytearray()
    doc={'asset':{'generator':'AetherForge • Resident Profiles','version':'2.0'},
         'scene':0,'scenes':[{'name':code,'nodes':[]}],'nodes':[],'meshes':[],'buffers':[],
         'bufferViews':[],'accessors':[],'materials':[]}
    def buffer(values,typ,scalar=False,bounds=False):
        while len(binary)%4:binary.append(0)
        a=np.ascontiguousarray(values)
        viewId=len(doc['bufferViews'])
        doc['bufferViews'].append(dict(buffer=0,byteOffset=len(binary),byteLength=a.nbytes,target=34963 if scalar else 34962))
        binary.extend(a.tobytes())
        info={'bufferView':viewId,'count':len(a),'componentType':typ,'type':'SCALAR' if scalar else 'VEC3'}
        if bounds:info.update(min=a.min(0).tolist(),max=a.max(0).tolist())
        doc['accessors'].append(info)
        return len(doc['accessors'])-1
    count=0
    for j,(title,rough,metallic) in enumerate([('Form',.48,0.),('Eyes',.17,0.),('Lashes',.56,0.),
                                              ('Groom',.47,0.),('Wardrobe',.79,0.),('Hardware',.36,.44)]):
        triangles=tri[group==j]
        if not len(triangles):continue
        used=np.zeros(len(vertices),bool);used[triangles]=True
        remap=np.cumsum(used,dtype='i4')-1
        v=vertices[used]
        p=v['p'][:,[0,2,1]].copy();p[:,2]*=-1
        n=unit(v['n'][:,[0,2,1]].copy());n[:,2]*=-1
        n[norm(n)<.5]=Y
        color=v['rgba'][:,:3]/255.
        linear=np.where(color<.04045,color/12.92,((color+.055)/1.055)**2.4)
        attrs=dict(POSITION=buffer(p.astype('<f4'),5126,bounds=True),
                   NORMAL=buffer(n.astype('<f4'),5126),COLOR_0=buffer(linear.astype('<f4'),5126))
        idx=remap[triangles].astype('<u4').ravel()
        i=len(doc['meshes'])
        name=code+'.'+title
        doc['materials'].append({'name':title,'doubleSided':True,'pbrMetallicRoughness':{
            'metallicFactor':metallic,'roughnessFactor':rough}})
        doc['meshes'].append({'name':name,'primitives':[{'attributes':attrs,'material':i,'indices':buffer(idx,5125,True)}]})
        doc['nodes'].append({'name':name,'mesh':i});doc['scenes'][0]['nodes'].append(i)
        count+=len(triangles)
    assert count==len(tri)
    doc['buffers']=[{'byteLength':len(binary)}]
    header=json.dumps(doc,separators=(',',':'),ensure_ascii=False).encode()
    header+=b' '*((-len(header))%4)
    total=28+len(header)+len(binary)
    with dest.open('xb') as file:
        file.write(struct.pack('<4sIII4s',b'glTF',2,total,len(header),b'JSON'))
        file.write(header);file.write(struct.pack('<I4s',len(binary),b'BIN\0'));file.write(binary)
    assert total==dest.stat().st_size
    return dict(id=code,file=dest.name,triangles=count,vertices=len(vertices),sha256=hashlib.sha256(dest.read_bytes()).hexdigest())
if __name__=='__main__':
    dest=Path(sys.argv[2]);dest.mkdir(parents=True,exist_ok=False);table=[]
    for k in CODES:
        r=glb(k,Path(sys.argv[1])/k/'left-full.buf',dest/(k+'.glb'));print(r,flush=True);table.append(r)
    (dest/'index.json').write_text(json.dumps(table,ensure_ascii=False,indent=2))
