"""Reconstruct verified UE 5.9 packages from pixels or an identical sibling bulk.

The asset's imports, properties, IDs, payload header and trailer are the
artist's original bytes. Only the reproducible bulk payload is derived.
"""
from concurrent.futures import ThreadPoolExecutor
from functools import lru_cache
from hashlib import sha256
from pathlib import Path
import ctypes
import json
import os
import struct
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
INDEX = HERE / 'Packages.json'
MAGIC = bytes.fromhex('b7756362')
VERSION = '2.9.16'

def split(blob):
    offset = blob.find(MAGIC)
    if offset < 4 or blob[:4] != bytes.fromhex('c1832a9e'):
        raise ValueError('Expected a UE package with compressed bulk data')
    method, codec, level, exp, count, raw, length = struct.unpack_from('>4B I Q Q', blob, offset+8)
    if (method,codec,level,exp) != (3,3,3,18) or count != (raw+262143)//262144 or count > 4096:
        raise ValueError('Unexpected compression format')
    first = offset+64+4*count
    end = offset+length
    if (end+20 != len(blob) or blob[-4:] != blob[:4] or
            sum(struct.unpack_from(f'>{count}I',blob,offset+64)) != end-first):
        raise ValueError('Invalid block boundaries')
    return blob[:first], blob[first:end], blob[end:]

@lru_cache(maxsize=1)
def codec():
    # Use only the SDK in the installed engine. No redistribution of UE binaries.
    engine = Path(os.environ.get('UE_ENGINE_DIR') or
                  Path(os.environ.get('UE_ROOT','/Users/Shared/Epic Games/UE_5.9')) / 'Engine')
    lib = engine / f'Source/Runtime/OodleDataCompression/Sdks/{VERSION}/lib/Mac/liboo2coremac64.{VERSION}.dylib'
    dll = ctypes.CDLL(str(lib))
    encode = dll.OodleLZ_Compress
    i,p,n = ctypes.c_int,ctypes.c_void_p,ctypes.c_ssize_t
    encode.argtypes = [i,p,n,p,i,p,p,p,p,n]
    encode.restype = n
    bound = dll.OodleLZ_GetCompressedBufferSizeNeeded
    bound.argtypes = [i,n]
    bound.restype = n
    return encode,bound(8,262144)

def texture_payload(path):
    import numpy as np
    from PIL import Image
    with Image.open(path) as image:
        w,h = image.size
        # The selected textures are power-of-two BGRA8 with one base mip.
        if w not in (256,512,1024,2048,4096) or h not in (256,512,1024,2048,4096):
            raise ValueError(f'Unsupported texture extent {image.size} for {path}')
        pixels = np.frombuffer(image.convert('RGBA').tobytes('raw','BGRA'),dtype=np.uint8).reshape(h,w*4)
    # UE Delta stores a literal first row for each 32K-pixel stripe and
    # unsigned differences from the previous row for the remaining rows.
    rows = 32768 // min(w,1024)
    delta = np.empty_like(pixels)
    np.subtract(pixels[1:],pixels[:-1],out=delta[1:])
    delta[::rows] = pixels[::rows]
    data = memoryview(delta).cast('B')
    encode,capacity = codec()
    buf = ctypes.create_string_buffer(capacity)
    chunks = []
    for start in range(0,len(data),262144):
        block = bytes(data[start:start+262144])
        written = encode(8,block,len(block),buf,3,None,None,None,None,0)
        if not 0 < written <= capacity:
            raise ValueError(f'Compression failed for {path}')
        chunks.append(buf[:written] if written < len(block) else block)
    return b''.join(chunks)

def payload(source):
    src = ROOT / source
    if src.suffix == '.png':
        return texture_payload(src)
    if src.suffix == '.uasset':
        return split(src.read_bytes())[1]
    raise ValueError(source)

def metadata(name):
    return HERE/'Packages'/Path(name).relative_to('Content').with_suffix('.meta')

def record(name,source):
    """Save a recipe only if regenerating its payload is lossless."""
    path = ROOT / name
    data = path.read_bytes()
    before,bulk,after = split(data)
    if payload(source) != bulk:
        raise ValueError(f'Keep {name} as a full original. Its source bytes differ from {source}.')
    meta = metadata(name)
    meta.parent.mkdir(parents=True,exist_ok=True)
    encoded = zlib.compress(before+after,9)
    if not meta.exists() or meta.read_bytes() != encoded:
        pending = meta.with_suffix('.tmp')
        pending.write_bytes(encoded)
        pending.replace(meta)
    return {'source':source,'sha256':sha256(data).hexdigest(),'meta':sha256(encoded).hexdigest()}

def capture(name):
    index = json.loads(INDEX.read_bytes())
    index[name] = record(name,index[name]['source'])
    pending = INDEX.with_suffix('.tmp')
    pending.write_text(json.dumps(index,indent=2,sort_keys=True)+'\n')
    pending.replace(INDEX)

def restore(name,entry,batch):
    meta = metadata(name).read_bytes()
    if sha256(meta).hexdigest() != entry['meta']:
        raise ValueError(f'The metadata for {name} has changed')
    header = zlib.decompress(meta)
    dest = batch / name
    dest.parent.mkdir(parents=True,exist_ok=True)
    with dest.open('wb') as out:
        out.write(header[:-20])
        out.write(payload(entry['source']))
        out.write(header[-20:])

def build(names,batch,ensure,groups):
    index = json.loads(INDEX.read_bytes())
    sources = {index[name]['source'] for name in names}
    for group,outputs in groups.items():
        if sources.intersection(outputs):
            ensure(group)
    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(lambda name:restore(name,index[name],batch),names))
