"""Record AF against the immutable design sheets served by the local editor."""
from pathlib import Path
import os,subprocess,tempfile,shutil,argparse
from runtime import AF,CODES,NAMES
def run(*a,**kw):return subprocess.run(list(map(str,a)),check=True,**kw)
def capture(out,keys,port):
    out.mkdir(exist_ok=False)
    exe=out/'Capture'
    run('swiftc','-O',AF/'Tools/CharacterRoom/Capture.swift','-o',exe)
    chapters=';FFMETADATA1\ntitle=八位居民 · AF 与原画\nartist=AetherForge\n'
    for j,key in enumerate(keys):
        url=f'http://127.0.0.1:{port}/residents/?id={key}&film=face&ss=1.34'
        file=out/f'{key}.mp4'
        with subprocess.Popen(['ffmpeg','-nostdin','-loglevel','error','-n','-f','image2pipe','-framerate','60','-c:v','png','-i','pipe:0',
            '-vf','scale=in_range=pc:out_range=tv:out_color_matrix=bt709,format=yuv420p','-color_range','tv','-colorspace','bt709',
            '-color_primaries','bt709','-color_trc','bt709','-c:v','libx264','-threads','4','-crf','14','-preset','fast','-g','120',
            '-an','-movflags','+faststart',str(file)],stdin=subprocess.PIPE) as encoder:
            # Bound the lifetime of each WebKit canvas. Retry just the
            # affected time span, never duplicate a missing frame.
            for first in range(0,720,72):
                interval=[f'{i/60:.12f}' for i in range(first,first+72)]
                with tempfile.TemporaryFile(dir=out) as images:
                    for attempt in range(3):
                        images.seek(0);images.truncate()
                        result=subprocess.run([str(exe),url,'60',*interval],stdout=images,
                                              env={**os.environ,'AF_CAPTURE_PNG':'1'})
                        if result.returncode==0:break
                    else:raise RuntimeError(f'Capture failed {key} at frame {first}')
                    images.seek(0)
                    shutil.copyfileobj(images,encoder.stdin,1024**2)
        if encoder.returncode:raise RuntimeError('Encoding failed '+key)
        frames=run('ffprobe','-v','error','-select_streams','v:0','-show_entries','stream=nb_frames','-of','csv=p=0',file,capture_output=True).stdout
        if int(frames)!=720:raise ValueError('Incomplete '+key)
        chapters+=f'[CHAPTER]\nTIMEBASE=1/1000\nSTART={12000*j}\nEND={12000*(j+1)}\ntitle={key}  {NAMES[CODES.index(key)]}\n'
    (out/'film.txt').write_text(''.join("file '%s.mp4'\n"%k for k in keys))
    (out/'chapters.meta').write_text(chapters,encoding='utf-8')
    movie=out/'Residents.mp4'
    run('ffmpeg','-v','error','-nostdin','-n','-f','concat','-safe','1','-i',out/'film.txt','-f','ffmetadata','-i',out/'chapters.meta',
        '-map','0:v:0','-map_metadata','1','-map_chapters','1','-c:v','copy','-an','-movflags','+faststart',movie)
    run('ffmpeg','-v','error','-nostdin','-xerror','-i',movie,'-f','null','-')
    print(movie)
if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('--id',choices=CODES,action='append')
    cli.add_argument('--port',type=int,default=46186)
    args=cli.parse_args()
    capture(args.out.resolve(),args.id or CODES,args.port)
