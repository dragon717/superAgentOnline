"""Narrow read-only local adapter for the native trial-room solver."""
from collections import OrderedDict
from pathlib import Path
from urllib.parse import parse_qs,urlsplit
import hashlib,json,math,os,re,struct,subprocess,threading

ROOT=Path(os.environ.get('AINCRAD_SCALE_ROOT',Path(__file__).resolve().parent)).resolve()
ASSETS=ROOT/'cloth'
BINARY=Path(os.environ.get('AINCRAD_SCALE_SOLVER',ASSETS/'ScaleCloth'))
LOCK=threading.BoundedSemaphore(2)
CACHE_LOCK=threading.Lock()
CACHE=OrderedDict()

def parse(path):
    q=parse_qs(urlsplit(path).query,keep_blank_values=True,strict_parsing=True,max_num_fields=3)
    if set(q)!={'id','fit','wind'} or any(len(a)!=1 for a in q.values()):raise ValueError('query')
    key=q['id'][0]
    if not re.fullmatch(r'[AK]0[1-4]',key):raise ValueError('resident')
    def scalar(name,maxv):
        raw=q[name][0]
        if not re.fullmatch(r'(?:0|[1-9][0-9]?)(?:\.[0-9]{1,4})?',raw):raise ValueError(name)
        value=float(raw)
        if not 0<=value<=maxv:raise ValueError(name)
        return value
    return key,scalar('fit',1.),scalar('wind',8.)

def resolve(key,fit,wind):
    rig=ASSETS/(key+'.rig')
    model=ROOT/'residents'/(key+'.glb')
    spec=ASSETS/(key+'.json');weights=ASSETS/(key+'.map')
    signature=tuple((p.stat().st_mtime_ns,p.stat().st_size) for p in (BINARY,model,rig,spec,weights))
    cache_key=(key,fit,wind,signature)
    with CACHE_LOCK:
        if cache_key in CACHE:return CACHE[cache_key]
    meta=json.loads(spec.read_text(encoding='utf-8'))
    if meta['id']!=key or meta['meshBytes']!=model.stat().st_size:raise RuntimeError('mesh changed')
    h=hashlib.sha256()
    with model.open('rb') as src:
        for block in iter(lambda:src.read(1024*1024),b''):h.update(block)
    if h.hexdigest()!=meta['sha256']:raise RuntimeError('stale binding')
    raw=subprocess.run([str(BINARY),str(rig),str(fit),str(wind),'1'],
               stdin=subprocess.DEVNULL,capture_output=True,check=True,timeout=8).stdout
    info,frames=raw.split(b'\n',1)
    stats=json.loads(info)
    if stats['nodes']!=meta['nodes'] or len(frames)!=stats['frames']*stats['nodes']*12:raise RuntimeError('frame length')
    if not stats['mainAccepted'] or max(stats[k] for k in ['seamMm','pinMm','bodyMm','contactMm'])>.5:
        raise RuntimeError('cloth constraints')
    if stats['groundMm']<0 or not all(math.isfinite(x) for x in stats.values()):raise RuntimeError('invalid result')
    mapping=weights.read_bytes()
    if len(mapping)!=meta['mapBytes']:raise RuntimeError('weight map')
    meta.update(stats,fit=fit,wind=wind,solver='Aincrad Wear / NeDO student')
    text=json.dumps(meta,separators=(',',':'),allow_nan=False).encode('utf-8')
    text+=b' '*(-len(text)%4)
    data=struct.pack('<I',len(text))+text+mapping+frames
    with CACHE_LOCK:
        CACHE[cache_key]=data
        while len(CACHE)>6:CACHE.popitem(last=False)
    return data

def serve(request):
    if request.headers.get('Sec-Fetch-Site','') not in ('','same-origin','none'):
        return request.send_error(403)
    try:args=parse(request.path)
    except ValueError:return request.send_error(400,'Invalid fitting parameters')
    if not LOCK.acquire(timeout=1.):return request.send_error(503,'Solver busy')
    try:
        payload=resolve(*args)
    except (ValueError,RuntimeError,OSError,subprocess.SubprocessError,KeyError) as err:
        print('Cloth solve failed:',type(err).__name__,str(err)[:140],flush=True)
        return request.send_error(503,'Fitting unavailable')
    finally:LOCK.release()
    request.send_response(200)
    request.send_header('Content-Type','application/octet-stream')
    request.send_header('Content-Length',str(len(payload)))
    request.end_headers()
    try:request.wfile.write(payload)
    except (ConnectionResetError,BrokenPipeError):pass
