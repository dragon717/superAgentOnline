"""Build AF resident assets on a cache miss. Never need a checked-in generated mesh."""
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from time import monotonic

HERE = Path(__file__).resolve().parent
PLUGIN = HERE.parents[1]
GAME = PLUGIN.parents[1]
ROOT = GAME / 'ScaleGM'
CLAY = GAME / 'Validation/Atelier/Residents/Clay'
MANIFEST = ROOT / '.resident-cache.json'
ROLES = ('A01','A02','A03','A04','K01','K02','K03','K04')

def signature():
    digest = hashlib.sha256()
    for root in (HERE, PLUGIN/'CoreLib', PLUGIN/'Tools/CharacterRoom', CLAY,
                 GAME/'Source/Aincrad/Play/AF', GAME/'Source/Aincrad/Wear', GAME/'Source/Aincrad/Deform',
                 CLAY.parent/'NeDO', GAME/'Validation/Atelier/Forms'):
        for path in sorted(root.rglob('*')):
            if path.suffix in ('.py','.cpp','.h','.inl','.mm') and path.is_file():
                digest.update(path.relative_to(GAME).as_posix().encode()+b'\0')
                digest.update(path.read_bytes())
    for path in [PLUGIN/'Makefile', PLUGIN/'Tools/Character.cpp', *sorted((PLUGIN/'Tools').glob('*.h'))]:
        digest.update(path.read_bytes())
    return digest.hexdigest()

def outputs():
    yield 'residents/index.json',ROOT/'residents/index.json'
    for role in ROLES:
        for folder,suffix in [('residents','glb'),('residents','overview.glb'),('residents','face'),
                              ('cloth','json'),('cloth','map'),('cloth','rig')]:
            key = f'{folder}/{role}.{suffix}'
            yield key,ROOT/key
    yield 'ResidentHeads.bin',GAME/'Art/People/ResidentHeads.bin'

def digest(path):
    with path.open('rb') as src:
        return hashlib.file_digest(src,'sha256').hexdigest()

def valid(key):
    try:
        meta = json.loads(MANIFEST.read_bytes())
        return (meta['recipe']==key and
                all(path.is_file() and digest(path)==meta['assets'][name] for name,path in outputs()))
    except (OSError,ValueError,KeyError,TypeError):
        return False

def install(folder,key):
    if key!=signature():
        raise RuntimeError('AF inputs changed while building. Retry with the current source.')
    if (folder/'ResidentDimensions.h').read_bytes()!=(GAME/'Source/Aincrad/People/ResidentDimensions.h').read_bytes():
        raise RuntimeError('Review generated ResidentDimensions.h after changing body proportions.')
    expected={name:digest(folder/name) for name,_ in outputs()}
    for name,path in outputs():
        path.parent.mkdir(parents=True,exist_ok=True)
        if path.is_file() and digest(path)==expected[name]:
            continue
        tmp=path.with_name('.'+path.name+'.af-tmp')
        try:
            shutil.copyfile(folder/name,tmp)
            tmp.replace(path)
        finally:
            tmp.unlink(missing_ok=True)
    tmp=MANIFEST.with_suffix('.tmp')
    tmp.write_text(json.dumps(dict(recipe=key,assets=expected)),encoding='utf-8')
    tmp.replace(MANIFEST)

def ensure():
    ROOT.mkdir(exist_ok=True)
    with (ROOT/'.resident-cache.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        start=monotonic()
        key=signature()
        if valid(key):
            print(f'AF · 8 residents verified in {monotonic()-start:.3f}s')
            return
        print('AF · 正在按项目配方重建八位居民，首次准备需几分钟。',flush=True)
        with tempfile.TemporaryDirectory(prefix='af-residents-') as work:
            out=Path(work)/'batch'
            subprocess.run([sys.executable,'-B',HERE/'build.py','--publish','--out',out],check=True)
            install(out/'AF',key)
        print(f'AF · rebuilt in {monotonic()-start:.3f}s')

if __name__=='__main__':
    ensure()
