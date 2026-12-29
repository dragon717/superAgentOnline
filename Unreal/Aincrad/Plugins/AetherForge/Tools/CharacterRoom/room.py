"""Read-only, local T-pose editor. It serves generated buffers, not the source tree."""
import argparse, functools, json, subprocess, threading, sys, os
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler
from pathlib import Path
from urllib.parse import parse_qs,urlsplit
from meshes import generated,simulate
from rig import exercise_mesh
from fields import FIELDS,GEOMETRY

HERE=Path(__file__).resolve().parent
WEB={'/':'index.html','/room.js':'room.js','/studio.js':'studio.js','/room.css':'room.css','/movement.js':'movement.js','/training.js':'training.js','/dynamics.js':'dynamics.js','/adjuster.js':'adjuster.js'}
LIMITS={**GEOMETRY,'hair':(0,1)}
LOCK=threading.BoundedSemaphore(2)

def parameters(q,*,motion=False):
    data=parse_qs(q,strict_parsing=True,keep_blank_values=True,max_num_fields=len(LIMITS)+5)
    if any(len(v)!=1 for v in data.values()):raise ValueError('Duplicate')
    s={k:v[0] for k,v in data.items()}
    if motion:
        wind=float(s.pop('wind','1.85'))
        if not 0<=wind<=8:raise ValueError('Wind')
    real=s.pop('source','new')
    layer=s.pop('wear','full')
    tier=s.pop('tier','preview')
    if real!='new' or layer not in ('base','full') or tier not in ('studio','preview'):
        raise ValueError('Mode')
    values={}
    for k,v in s.items():
        if k=='seed':
            if not v.isascii() or not v.isdecimal() or len(v)>20 or int(v)>=2**64:raise ValueError('Seed')
            values[k]=int(v)
            continue
        if k not in LIMITS:raise ValueError('Option')
        a,b=LIMITS[k];x=float(v)
        if not a<=x<=b:raise ValueError(k)
        if k=='hair' and x not in (0,1):raise ValueError('Hair')
        values[k]=x
    ratio=values.get('span-mm',1622)/values.get('height-mm',1623)
    if not .86<=ratio<=1.15:raise ValueError('Body dimensions')
    model=real,layer,tier,tuple(sorted(values.items()))
    return (model,wind) if motion else model

def run(args):
    root=args.gm.resolve(); binary=args.bin.resolve()
    if not (root/'cloth/A02.rig').is_file() or not binary.is_file() or not binary.with_name('af_cloth').is_file():
        raise FileNotFoundError('AF body, cloth solver or AF fitting missing')
    appearance=args.appearance.resolve()
    if not appearance.is_file():raise FileNotFoundError(appearance)
    port=args.port
    @functools.lru_cache(maxsize=1)
    def workbench():
        sys.path.insert(0,str(Path(os.environ.get('AF_WORKSHOP',HERE.parent/'Residents'))))
        from af_edit import Room
        return Room(binary,binary.parent/'Residents')
    @functools.lru_cache(maxsize=3)
    def current(full,tier,values,binary_mtime):
        return generated(binary,root,full,dict(values),tier)
    def fetch(key):
        src,layer,tier,values,revision=key
        full=layer=='full'
        return current(full,tier,values,revision)
    @functools.lru_cache(maxsize=2)
    def exercise(values,revision):
        source=current(False,'studio',values,revision)
        return exercise_mesh(source,dict(values))
    @functools.lru_cache(maxsize=4)
    def motion(key,wind,solver_revision):
        report,frames=simulate(root,fetch(key),wind=wind)
        print('NeDO',key[:3],wind,solver_revision,json.dumps(report),flush=True)
        return frames.tobytes()
    class Handler(BaseHTTPRequestHandler):
        def log_message(self,*args):pass
        def reply(self,raw,kind):
            self.send_response(200)
            self.send_header('Content-Type',kind)
            self.send_header('Content-Length',str(len(raw)))
            self.send_header('Cache-Control','no-store')
            self.send_header('X-Content-Type-Options','nosniff')
            self.send_header('Cross-Origin-Resource-Policy','same-origin')
            self.end_headers();self.wfile.write(raw)
        def studio(self,request):
            try:
                self.reply(*request())
            except (ValueError,TypeError,OverflowError,json.JSONDecodeError):
                self.send_error(422)
            except KeyError:self.send_error(404)
            except (BrokenPipeError,ConnectionResetError):pass
            except (subprocess.SubprocessError,OSError):
                self.send_error(503)
        def do_POST(self):
            if urlsplit(self.path).path!='/residents/shape':return self.send_error(404)
            host=self.headers.get('Host','')
            if host.partition(':')[0] not in ('127.0.0.1','localhost') or self.headers.get('Origin','http://'+host)!='http://'+host:
                return self.send_error(403)
            try:size=int(self.headers.get('Content-Length','-1'))
            except ValueError:return self.send_error(400)
            if not 0<size<=16384 or self.headers.get_content_type()!='application/json':return self.send_error(400)
            data=self.rfile.read(size)
            self.studio(lambda:(workbench().request(json.loads(data)),'application/octet-stream'))
        def do_GET(self):
            if self.headers.get('Host','').partition(':')[0] not in ('127.0.0.1','localhost'):
                return self.send_error(403)
            uri=urlsplit(self.path)
            if uri.path=='/residents' or uri.path.startswith('/residents/'):
                return self.studio(lambda:workbench().file(uri.path))
            if uri.path=='/Tissue.wasm':
                return self.reply((binary.parent/'Tissue.wasm').read_bytes(),'application/wasm')
            if uri.path=='/parameters.js':
                return self.reply(('export const parameters='+json.dumps(FIELDS,ensure_ascii=False)+';').encode('utf-8'),'text/javascript; charset=utf-8')
            if uri.path=='/appearance.js':
                return self.reply(appearance.read_bytes(),'text/javascript; charset=utf-8')
            if uri.path in WEB:
                p=HERE/WEB[uri.path]
                kind={'.html':'text/html','.css':'text/css','.js':'text/javascript'}[p.suffix]
                return self.reply(p.read_bytes(),kind+'; charset=utf-8')
            if uri.path=='/identity':return self.reply(b'aincrad-character-room-v1','text/plain')
            if uri.path not in ('/mesh','/motion','/exercise'):return self.send_error(404)
            try:
                if uri.path=='/motion':
                    spec,wind=parameters(uri.query,motion=True)
                else:spec=parameters(uri.query)
                solver=binary.with_name('af_cloth')
                # The generated bind packet depends on the protocol, not the wind.
                key=spec+((binary.stat().st_mtime_ns,solver.name,(root/'cloth/A02.rig').stat().st_mtime_ns),)
                with LOCK:
                    if uri.path=='/exercise':
                        if key[0]!='new' or key[1]!='base' or dict(key[3]).get('hair',0):raise ValueError('Exercise mesh')
                        blob=exercise(key[3],key[4])
                    elif uri.path=='/motion':
                        blob=motion(key,wind,(solver.name,solver.stat().st_mtime_ns))
                    else:blob=fetch(key).packet()
                return self.reply(blob,'application/octet-stream')
            except (ValueError,OverflowError,subprocess.CalledProcessError):self.send_error(422)
            except (ConnectionResetError,BrokenPipeError):pass
    http=ThreadingHTTPServer(('127.0.0.1',port),Handler)
    print(f'Character Room http://127.0.0.1:{http.server_port}/',flush=True)
    try:http.serve_forever()
    except KeyboardInterrupt:pass
    finally:http.server_close()

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--port',type=int,default=46186)
    p.add_argument('--gm',type=Path,required=True)
    p.add_argument('--bin',type=Path,required=True)
    p.add_argument('--appearance',type=Path,default=HERE.parents[3]/'Validation/Atelier/Residents/Clay/ScaleGM/appearance.js')
    run(p.parse_args())
