"""Build, audition and film A02 locally without writing to game assets."""
from pathlib import Path
from functools import partial
from http.server import SimpleHTTPRequestHandler,ThreadingHTTPServer
import argparse,threading,shutil,sys,os,subprocess,tempfile,json
HERE=Path(__file__).resolve().parent
af=HERE.parents[1]
game=af.parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--gm',type=Path,default=Path(os.environ.get('AINCRAD_SCALE_ROOT',game/'ScaleGM')))
parser.add_argument('--bank',type=Path,default=Path.home()/'Code/Botanica v4 520+ SFX/Botanica V4/Botanica V4')
parser.add_argument('--output',type=Path,help='New local directory for the shoot, snapshots, stems and report')
args=parser.parse_args()
def run(*cmd,**kw):
    return subprocess.run(list(map(str,cmd)),check=True,**kw)
for name in ('ffmpeg','ffprobe','swiftc','node','make'):
    if not shutil.which(name):parser.error(f'Missing {name}')
if not (args.bank/'Typing __/v1) Enter.wav').is_file():parser.error('Use --bank with the local Botanica V4 main folder')
if not (args.gm/'cloth/A02.rig').is_file():parser.error('Use --gm with the Scale GM directory')
# Keep motion and geometry paired. Reuse the engine build, never the GM solver.
proof=game/'LocalProof'
proof.mkdir(exist_ok=True)
if args.output:
    out=args.output.resolve();out.mkdir(parents=True,exist_ok=False)
else:
    out=Path(tempfile.mkdtemp(dir=proof,prefix='Courier-film.'))
print(out,flush=True)
build=out/'native'
site=out/'stage'
sound=out/'audio'
run('make','-s','-C',af,'-j','5',f'BUILD={build}',build/'af_character',build/'af_cloth')
run(sys.executable,'-B',HERE/'bake.py','--plugin',af,'--out',site,'--gm',args.gm,'--bin',build/'af_character')
audit=run('node','--experimental-default-type=module',HERE/'verify.mjs',site,capture_output=True).stdout
(out/'placement.json').write_bytes(audit)
print(audit.decode().strip(),flush=True)
run(sys.executable,'-B',HERE/'score.py','--out',sound,'--field',game/'Art/Field','--bank',args.bank)
run('swiftc','-O',HERE.parent/'CharacterRoom/Capture.swift','-o',build/'Capture')
titles=[
 (0,'代码与角色'),(2370,'数字生成截面'),(5510,'四肢与头部'),(8970,'靴子、腰带与信袋'),
 (11270,'发束与马尾'),(14780,'展开衣片与调整下摆'),(21280,'光照与材质'),(24530,'金线刺绣'),
 (26230,'眉眼、虹膜与表情'),(30520,'骨骼与权重'),(32310,'行走与奔跑'),(38720,'源码长廊'),(42100,'星空栈桥')]
chapters=';FFMETADATA1\ntitle=信使 · 从代码到角色\nartist=AetherForge\n'
for (a,title),b in zip(titles,[p[0] for p in titles[1:]]+[55000]):
    chapters+=f'[CHAPTER]\nTIMEBASE=1/1000\nSTART={a}\nEND={b}\ntitle={title}\n'
(out/'chapters.meta').write_text(chapters,encoding='utf-8')
class Handler(SimpleHTTPRequestHandler):
    def log_message(self,*args):pass
server=ThreadingHTTPServer(('127.0.0.1',0),partial(Handler,directory=str(site)))
threading.Thread(target=server.serve_forever,daemon=True).start()
video=out/'Courier.mp4'
try:
    url=f'http://127.0.0.1:{server.server_port}/?ss=1.5'
    with (out/'record.log').open('wb') as log,subprocess.Popen([str(build/'Capture'),url,'60'],stdout=subprocess.PIPE,stderr=log,env={**os.environ,'AF_CAPTURE_PNG':'1'}) as cap:
        try:
            run('ffmpeg','-nostdin','-hide_banner','-v','error','-f','image2pipe','-framerate','60','-c:v','png','-i','pipe:0',
               '-i',sound/'track.wav','-f','ffmetadata','-i',out/'chapters.meta',
               '-map','0:v:0','-map','1:a:0','-map_chapters','2','-map_metadata','2',
               '-vf','scale=in_range=pc:out_range=tv:out_color_matrix=bt709,format=yuv420p',
               '-color_range','tv','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709',
               '-c:v','libx264','-preset','fast','-threads','6','-crf','14','-g','120','-af','volume=2dB',
               '-c:a','aac','-b:a','256k','-ar','48000','-movflags','+faststart',video,stdin=cap.stdout)
        except BaseException:
            cap.terminate();raise
        if cap.wait()!=0:raise RuntimeError('Read record.log')
finally:
    server.shutdown();server.server_close()
info=json.loads(run('ffprobe','-v','error','-of','json','-show_streams','-show_chapters',video,capture_output=True).stdout)
v,a=info['streams'][:2]
assert v['width']==1920 and v['height']==1080 and v['nb_frames']=='3300' and v['avg_frame_rate']=='60/1'
assert a['sample_rate']=='48000' and a['channels']==2 and len(info['chapters'])==len(titles)
assert max(abs(float(track['duration'])-55) for track in (v,a))<1/60
(out/'streams.json').write_text(json.dumps(info,ensure_ascii=False,indent=2),encoding='utf-8')
run('ffmpeg','-nostdin','-v','error','-xerror','-i',video,'-f','null','-')
print(video,flush=True)
