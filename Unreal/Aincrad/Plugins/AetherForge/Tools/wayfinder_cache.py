"""Build the paired wing attachment and stone figure from an AF character card."""
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

AF=Path(__file__).resolve().parents[1]
UE=AF.parents[1]
CACHE=UE/'LocalProof/Wayfinder'
TARGET=UE/'Art/People/Wayfinder.bin'

def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()

def key():
    paths=[Path(__file__),AF/'Makefile',AF/'Examples/Wayfinder.h',AF/'Tools/Wayfinder.cpp',
           UE/'Source/Aincrad/Play/AF/WingMotion.h']
    paths.extend(sorted(p for p in (AF/'CoreLib').rglob('*') if p.suffix in ('.cpp','.h','.def','.inl')))
    return hashlib.sha256(''.join(digest(p) for p in paths).encode()).hexdigest()

def ensure():
    CACHE.mkdir(parents=True,exist_ok=True)
    stamp=CACHE/'source.json'
    with (CACHE/'lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        source=key()
        try:
            if json.loads(stamp.read_bytes())==[source,digest(TARGET)]:return
        except (ValueError,OSError):
            pass
        env=os.environ.copy()
        for k in ('XROS_DEPLOYMENT_TARGET','IPHONEOS_DEPLOYMENT_TARGET'):env.pop(k,None)
        env['SDKROOT']=subprocess.check_output(['xcrun','--sdk','macosx','--show-sdk-path'],text=True).strip()
        with tempfile.TemporaryDirectory(prefix='af-wayfinder-') as folder:
            base=Path(folder)
            binary=base/'af_wayfinder'
            subprocess.run(['make','-s','-j','4','-C',AF,'BUILD='+folder,binary],check=True,env=env)
            asset=base/'Wayfinder.bin'
            subprocess.run([binary,asset],check=True,env=env)
            if source!=key():raise RuntimeError('AF changed during construction')
            version=digest(asset)
            tmp=TARGET.with_suffix('.bin.af-tmp')
            try:
                shutil.copyfile(asset,tmp)
                if digest(tmp)!=version:raise IOError('Incomplete AF wayfinder')
                tmp.replace(TARGET)
            finally:tmp.unlink(missing_ok=True)
            stamp.write_text(json.dumps([source,version]))
if __name__=='__main__':ensure()
