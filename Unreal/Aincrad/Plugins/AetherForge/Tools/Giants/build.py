"""Re-evaluate the two first-floor giant cards, or export edited Blender scenes.

This command always uses a new workspace. The standard project preparation
step installs only files matching the reviewed outputs in approved.json.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from time import monotonic

HERE=Path(__file__).resolve().parent
GAME=HERE.parents[3]
MODELS={'A':'巡行者','B':'守滩兽'}

def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source,'sha256').hexdigest()

def reconstruct(batch, authored=None, views=False, finish=True):
    if not __debug__:
        raise RuntimeError('AF needs validation enabled')
    blender=os.environ.get('BLENDER_BIN') or shutil.which('blender') or '/Applications/Blender.app/Contents/MacOS/Blender'
    if not Path(blender).is_file():
        raise RuntimeError('Blender 5.3.1 is needed to rebuild the AF giants. Set BLENDER_BIN.')
    batch=batch.resolve()
    for folder in ('models','versions','ScaleGM/giants','Art/Tide','Render'):
        (batch/folder).mkdir(parents=True,exist_ok=True)
    env=dict(os.environ,AF_GIANT_OUTPUT=str(batch))
    for k in ('PYTHONHOME','PYTHONPATH','__PYVENV_LAUNCHER__'):
        env.pop(k,None)
    def run(*args):
        subprocess.run(args,cwd=batch,env=env,check=True)
    def python(script,*args):
        run(sys.executable,'-B',HERE/script,*args)
    # Mesh edge enumeration changes with Blender's worker count. Keep the
    # same partition as the source, including on hosts with fewer cores.
    def studio(key,action,path=None):
        scene=[path] if path else []
        view_names=['正面','侧面','背面','俯视'] if views and action=='render' else []
        run(blender,'--background','--factory-startup','--disable-autoexec','--threads','11',*scene,
            '--python-exit-code','1','--python',HERE/'studio.py','--',action,key,*view_names)
    def model(key):
        path=(authored or batch/'models')/(MODELS[key]+'-雕刻灰模.blend')
        if not authored:
            python('create.py',key)
            studio(key,'build')
        if not path.is_file():
            raise FileNotFoundError(path)
        studio(key,'export',path)
        if views:
            studio(key,'render',path)
    def surface(key):
        run(blender,'--background','--factory-startup','--disable-autoexec','--threads','3',
            '--python-exit-code','1','--python',GAME/'Editor/FieldLight/bake_tide.py','--',key)
    with ThreadPoolExecutor(max_workers=2) as executor:
        list(executor.map(model,MODELS))
        python('skeleton.py')
        python('publish.py','06')
        if finish:
            list(executor.map(surface,MODELS))

def verify(batch,finish=True):
    expected=json.loads((HERE/'approved.json').read_text())
    bad=[path for path,ref in expected.items() if (finish or not path.endswith('.surf')) and
         (not (batch/path).is_file() or digest(batch/path)!=ref)]
    header=GAME/'Source/Aincrad/Tide/BindPoints.h'
    if (batch/'BindPoints.h').read_bytes()!=header.read_bytes():
        bad.append('BindPoints.h')
    if bad:
        raise ValueError('Giant outputs differ from the reviewed build: '+', '.join(bad))
    print('PASS AF giants, measured meshes, preview meshes, runtime weights, scale index and rig anchors',flush=True)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output',type=Path,help='New output folder')
    parser.add_argument('--from-blend',type=Path,help='Read the two edited .blend originals instead of evaluating the cards')
    parser.add_argument('--views',action='store_true',help='Render front, side, back and top in the new folder')
    parser.add_argument('--verify',action='store_true',help='Require parity with the approved game and GM')
    parser.add_argument('--geometry-only',action='store_true',help='Skip surface baking when inspecting geometry')
    args=parser.parse_args()
    args.output.mkdir(parents=True)
    start=monotonic()
    reconstruct(args.output,args.from_blend.resolve() if args.from_blend else None,args.views,not args.geometry_only)
    if args.verify:
        verify(args.output,not args.geometry_only)
    print(f'AF giant reconstruction {monotonic()-start:.3f}s',flush=True)
