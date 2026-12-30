"""Lossless local sources for the six native previews and the imported head."""
from hashlib import sha256
from pathlib import Path
import io
import json
import lzma
import subprocess
import tarfile
import tempfile

ROOT=Path(__file__).resolve().parents[1]
ARCHIVES={'showroom':'Art/Showroom/Looks.tar.xz','head':'Design/MetaHuman/Forge/AdaHead.json.xz'}


def restore(group,names,batch,source=None):
    source=source or ROOT/ARCHIVES[group]
    if source.is_symlink():raise ValueError(f'Expected a regular source at {source}')
    if group=='head':
        name,=names
        dest=batch/name
        dest.parent.mkdir(parents=True,exist_ok=True)
        dest.write_bytes(lzma.decompress(source.read_bytes()))
        return
    expected={Path(n).name:n for n in names}
    with tarfile.open(source,'r|xz') as pack:
        for item in pack:
            if not item.isfile() or item.name not in expected:
                raise ValueError(f'Unexpected preview member: {item.name}')
            dest=batch/expected.pop(item.name)
            dest.parent.mkdir(parents=True,exist_ok=True)
            with pack.extractfile(item) as stream:
                dest.write_bytes(stream.read())
    if expected:raise ValueError(f'Incomplete {source}')


def capture(group,manifest):
    """Record a reviewed local edit. Never overwrite the loose originals."""
    initial=manifest.read_bytes()
    catalog=json.loads(initial)
    names=sorted(catalog[group])
    originals={}
    for name in names:
        path=ROOT/name
        if path.is_symlink() or not path.is_file():raise ValueError(f'Missing regular input: {name}')
        originals[name]=path.read_bytes()
        if group=='showroom':
            subprocess.run(['usdchecker',path],check=True,stdout=subprocess.DEVNULL)
        else:
            head=json.loads(originals[name])
            if not all(head.get(k) for k in ('vertices','bones','materials','triangles')):
                raise ValueError('Incomplete head model')
    dest=ROOT/ARCHIVES[group]
    with tempfile.TemporaryDirectory(dir=dest.parent,prefix='.source-') as folder:
        candidate=Path(folder)/dest.name
        if group=='head':
            candidate.write_bytes(lzma.compress(originals[names[0]],preset=6))
        else:
            with tarfile.open(candidate,'w:xz',format=tarfile.USTAR_FORMAT,preset=7) as pack:
                for name,data in originals.items():
                    info=tarfile.TarInfo(Path(name).name)
                    info.size=len(data);info.mode=0o644
                    pack.addfile(info,io.BytesIO(data))
        root=Path(folder)/'verify'
        restore(group,names,root,candidate)
        for name,data in originals.items():
            if (root/name).read_bytes()!=data or (ROOT/name).read_bytes()!=data:
                raise RuntimeError(f'Changed during capture: {name}')
            catalog[group][name]=sha256(data).hexdigest()
        if initial!=manifest.read_bytes() or dest.is_symlink():
            raise RuntimeError('Source index changed during capture')
        index=Path(folder)/manifest.name
        index.write_text(json.dumps(catalog,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
        candidate.replace(dest)
        index.replace(manifest)
    print('Verified',len(names),'source files and recorded',dest.relative_to(ROOT))
