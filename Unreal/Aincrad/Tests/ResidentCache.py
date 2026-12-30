"""Exercise the real resident cache in a disposable project, without touching an active GM."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

UE = Path(__file__).resolve().parents[1]
TOOL = Path('Plugins/AetherForge/Tools/Residents')
CARDS = Path('Source/Aincrad/Play/AF/ResidentCards.inl')
BUNDLE = 'ResidentHeads.bin'
FORMS = 'ResidentForms.bin'
INDEX = 'residents/index.json'

def check(root):
    # Use only the source directories required by the generator, never a user's caches.
    for folder in ('Source','Plugins/AetherForge','Validation/Atelier'):
        shutil.copytree(UE/folder,root/folder,
                        ignore=shutil.ignore_patterns('Binaries','Intermediate','build','__pycache__'))
    (root/'Art/People').mkdir(parents=True)
    shutil.copy2(UE/'Art/People/Motion.bin',root/'Art/People/Motion.bin')
    env = {k:v for k,v in os.environ.items() if k not in ('AF_PLUGIN','ATELIER','AINCRAD_SCALE_ROOT')}
    def path(key):
        return root/('Art/People' if key in (BUNDLE,FORMS) else 'ScaleGM')/key
    def digest(file):
        with file.open('rb') as stream:
            return hashlib.file_digest(stream,'sha256').hexdigest()
    def assets():
        files=json.loads((root/'ScaleGM/.resident-cache.json').read_text())['assets']
        assert len(files)==51 and all(digest(path(n))==h for n,h in files.items())
        return files
    def snapshot():
        return {k:(path(k).stat().st_ino,path(k).stat().st_mtime_ns) for k in assets()}
    def untouched(before,allowed):
        after=snapshot()
        assert {n for n in before if before[n]!=after[n]} <= allowed
    def damage(name,offset):
        file=path(name)
        stat=file.stat()
        with file.open('r+b') as stream:
            stream.seek(offset)
            b=stream.read(1)
            stream.seek(offset)
            stream.write(bytes([b[0]^1]))
        os.utime(file,ns=(stat.st_atime_ns,stat.st_mtime_ns))
    cmd=[sys.executable,'-B',str(TOOL/'cache.py')]
    def run():
        output=subprocess.check_output(cmd,cwd=root,env=env,text=True)
        print(output.strip(),flush=True)
        return output
    run()
    # Keep a reader on the old inode as a second writer publishes new
    # tool binaries. Simulate live DCC consumers without altering a real cache.
    test=r"""
from pathlib import Path
import os,sys
sys.path.insert(0,'Plugins/AetherForge/Tools/Residents')
from cache import publish_tools
src=Path('replacement')
dst=Path('concurrent')
src.mkdir();dst.mkdir()
name='Reduce.dylib' if sys.platform=='darwin' else 'Reduce.so'
(src/name).write_bytes(b'next compiler output')
(dst/name).write_bytes(b'current mapped pages')
with (dst/name).open('rb') as before:
    publish_tools(src,dst,[name])
    assert before.read()==b'current mapped pages'
    assert os.fstat(before.fileno()).st_ino!=(dst/name).stat().st_ino
    assert (dst/name).read_bytes()==b'next compiler output'
"""
    subprocess.run([sys.executable,'-B','-c',test],cwd=root,env=env,check=True)
    before=snapshot()
    assert 'verified' in run()
    untouched(before,set())
    # Only a boar's profile changes. This used to invalidate all eight
    # residents and the three AF executables despite identical geometry.
    boar=root/'Source/Aincrad/Play/AF/BoarCard.h'
    originalBoar=boar.read_bytes()
    boar.write_bytes(originalBoar+b'\n// Edit the independent M01 profile.\n')
    assert 'verified' in run()
    untouched(before,set())
    boar.write_bytes(originalBoar)
    # Checking both a direct and an included dependency prevents replacing
    # the old directory scan with an incomplete list of files.
    native = r"""
import sys
from pathlib import Path
sys.path.insert(0,'Plugins/AetherForge/Tools/Residents')
from cache import signature
initial=signature()
for item in ('Source/Aincrad/Wear/LayerContact.h',
             'Source/Aincrad/Wear/A02/CourierPaper.inl',
             'Plugins/AetherForge/CoreLib/include/af/CharacterControls.def'):
    p=Path(item)
    before=p.read_bytes()
    p.write_bytes(before+b'\n')
    assert signature()['common']!=initial['common'],item
    p.write_bytes(before)
assert signature()==initial
"""
    subprocess.run([sys.executable,'-B','-c',native],cwd=root,env=env,check=True)
    card=root/CARDS
    original=card.read_text()
    part=original.index('AF_CARD(1, "A02"')
    adjusted=original[:part]+original[part:].replace('AF_DETAIL(browPeak, 0.0)','AF_DETAIL(browPeak, 1.0)',1)
    assert adjusted!=original
    card.write_text(adjusted)
    assert 'rebuild A02\n' in run()
    untouched(before,{k for k in before if '/A02.' in k}|{INDEX,BUNDLE,FORMS})
    expected=assets()
    before=snapshot()
    path('cloth/A02.rig').unlink()
    damage('residents/K01.glb',1024)
    damage(BUNDLE,560)
    damage(INDEX,234)
    jobs=[subprocess.Popen(cmd,cwd=root,env=env,stdout=subprocess.PIPE,text=True) for _ in range(2)]
    outputs=[job.communicate()[0] for job in jobs]
    assert all(job.returncode==0 for job in jobs)
    assert sum('rebuild A01,A02,K01\n' in result for result in outputs)==1
    assert sum('verified' in result for result in outputs)==1
    untouched(before,{'cloth/A02.rig','residents/K01.glb',BUNDLE,INDEX})
    assert assets()==expected
    before=snapshot()
    path(INDEX).unlink()
    damage(BUNDLE,0)
    damage(FORMS,24)
    assert 'shared index/bundle' in run()
    untouched(before,{INDEX,BUNDLE,FORMS})
    assert assets()==expected
    # Independent full authoring path, including coloured GLBs and both packet checks.
    subprocess.run([sys.executable,'-B',str(TOOL/'build.py'),'--publish','--out','reference'],
                   cwd=root,env=env,check=True)
    for key,value in expected.items():
        assert digest(root/'reference/AF'/key)==value,key
    print('PASS cold, warm, separate animal, included headers, one card, concurrent repair, AFH4, full authoring parity (51 files)')

if __name__=='__main__':
    if not __debug__:
        raise RuntimeError('Enable Python assertions for the cache tests')
    with tempfile.TemporaryDirectory(prefix='af-cache-test-') as work:
        check(Path(work))
