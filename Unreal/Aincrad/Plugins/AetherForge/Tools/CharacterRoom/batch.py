"""Build editor JSON recipes locally into separate, non-overwriting directories."""
import argparse
import json
import math
import subprocess
from pathlib import Path
from urllib.parse import urlencode
from room import LIMITS, parameters
from fields import DEFAULTS,MOTION

LAYERS='opacity foundation sculpt blush brow eye lip sheen brows lashes stubble beardLength body'.split()

def read_recipe(path):
    if path.stat().st_size>65536:
        raise ValueError(f'{path.name} 配方过大')
    r=json.loads(path.read_text(encoding='utf-8'))
    if type(r) is not dict or type(r.get('version')) is not int or r['version']!=1:
        raise ValueError('配方版本')
    for k in ('pupil-mm','jaw','ear-scale','ear-out','brow-peak',*MOTION):
        r.setdefault(k,DEFAULTS[k])
    for k,(low,high) in MOTION.items():
        if type(r[k]) not in (float,int) or not low<=r[k]<=high:raise ValueError(k)
    if r['wear'] not in ('base','full') or r['hair'] not in ('off','on') or type(r['seed']) is not str:
        raise ValueError('着装、头发或种子')
    nums={k:r[k] for k in LIMITS if k!='hair'}
    if any(type(x) not in (float,int) or not math.isfinite(x) for x in (*nums.values(),r['mood'])) or not -1<=r['mood']<=1:
        raise ValueError('数值')
    parameters(urlencode({**nums,'wear':r['wear'],'seed':r['seed']}))
    look=r['appearance']
    if type(look['on']) is not bool:
        raise ValueError('妆容开关')
    for k in ('tone','hairTint'):
        if type(look[k]) is not int or not 0<=look[k]<=(2 if k=='tone' else 4):
            raise ValueError(k)
    for k in LAYERS:
        if type(look[k]) not in (int,float) or not 0<=look[k]<=1:
            raise ValueError(k)
    return r

def generate(binary,inputs,out,tier):
    # Validate all entries before creating the batch. Each asset carries both
    # the neutral generator packet and the original shader/editor settings.
    recipes=[read_recipe(p) for p in inputs]
    out.mkdir(parents=True,exist_ok=False)
    index=[]
    for i,(r,src) in enumerate(zip(recipes,inputs),1):
        folder=out/f'{i:04d}'
        args=[str(binary),'--out',str(folder),'--tier',tier]
        for k in (*LIMITS,*MOTION,'seed','mood','wear'):
            args.extend(('--'+k,str(r[k])))
        subprocess.run(args,check=True,timeout=90)
        meta=json.loads((folder/'A02.json').read_text(encoding='utf-8'))
        if meta['seed']!=str(int(r['seed'])) or meta['wear']!=r['wear'] or meta['hair']!=(r['hair']=='on'):
            raise ValueError('生成结果与配方不一致')
        (folder/'editor.json').write_text(json.dumps(r,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
        index.append({'source':src.name,'directory':folder.name,'measuredMm':meta['measuredMm'],'triangles':meta['triangles']})
    (out/'index.json').write_text(json.dumps(index,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    return index

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bin',type=Path,required=True)
    p.add_argument('--out',type=Path,required=True)
    p.add_argument('--tier',choices=['preview','studio'],default='preview')
    p.add_argument('recipes',nargs='+',type=Path)
    opts=p.parse_args()
    print('完成',len(generate(opts.bin.resolve(),opts.recipes,opts.out,opts.tier)),'份角色配方')
