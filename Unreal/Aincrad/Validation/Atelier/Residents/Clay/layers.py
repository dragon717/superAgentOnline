"""Surface contacts between unlike garments. A hit is a prompt to inspect
the corresponding joint, not an automatic score or a sign of missing skin."""
import sys
from mathutils.bvhtree import BVHTree
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
from inspect_mesh import *
def check(source):
    parts=read(source)
    trees={}
    def get(k):
        if k not in trees:
            v,t,n=parts[k];trees[k]=BVHTree.FromPolygons(v.tolist(),t.tolist(),all_triangles=True)
        return trees[k]
    def layer(n):return [k for k in parts if k.startswith(n)]
    report={}
    for key in layer(('Hair.','Trim.','Props.','Cover.','Equip.Pauldron','Equip.Bracer','Clothes.Hem','Clothes.Overlap')):
        for k in layer(('Clothes.','Cover.','Equip.','Boots.','Props.')):
            if key==k or (key.split('.')[0]==k.split('.')[0] and k not in ('Clothes.Shirt','Clothes.Breeches')):continue
            if key.startswith(('Clothes.','Equip.')) and k.startswith(('Equip.','Cover.','Props.')):continue
            if key.startswith('Cover.') and k.startswith(('Props.','Equip.')):continue
            a=parts[key][0];b=parts[k][0]
            if (a.min(0)>b.max(0)).any() or (b.min(0)>a.max(0)).any():continue
            hits=get(key).overlap(get(k))
            if hits:
                tri=parts[key][1][np.unique([pair[0] for pair in hits])]
                regions=a[tri].reshape(-1,3)
                box=np.array([regions.min(0),regions.max(0)])
                report[key+' / '+k]=dict(triangles=len(hits),bounds=box.round(1).tolist())
    (source.parent/(source.stem+'.layers.json')).write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
    print(source.parent.name,[(a,d['triangles']) for a,d in report.items() if a.startswith(('Hair.','Trim.'))],flush=True)
for a in sys.argv[sys.argv.index('--')+1:]:check(Path(a))
