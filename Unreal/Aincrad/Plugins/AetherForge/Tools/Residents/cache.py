"""Verify and rebuild just the changed AF residents. Keep AFH4 byte-compatible."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path
from time import monotonic
import fcntl
import hashlib
import json
import shutil
import struct
import sys
import tempfile

from cards import SOURCE, cards
from form_cache import NAME as FORMS

HERE = Path(__file__).resolve().parent
PLUGIN = HERE.parents[1]
GAME = PLUGIN.parents[1]
ROOT = GAME / 'ScaleGM'
CLAY = GAME / 'Validation/Atelier/Residents/Clay'
MANIFEST = ROOT / '.resident-cache.json'
ROLES = ('A01','A02','A03','A04','K01','K02','K03','K04')
HEADS = 'ResidentHeads.bin'
INDEX = 'residents/index.json'
HEADER = struct.pack('<4sI', b'AFH4', len(ROLES))
DIMENSIONS = GAME / 'Source/Aincrad/People/ResidentDimensions.h'

def encode(obj):
    return json.dumps(obj, ensure_ascii=False, separators=(',',':'), allow_nan=False).encode()

def signature():
    """Separate common dependencies from the eight literal card records."""
    common = sha256()
    sys.path.insert(0,str(HERE.parent))
    from native_inputs import sources
    sys.path.pop(0)
    src=GAME/'Source/Aincrad'
    # The presentation tools, other character classes and their recipes
    # share a repository, not a dependency on each other's output.
    paths={HERE.parent/'native_inputs.py',PLUGIN/'Makefile',GAME/'Art/People/Motion.bin',DIMENSIONS}
    for root in (HERE,PLUGIN/'Tools/CharacterRoom',CLAY,CLAY.parent/'NeDO',GAME/'Validation/Atelier/Forms'):
        paths.update(root.rglob('*.py'))
    paths.update(sources([*(PLUGIN/'CoreLib/src').glob('*.cpp'),PLUGIN/'Tools/Character.cpp'],
                         [PLUGIN/'CoreLib/include',PLUGIN/'Examples',src/'Wear']))
    paths.update(sources([CLAY/'ScaleCloth.cpp',HERE/'Reduce.cpp'],[src]))
    # CharacterRoom/fields.py also reads this schema at run time.
    paths.add(PLUGIN/'CoreLib/include/af/CharacterControls.def')
    paths.discard(SOURCE)
    for path in sorted(paths):
        common.update(path.relative_to(GAME).as_posix().encode()+b'\0')
        common.update(sha256(path.read_bytes()).digest())
    recipes = cards()
    if tuple(recipes) != ROLES:
        raise ValueError('Unexpected resident order')
    return dict(common=common.hexdigest(), cards={
        code:sha256(encode(recipes[code])).hexdigest() for code in ROLES})

def pieces(code):
    for folder,suffix in [('residents','glb'),('residents','overview.glb'),('residents','face'),
                          ('cloth','json'),('cloth','map'),('cloth','rig')]:
        yield f'{folder}/{code}.{suffix}'

def outputs():
    yield INDEX, ROOT/INDEX
    for code in ROLES:
        for name in pieces(code):
            yield name, ROOT/name
    yield HEADS, GAME/'Art/People'/HEADS
    yield FORMS, GAME/'Art/People'/FORMS

def digest(path):
    with path.open('rb') as src:
        return hashlib.file_digest(src,'sha256').hexdigest()

def inventory():
    def inspect(item):
        name,path = item
        try:
            return name, digest(path) if path.is_file() and not path.is_symlink() else None
        except OSError:
            return name, None
    with ThreadPoolExecutor(max_workers=5) as workers:
        return dict(workers.map(inspect, outputs()))

def read_manifest():
    try:
        meta = json.loads(MANIFEST.read_bytes())
        if meta.pop('checksum') != sha256(encode(meta)).hexdigest():
            return {}
        return meta
    except (OSError,ValueError,KeyError,TypeError,AttributeError):
        return {}

def previous(meta, keys, current):
    """A bad segment must never be copied into a new shared bundle."""
    reusable = {}
    if not meta or meta['recipe']['common'] != keys['common']:
        return reusable
    try:
        with (GAME/'Art/People'/HEADS).open('rb') as stream:
            stream.seek(len(HEADER))
            for i,code in enumerate(ROLES):
                rec = meta['roles'][code]
                chunk = stream.read(rec['size'])
                if (meta['recipe']['cards'][code] == keys['cards'][code] and
                    all(current[n] == meta['assets'][n] for n in pieces(code)) and
                    chunk[:4] == struct.pack('<I',i) and sha256(chunk).hexdigest() == rec['sha256']):
                    reusable[code] = (rec['row'],chunk)
    except (OSError,ValueError,KeyError,TypeError):
        return {}
    return reusable

def build_role(args):
    from io import BytesIO
    from parts import Cast
    from levels import Reducer
    from game_export import game
    from gallery import publish_role
    work,native,code = args
    actor = Cast(work,code,direct=True)
    reducer = Reducer(native)
    stream = BytesIO()
    levels,_ = game(stream,actor,reducer)
    return code,(publish_role(work/'AF',actor,levels,reducer),stream.getvalue())

def publish_tools(source, destination, names):
    # dyld validates mapped code pages on demand. Rewriting a signed file
    # through an open inode can kill a simultaneous reader, even when the
    # completed file on disk passes verification. Publish by rename.
    destination.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination,prefix='.af-tools-') as folder:
        pending=Path(folder)
        for name in names:
            shutil.copy2(source/name,pending/name)
            if digest(pending/name)!=digest(source/name):
                raise IOError('Incomplete AF native tool '+name)
        for name in names:
            (pending/name).replace(destination/name)

def native_tools(work, revision):
    from build import prepare
    from levels import Reducer
    native = GAME/'LocalProof/ResidentNative'
    stamp = native/'inputs.json'
    files = ('af_character','af_cloth','Reduce.dylib' if sys.platform=='darwin' else 'Reduce.so')
    def identity():
        return dict(source=revision,files={n:digest(native/n) for n in files})
    try:
        ready = json.loads(stamp.read_bytes()) == identity()
    except (ValueError,OSError):
        ready = False
    if ready:
        # A card edit never changes the common native template.
        prepare(work,native,cloth=True,compile_tools=False)
    else:
        # Do not depend on the ordering of source mtimes after a checkout.
        # Build into a fresh directory and keep only the three final tools.
        tmp = work/'native'
        prepare(work,tmp,cloth=True)
        Reducer(tmp)
        publish_tools(tmp,native,files)
        pending=stamp.with_suffix('.tmp')
        pending.write_bytes(encode(identity()))
        pending.replace(stamp)
    return native

def generate(work, changed, records, revision):
    from runtime import CODES
    if tuple(CODES) != ROLES:
        raise ValueError("Runtime role order differs from the AF cards")
    from gallery import index
    from check import audit
    from ScaleGM import body_measures
    target = work/'AF'
    (target/'cloth').mkdir(parents=True)
    (target/'residents').mkdir()
    if changed:
        native = native_tools(work,revision)
        shutil.copy2(native/'af_cloth',target/'cloth/ScaleCloth')
        (work/'stage').mkdir()
        (work/'stage/residents.json').write_bytes(encode(cards()))
        jobs = [(work,native,code) for code in changed]
        if len(jobs) == 1:
            records.update(map(build_role,jobs))
        else:
            from concurrent.futures import ProcessPoolExecutor
            from multiprocessing import get_context
            with ProcessPoolExecutor(max_workers=min(3,len(jobs)),mp_context=get_context('spawn')) as pool:
                records.update(pool.map(build_role,jobs))
    # Reuse only validated outputs. Links live only in the isolated batch.
    for code in ROLES:
        if code not in changed:
            for name in pieces(code):
                (target/name).symlink_to(ROOT/name)
    (target/INDEX).write_bytes(index([records[c][0] for c in ROLES]))
    (target/HEADS).write_bytes(HEADER+b''.join(records[c][1] for c in ROLES))
    from form_cache import generate as generate_forms
    generate_forms(target)
    if body_measures.generate(target).encode() != DIMENSIONS.read_bytes():
        raise RuntimeError('Review generated ResidentDimensions.h after changing body proportions.')
    audit(work, changed)
    return target

def install(target, keys, current, records):
    assets = {}
    for name,path in outputs():
        staged = target/name
        assets[name] = current[name] if staged.is_symlink() else digest(staged)
    if keys != signature() or current != inventory():
        raise RuntimeError('AF inputs changed while building. Retry with the current source.')
    for name,path in outputs():
        if assets[name] == current[name]:
            continue
        path.parent.mkdir(parents=True,exist_ok=True)
        tmp = path.with_name('.'+path.name+'.af-tmp')
        try:
            tmp.unlink(missing_ok=True)
            shutil.copyfile(target/name,tmp)
            if digest(tmp) != assets[name]:
                raise IOError('Invalid AF copy '+name)
            tmp.replace(path)
        finally:
            tmp.unlink(missing_ok=True)
    meta = dict(recipe=keys,assets=assets,roles={
        c:dict(size=len(raw),sha256=sha256(raw).hexdigest(),row=row)
        for c,(row,raw) in records.items()})
    meta['checksum'] = sha256(encode(meta)).hexdigest()
    tmp = MANIFEST.with_suffix('.tmp')
    tmp.write_bytes(encode(meta))
    tmp.replace(MANIFEST)

def ensure():
    if not __debug__:
        raise RuntimeError('AF verification requires Python assertions enabled')
    ROOT.mkdir(exist_ok=True)
    with (ROOT/'.resident-cache.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        start = monotonic()
        keys = signature()
        current = inventory()
        meta = read_manifest()
        if meta.get('recipe') == keys and meta.get('assets') == current:
            print(f'AF · 8 residents verified in {monotonic()-start:.3f}s')
            return
        records = previous(meta,keys,current)
        changed = [c for c in ROLES if c not in records]
        print('AF · rebuild', ','.join(changed) or 'shared index/bundle',flush=True)
        with tempfile.TemporaryDirectory(prefix='af-residents-') as temp:
            target = generate(Path(temp),changed,records,keys['common'])
            install(target,keys,current,records)
        print(f'AF · rebuilt in {monotonic()-start:.3f}s')

if __name__ == '__main__':
    ensure()
