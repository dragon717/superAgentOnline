"""Restore only reviewed, reproducible UE inputs. No downloads or engine imports."""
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

ROOT = Path(__file__).resolve().parents[1]
CATALOG = json.loads(Path(__file__).with_name('DerivedAssets.json').read_text())
WORK = ROOT/'LocalProof/DerivedAssets'
GIANTS = ROOT/'Plugins/AetherForge/Tools/Giants'

def sha(path):
    with path.open('rb') as file:
        return hashlib.file_digest(file,'sha256').hexdigest()

def matches(path, ref):
    if not path.is_file():return False
    if isinstance(ref,str):return sha(path)==ref
    if 'previous' in ref:return sha(path)==ref['file']
    if sha(path) in (ref['file'],ref['baked']):return True
    # Alternative PNG encoders may change DEFLATE blocks. Never accept a
    # different colour channel, alpha byte, orientation or dimension.
    from PIL import Image
    try:
        with Image.open(path) as image:
            return (image.mode=='RGBA' and image.size==(4096,4096) and
                    hashlib.sha256(image.tobytes()).hexdigest()==ref['rgba'])
    except (OSError,ValueError):return False

def build(group,batch):
    src=ROOT/'Source/Aincrad'
    clay=ROOT/'Validation/Atelier/Residents/Clay'
    art=ROOT/'Editor/Landscape'
    output=batch/'Art/People'
    editor=batch/'Editor/Landscape'
    editor.mkdir(parents=True);output.mkdir(parents=True)
    env=os.environ.copy()
    env['PATH']=str(Path(sys.executable).parent)+':'+env.get('PATH','')
    for key in ('IPHONEOS_DEPLOYMENT_TARGET','XROS_DEPLOYMENT_TARGET','AF_PLUGIN','ATELIER'):
        env.pop(key,None)
    def run(*cmd):
        subprocess.run(cmd,cwd=batch,env=env,check=True)
    def compile_tool(*sources):
        env['SDKROOT']=subprocess.check_output(['xcrun','--sdk','macosx','--show-sdk-path'],text=True).strip()
        run('xcrun','--sdk','macosx','clang++','-O3','-std=c++17','-I',src,'-I',src/'Play',
            '-Wl,-dead_strip',*sources,'-o',batch/'generate')
        return batch/'generate'
    if group in ('ground','leaves'):
        task='bake_tiles.py' if group=='ground' else 'gen_r8_textures.py'
        if group=='ground':(batch/'Art/Surfaces').symlink_to(ROOT/'Art/Surfaces')
        shutil.copyfile(art/task,editor/task)
        run(sys.executable,'-B',editor/task)
    elif group=='fluid':
        folder=batch/'Design/Effects/Fluid'
        shutil.copytree(ROOT/'Design/Effects/Fluid',folder,ignore=shutil.ignore_patterns('*.raw','*.png','bake'))
        run('bash',folder/'run.sh')
        (batch/'Editor/Volumetrics').mkdir()
        for phase,name in [('flame','Gas'),('burst','Expansion')]:
            shutil.copyfile(folder/(phase+'.png'),batch/f'Editor/Volumetrics/T_{name}.png')
    elif group=='canopy':
        from PIL import Image
        tool=compile_tool(ROOT/'Design/Environment/RealTrees/real_tree_core.cpp')
        with Image.open(art/'T_RealCanopy.png') as image:
            (batch/'atlas.raw').write_bytes(image.convert('RGBA').tobytes())
        run(tool,batch/'atlas.raw',output/'RealTrees.bin',batch,'--reuse-atlas')
    elif group in ('showroom','head'):
        from source_archive import restore
        restore(group,CATALOG[group],batch)
    elif group=='score':
        score=batch/'Art/Score'
        score.mkdir(parents=True,exist_ok=True)
        run(sys.executable,'-B',ROOT/'Validation/sound.py',score/'clock.wav','--cue','welcome',
            '--trace',ROOT/'Art/Score/welcome.csv','--stems')
    elif group=='boar':
        tool=compile_tool(clay/'BoarScale.cpp',*(src/'Play'/f'{name}.cpp' for name in ('Boar','Wildlife','Draw')),
                          src/'Spatial/Space.cpp')
        run(tool,batch/'standing.bin')
        run(sys.executable,'-B',clay/'scale_exchange.py',batch/'ScaleGM','--boar',batch/'standing.bin')
    elif group=='controls':
        run('zsh',clay/'ScaleGM/compile_controls.zsh',batch/'ScaleGM')
    else:
        generator,folder={
            'trees':('RealTrees/r8_hero_trees.cpp','RealTrees_R8'),
            'vines':('Vines/export_r8_vines.cpp','Vines_R8'),
            'flora':('Flora/r9_ground_flora.cpp','Flora_R9')}[group]
        run(compile_tool(ROOT/'Design/Environment'/generator),output/folder)

def groups():
    import package_source
    packages = json.loads(package_source.INDEX.read_bytes())
    return {**CATALOG, 'packages': {name:row['sha256'] for name,row in packages.items()},
            'giants': json.loads((GIANTS/'approved.json').read_bytes())}

def publish(source, dest, ref, previous):
    # No change is made until the entire new batch has been verified.
    if dest.is_symlink():
        raise ValueError(f'Unexpected link at {dest}')
    current = sha(dest) if dest.exists() else None
    if current != previous:
        raise RuntimeError(f'{dest} changed during reconstruction')
    dest.parent.mkdir(parents=True,exist_ok=True)
    if current:
        original = WORK/'Previous'/current/dest.relative_to(ROOT)
        original.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(dest,original)
        if sha(original) != current:
            raise RuntimeError(f'Could not preserve {dest}')
    with tempfile.NamedTemporaryFile(delete=False,dir=dest.parent,prefix='.'+dest.name+'.') as tmp:
        pending = Path(tmp.name)
    try:
        shutil.copy(source,pending)
        if not matches(pending,ref):
            raise IOError(f'Incomplete copy of {dest}')
        if dest.is_symlink() or (sha(dest) if dest.exists() else None) != current:
            raise RuntimeError(f'{dest} was edited during publication')
        pending.replace(dest)
    finally:
        pending.unlink(missing_ok=True)

def ensure(group, repair=False):
    expected = groups()[group]
    WORK.mkdir(parents=True,exist_ok=True)
    with (WORK/(group+'.lock')).open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        start = monotonic()
        missing = {}
        for name,ref in expected.items():
            path = ROOT/name
            if path.is_symlink():
                raise ValueError(f'Unexpected link at {name}')
            if matches(path,ref):
                continue
            previous = sha(path) if path.exists() else None
            # Roll forward only a specifically reviewed predecessor. Reuse
            # this exact digest when protecting edits made during the build.
            known = isinstance(ref,dict) and previous in ref.get('previous',())
            if previous and not (repair or known):
                # An artist may be in the middle of a re-import. The local
                # package is never silently overwritten by an older recipe.
                if group in ('showroom','head'):
                    print(f'LOCAL {name} differs from the archived edition. Keeping local edit.',file=sys.stderr)
                    continue
                if group == 'packages':
                    import package_source
                    try:
                        package_source.split(path.read_bytes())
                    except ValueError:
                        raise RuntimeError(f'Damaged or unfamiliar {name}. Inspect it before using --repair packages.') from None
                    print(f'LOCAL unrecorded package {name}. Keep the original or use --capture after review.',file=sys.stderr)
                    continue
                raise RuntimeError(f'Local changes in {name}. Inspect them before using --repair {group}.')
            missing[name] = previous
        if not missing:
            print(f'{group}: read {len(expected)} in {monotonic()-start:.3f}s')
            return
        with tempfile.TemporaryDirectory(prefix='sao-rebuild-') as directory:
            batch = Path(directory)
            if group == 'packages':
                import package_source
                package_source.build(missing,batch,lambda key:ensure(key,repair),CATALOG)
            elif group == 'giants':
                # Both animals use the same authored metric rig on Mac and
                # visionOS. Never publish a changed skeleton over a live one.
                batch = batch/'creatures'
                if all(path.endswith('.surf') for path in missing):
                    # Repair just the damaged finishes from verified meshes.
                    env=dict(os.environ,AF_GIANT_OUTPUT=str(batch))
                    blender=os.environ.get('BLENDER_BIN') or shutil.which('blender') or '/Applications/Blender.app/Contents/MacOS/Blender'
                    (batch/'Art/Tide').mkdir(parents=True)
                    keys=[]
                    for name in missing:
                        mesh=Path(name).with_suffix('.mesh')
                        if not matches(ROOT/mesh,expected[str(mesh)]):
                            raise RuntimeError(f'Giant mesh changed during repair: {mesh}')
                        shutil.copyfile(ROOT/mesh,batch/mesh)
                        keys.append(mesh.stem)
                    subprocess.run([blender,'-b','--factory-startup','--disable-autoexec','--threads','3',
                        '--python-exit-code','1','-P',ROOT/'Editor/FieldLight/bake_tide.py','--',*keys],check=True,env=env)
                else:
                    opts=[] if any(p.endswith('.surf') for p in missing) else ['--geometry-only']
                    subprocess.run([sys.executable,'-B',GIANTS/'build.py',batch,'--verify',*opts],check=True)
            else:
                build(group,batch)
            for name in missing:
                if not matches(batch/name,expected[name]):
                    raise RuntimeError(f'{name} differs from its approved output. Originals preserved.')
            for name,previous in missing.items():
                publish(batch/name,ROOT/name,expected[name],previous)
            print(f'{group}: rebuilt {len(missing)} in {monotonic()-start:.3f}s')

def editor_inputs(group):
    # Unreal's own Python interpreter is independent of the modelling tools.
    python = shutil.which('python3.13',path='/Library/Frameworks/Python.framework/Versions/3.13/bin:/opt/homebrew/bin:'+os.environ.get('PATH',''))
    if not python:
        raise RuntimeError('Python 3.13 is required for source reconstruction')
    env = os.environ.copy()
    for name in ('PYTHONPATH','PYTHONHOME','__PYVENV_LAUNCHER__'):
        env.pop(name,None)
    subprocess.run([python,'-B',__file__,group],check=True,env=env)

def main():
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--verify',action='store_true',help='Verify all selected outputs without writing.')
    mode.add_argument('--repair',action='store_true',help='Back up local variations before restoring approved files.')
    mode.add_argument('--capture',metavar='INPUT',help='Record a reviewed UE package, showroom or head after round-trip verification.')
    parser.add_argument('groups',nargs='*')
    args = parser.parse_args()
    if args.capture:
        if args.groups:
            parser.error('Select a single package with --capture.')
        if args.capture in ('showroom','head'):
            from source_archive import capture
            WORK.mkdir(exist_ok=True,parents=True)
            with (WORK/'source.lock').open('a') as source,(WORK/(args.capture+'.lock')).open('a') as group:
                fcntl.flock(source,fcntl.LOCK_EX)
                fcntl.flock(group,fcntl.LOCK_EX)
                capture(args.capture,ROOT/'Editor/DerivedAssets.json')
            return
        import package_source
        package_source.capture(args.capture)
        return
    available = groups()
    requested = list(available) if not args.groups else args.groups
    if requested == ['game']:
        requested = ['canopy','packages','giants']
    for group in requested:
        if group not in available:
            parser.error('Specify game or any combination of '+', '.join(available))
    if args.verify:
        failed = [name for group in requested for name,ref in available[group].items()
                  if not matches(ROOT/name,ref)]
        if failed:
            raise SystemExit('Missing or changed outputs:\n'+'\n'.join(failed))
        print('Verified',sum(len(available[g]) for g in requested),'files')
        return
    if args.groups == ['game']:
        # No shared writers: terrain and the giant pair have separate locks.
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=1) as worker:
            task = worker.submit(ensure,'giants',args.repair)
            for group in ('canopy','packages'):
                ensure(group,args.repair)
            task.result()
    else:
        for group in requested:
            ensure(group,args.repair)

if __name__=='__main__':
    main()
