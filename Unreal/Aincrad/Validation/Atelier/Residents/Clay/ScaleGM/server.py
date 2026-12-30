"""Read-only local host for the shared first-floor scale inspector."""
from pathlib import Path
from http.server import ThreadingHTTPServer,SimpleHTTPRequestHandler
from urllib.parse import unquote,urlsplit
from urllib.request import urlopen
import sys,os,webbrowser,hashlib,io,re
from enable_portrait import assemble
GAME=Path(__file__).resolve().parents[5]
ROOT=Path(os.environ.get('AINCRAD_SCALE_ROOT',GAME/'ScaleGM')).resolve()
os.environ['AINCRAD_SCALE_ROOT']=str(ROOT)
STUDY=GAME/'Docs/光影课'
WEB={key:value.encode('utf-8') for key,value in assemble(ROOT).items()}
MEDIA={'.html':'text/html; charset=utf-8','.js':'text/javascript; charset=utf-8','.css':'text/css; charset=utf-8'}
DATA=re.compile(r'(?:(?:actors|giants|wildlife|residents)/index\.json|actors/(?:(?:P0[12]|M02)(?:-view)?|M02-rig)\.glb|giants/G0[12](?:-view)?\.glb|wildlife/Boar\.glb|residents/[AK]0[1-4](?:\.face|(?:\.overview)?\.glb))')
KEY='aincrad-scale-'+hashlib.sha256(str(ROOT).encode()+b''.join(WEB.values())).hexdigest()[:10]
HOST='127.0.0.1'
STUDY_FILES={'study/':STUDY/'Study'/'第一层光影课.html'}
for _folder, _prefix, _indices in (('环境试调二','Grade-',(0,1,2,3,4,5,6,14)),('十项开关','pair-',(*range(2,14),*range(16,22))),('干地接触','contact-',(2,3))):
    for _i in _indices:
        _file='Proof/'+_folder+'/'+_prefix+f'{_i:02}.png'
        STUDY_FILES[_file]=STUDY/_file
class Handler(SimpleHTTPRequestHandler):
    def __init__(self,*args,**kw):super().__init__(*args,directory=str(ROOT),**kw)
    def log_message(self,*a):pass
    def end_headers(self):
        self.send_header('Cache-Control','no-store')
        self.send_header('X-Content-Type-Options','nosniff')
        self.send_header('Cross-Origin-Resource-Policy','same-origin')
        super().end_headers()
    def list_directory(self,path):self.send_error(404)
    def do_GET(self):
        if urlsplit(self.path).path=='/cloth/run':
            if self.headers.get('Host','').partition(':')[0] not in (HOST,'localhost'):return self.send_error(403)
            from cloth_api import serve
            return serve(self)
        return super().do_GET()
    def send_head(self):
        path=unquote(urlsplit(self.path).path).lstrip('/')
        if self.headers.get('Host','').partition(':')[0] not in (HOST,'localhost'):self.send_error(403);return None
        if not path:path='index.html'
        if path in ('giants/index.json','actors/index.json') and not (ROOT/path).is_file():
            raw=b'{"version":1,"units":"m","items":[]}'
            self.send_response(200)
            self.send_header('Content-Type','application/json')
            self.send_header('Content-Length',str(len(raw)))
            self.end_headers()
            return io.BytesIO(raw)
        if path in WEB or path=='identity':
            raw=WEB[path] if path in WEB else KEY.encode('ascii')
            self.send_response(200)
            self.send_header('Content-Type', MEDIA.get(Path(path).suffix,'text/plain'))
            self.send_header('Content-Length',str(len(raw)))
            self.end_headers()
            return io.BytesIO(raw)
        if path in STUDY_FILES:
            fixed=STUDY_FILES[path]
            if not fixed.is_file() or fixed.is_symlink():self.send_error(404);return None
            handle=fixed.open('rb')
            self.send_response(200)
            self.send_header('Content-Type','text/html; charset=utf-8' if path=='study/' else 'image/png')
            self.send_header('Content-Length',str(os.fstat(handle.fileno()).st_size))
            self.end_headers()
            return handle
        if DATA.fullmatch(path) and (ROOT/path).resolve()==ROOT/path:
            return super().send_head()
        self.send_error(404);return None
    def guess_type(self,path):
        if path.endswith('.js'):return 'text/javascript'
        if path.endswith('.glb'):return 'model/gltf-binary'
        return super().guess_type(path)
if __name__=='__main__':
    Server=None
    first=int(os.environ.get('AINCRAD_SCALE_PORT','46183'))
    for port in range(first,min(first+20,65536)):
        url='http://%s:%d/'%(HOST,port)
        try:
            with urlopen(url+'identity',timeout=.45) as f:
                if f.read(120).decode()==KEY:break
        except Exception:pass
        try:Server=ThreadingHTTPServer((HOST,port),Handler);break
        except OSError:pass
    else:raise SystemExit('本机可用端口不足')
    print('木鸟领域 · 尺度 GM   '+url,flush=True)
    if '--quiet' not in sys.argv:webbrowser.open(url)
    if Server:
        print('仅本机可见。关闭此终端或按 Control-C 结束预览。',flush=True)
        try:Server.serve_forever()
        except KeyboardInterrupt:pass
        finally:Server.server_close()
