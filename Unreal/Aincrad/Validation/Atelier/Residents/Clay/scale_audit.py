"""Independent check of the static, metre-scale GLBs the scale GM actually reads."""
from pathlib import Path
import argparse,json,struct
import numpy as np
from hair_sculpt import load_arrays

TOLERANCE=5.0  # mm, including level-of-detail switches

def require(test,*why):
    if not test:raise ValueError(' '.join(map(str,why)))

def measure(path,item):
    with path.open('rb') as stream:
        raw=stream.read(20)
        require(raw[:4]==b'glTF',path,'GLB signature')
        d=json.loads(stream.read(struct.unpack_from('<I',raw,12)[0]))
    require(not d.get('skins') and not d.get('animations'),path,'use evaluated geometry')
    for n in d['nodes']:
        require(not set(n).intersection({'matrix','scale','translation','rotation'}),path,'bake the transforms')
    for m in d['meshes']:
        require(len(m['primitives'])==1 and m['primitives'][0].get('mode',4)==4,path,m['name'],'indexed triangles')
    minimum=[];maximum=[];outerLo=[];outerHi=[];triangles=0;marks={}
    withers=item.get('shoulderPointMm')
    near=np.inf
    for key,a,t in load_arrays(path):
        v=a['POSITION'].astype(float)*1000.
        require(np.isfinite(v).all() and np.isfinite(a['NORMAL']).all() and len(v)>0,path,key,'positions')
        require(len(t)%3==0 and len(t)>0 and np.max(t)<len(v),path,key,'indices')
        outerLo.append(v.min(0));outerHi.append(v.max(0));triangles+=len(t)//3
        if key.startswith('Outfit.'):continue
        minimum.append(outerLo[-1]);maximum.append(outerHi[-1])
        if key=='Head' or (item['kind']=='monster' and key=='Hide'):
            marks['crown']=float(v[:,1].max())
        if item['kind']=='hero' and key=='Hands':marks['reach']=float(np.ptp(v[:,0]))
        if item['kind']=='monster' and key in ('Nail','Finger'):
            marks['reach']=max(marks.get('reach',0.),float(np.ptp(v[:,0])))
        if key=='Body':
            marks['minX']=float(v[:,0].min());marks['maxX']=float(v[:,0].max())
            marks['span']=marks['maxX']-marks['minX']
        if withers is not None:near=min(near,float(np.linalg.norm(v-withers,axis=1).min()))
    low=np.min(minimum,0);high=np.max(maximum,0)
    if item.get('outfitName') or item.get('outfitBoundsMm'):
        require('outfitBoundsMm' in item,path,'missing outfit bounds')
        require(len(outerLo)>len(minimum),path,'missing outfit')
        for k,extreme in [('min',np.min(outerLo,0)),('max',np.max(outerHi,0))]:
            require(abs(extreme-item['outfitBoundsMm'][k]).max()<=TOLERANCE,path,'outfit changes scale',k)
    marks.update(ground=float(low[1]),top=float(high[1]))
    if withers is not None:
        require(near<=TOLERANCE,path,'shoulder anchor',near)
        require(abs(item['shoulderMm']-withers[1])<=TOLERANCE,path,'shoulder height')
    if item['kind']=='npc':
        require(item['pose']=='T',path,'expected T pose')
        require(abs(marks['crown']-marks['ground']-item['heightMm'])<=TOLERANCE,path,'crown')
        require(abs(marks['span']-item['spanMm'])<=TOLERANCE,path,'span')
        if 'jointsMm' in item:
            j=item['jointsMm']
            ids=[k+'_'+s for s in ('r','l') for k in ('upperarm','lowerarm','hand')]
            require(np.ptp([j[k][1] for k in ids])<=TOLERANCE,path,'horizontal arms')
            for s,sign in [('l',-1.),('r',1.)]:
                sx=[j[k+'_'+s][0]*sign for k in ('upperarm','lowerarm','hand')]
                require(0<sx[0]<sx[1]<sx[2],path,'arm chain',s)
        for k,actual in [('designMm',item['heightMm']),('designSpanMm',item['spanMm'])]:
            if k in item:require(abs(actual-item[k])<=TOLERANCE,path,k)
        if item.get('wristMm') and item.get('tipMm'):
            hand=float(np.linalg.norm(np.subtract(item['wristMm'],item['tipMm'])))
            require(abs(hand-item['handMm'])<=.1,path,'hand')
        require(abs(item['heightMm']/item['headMm']-item['headUnits'])<.01,path,'head units')
    elif item['kind'] in ('hero','monster'):
        require(item['pose']=='T',path,'expected T pose')
        require(abs(marks['crown']-marks['ground']-item['heightMm'])<=TOLERANCE,path,'crown')
        require(abs(marks['reach']-item['spanMm'])<=TOLERANCE,path,'hand span')
    else:
        require(0<item['shoulderMm']<=item['topMm'],path,'withers / silhouette')
        require(abs(item['heightMm']-item['shoulderMm'])<=TOLERANCE,path,'withers')
    for what,points in [('min',low),('max',high)]:
        err=abs(points-item['boundsMm'][what])
        require(err.max()<=TOLERANCE,path,'bounds',what,err)
    require(abs(low[1])<=TOLERANCE and abs(high[1]-low[1]-item['topMm'])<=TOLERANCE,path,'ground / top')
    return dict(marksMm=marks,triangles=triangles,shoulderVertexDistanceMm=near if withers is not None else None)

def run(root):
    output={}
    for group,kind in [('residents','npc'),('wildlife','wildlife'),('giants','giant'),('actors',('hero','monster'))]:
        folder=root/group
        if group in ('giants','actors') and not (folder/'index.json').exists():
            print('Optional group absent:',group)
            continue
        src=json.loads((folder/'index.json').read_text(encoding='utf-8'))
        require(src['version']==1 and src['units']=='m',group,'schema or units')
        for item in sorted(src['items'],key=lambda r:r['heightMm']):
            code=item['id']
            require(code not in output and item['kind'] in (kind if isinstance(kind,tuple) else (kind,)),group,code)
            def asset(k):
                path=(folder/item[k]).resolve()
                require(path.parent==folder.resolve() and path.suffix=='.glb',code,k)
                return path
            file=asset('glb')
            result={'full':measure(file,item),'name':item['name'],'heightMm':item['heightMm']}
            if item.get('previewGlb'):
                result['preview']=measure(asset('previewGlb'),item)
                a=result['full']['marksMm'];b=result['preview']['marksMm']
                require(a.keys()==b.keys(),code,'preview must preserve anatomy layers')
                err={k:abs(a[k]-b[k]) for k in a}
                require(max(err.values())<=TOLERANCE,code,'LOD jump',err)
                result['switchErrorMm']=err
            output[code]=result
            print(code,item['name'],round(item['heightMm'],3),'mm',result.get('switchErrorMm','full'))
    return output

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('gm',type=Path);p.add_argument('--out',type=Path)
    args=p.parse_args()
    results=run(args.gm.resolve())
    if args.out:args.out.write_text(json.dumps(results,ensure_ascii=False,indent=2,allow_nan=False)+'\n')
