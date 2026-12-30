"""Render AF reconstruction as a review movie or straight-alpha edit plates."""
import argparse
from datetime import datetime
from hashlib import sha256
import json
import math
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SRC = ROOT/'Source/Aincrad'
PLUGIN = ROOT/'Plugins/AetherForge'
STUDIO = ROOT/'Validation/Atelier/Forms/Fitting'
CACHE = ROOT/'LocalProof/AF-Reconstruction'
RESIDENTS = ('A01','A02','A03','A04','K01','K02','K03','K04')
SUBJECTS = RESIDENTS+('M01','M02','G01','G02')
STAGES = ('code','form','feature','garment','dye','light','enter','live')


def build():
    units=[STUDIO/'src/ReconstructionFilm.cpp',STUDIO/'src/Colour.mm',SRC/'Spatial/Space.cpp',
           *(SRC/'Play'/f'{n}.cpp' for n in ('Draw','Boar','Wildlife','Water')),SRC/'Tide/TideSim.cpp']
    includes=[SRC,SRC/'Play',STUDIO.parent,STUDIO/'src']
    flags=['-O3','-std=c++17','-ffp-contract=off','-Wall','-Wextra','-Werror',
           '-DAINCRAD_VISIONOS=1','-fobjc-arc','-Wl,-dead_strip',*[f'-I{d}' for d in includes]]
    for name in ('Foundation','Metal','CoreText','CoreGraphics','ImageIO'):
        flags.extend(['-framework',name])
    digest=sha256(subprocess.check_output(['clang++','--version']))
    digest.update(str(flags).encode())
    source=set(units)|{STUDIO/'Woven.metal',ROOT/'Editor/People/Weave.ush'}
    for base in (SRC,STUDIO.parent,PLUGIN/'CoreLib/include'):
        source.update(p for p in base.rglob('*') if p.suffix in ('.h','.inl','.def'))
    for p in sorted(source):
        digest.update(str(p.relative_to(ROOT)).encode()+b'\0'+sha256(p.read_bytes()).digest())
    key=digest.hexdigest()
    output=CACHE/key
    if not (output/'Render').is_file() or not (output/'Woven.metal').is_file():
        CACHE.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(dir=CACHE,prefix='.build-') as folder:
            batch=Path(folder)/'stage'
            batch.mkdir()
            material=(STUDIO/'Woven.metal').read_text(encoding='utf-8')
            shader=(ROOT/'Editor/People/Weave.ush').read_text(encoding='utf-8')
            material,count=re.subn(r'(?m)^.*// AF_WEAVE$',lambda _:shader,material)
            if count!=1:raise RuntimeError('Resident weave shader not found')
            (batch/'Woven.metal').write_text(material,encoding='utf-8')
            subprocess.run(['clang++',*flags,*units,'-o',batch/'Render'],check=True)
            try:batch.rename(output)
            except OSError:
                if not (output/'Render').is_file() or not (output/'Woven.metal').is_file():raise
    return output


def markers(binary,duration,tail,fps,speed):
    data=subprocess.check_output([binary/'Render','--stages'],text=True)
    marks={k:int(math.ceil(float(v)*duration*fps/speed-.5)) for k,v in (line.split() for line in data.splitlines())}
    if tuple(marks)!=STAGES:raise RuntimeError('Unrecognised AF timeline')
    marks['end']=int(math.ceil((duration+tail)*fps/speed-.5))
    return marks


def export(binary,subject,args,kind,folder,first,end):
    alpha=kind!='preview'
    name=subject+{'preview':'-preview.mp4','prores':'-rgba.mov','png':'-frames'}[kind]
    dest=folder/name
    if kind=='png':
        dest.mkdir()
        target=dest/'%06d.png'
    else:target=dest
    raw=[binary/'Render',ROOT/'Art',subject,args.width,args.height,args.fps,args.seconds,first,end,
         'alpha' if alpha else 'studio',args.finish,args.angle,'orbit' if args.orbit else 'fixed',args.samples,args.speed]
    encode=['ffmpeg','-nostdin','-nostats','-loglevel','error','-n','-f','rawvideo','-pixel_format','rgba',
            '-video_size',f'{args.width}x{args.height}','-framerate',str(args.fps),'-i','pipe:0','-an','-threads','5']
    if kind=='png':encode+=['-start_number',str(first),'-c:v','png','-pix_fmt','rgba']
    else:
        encode+=['-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709']
        if kind=='prores':
            encode+=['-vf','scale=out_color_matrix=bt709,format=yuva444p10le','-c:v','prores_ks',
                     '-profile:v','4','-alpha_bits','16','-pix_fmt','yuva444p10le']
        else:
            encode+=['-vf','scale=out_color_matrix=bt709,format=yuv420p','-c:v','libx264','-crf','14',
                     '-preset','fast','-g',str(args.fps),'-movflags','+faststart']
    with subprocess.Popen(list(map(str,raw)),cwd=binary,stdout=subprocess.PIPE) as render:
        try:
            video=subprocess.run([*encode,target],stdin=render.stdout)
        finally:
            render.stdout.close()
        if render.wait() or video.returncode:raise RuntimeError(f'Incomplete {subject} {kind} output')
    if kind=='png':
        if len(list(dest.glob('*.png')))!=end-first:raise RuntimeError('Incomplete PNG sequence')
    else:
        info=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-of','json',dest]))['streams'][0]
        if (int(info['nb_frames'])!=end-first or info['width']!=args.width or info['height']!=args.height or
                (alpha and (not info['pix_fmt'].startswith('yuva444p') or info['profile']!='4444'))):
            raise RuntimeError(f'Invalid stream {dest}')
        subprocess.run(['ffmpeg','-nostdin','-v','error','-xerror','-threads','4','-i',dest,'-f','null','-'],check=True)
    return dict(path=name,format=kind,alpha='straight' if alpha else 'opaque')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cast',nargs='*',default=['A02'],metavar='ID',help=' '.join(SUBJECTS)+' or all')
    parser.add_argument('--format',choices=('both','prores','preview','png'),default='both')
    parser.add_argument('--out',type=Path,help='New, empty batch directory')
    parser.add_argument('--width',type=int,default=1920)
    parser.add_argument('--height',type=int,default=1080)
    parser.add_argument('--samples',type=int,choices=(1,2,3),default=2)
    parser.add_argument('--fps',type=int,choices=(24,25,30,48,50,60),default=30)
    parser.add_argument('--seconds',type=float,default=6.,help='Seconds to live state, before retiming')
    parser.add_argument('--tail',type=float,default=1.6,help='Additional live motion in seconds')
    parser.add_argument('--speed',type=float,default=1.,help='Playback rate, e.g. 0.5 for half speed')
    parser.add_argument('--angle',type=float,default=0.,help='Degrees from front')
    parser.add_argument('--orbit',action='store_true',help='Travel around the actor')
    parser.add_argument('--finish',choices=('run','work'),default='run')
    parser.add_argument('--from-stage',choices=STAGES,default='code')
    parser.add_argument('--through',choices=STAGES,default='live')
    args=parser.parse_args()
    subjects=list(SUBJECTS) if args.cast==['all'] else args.cast
    if len(set(subjects))!=len(subjects) or any(s not in SUBJECTS for s in subjects):
        parser.error('Choose distinct subjects from '+', '.join(SUBJECTS))
    if not all(64<=v<=4096 and v%2==0 for v in (args.width,args.height)):
        parser.error('Width and height must be even integers from 64 through 4096')
    if not (0.<args.seconds and 0.<=args.tail and .1<=args.speed<=3. and math.isfinite(args.angle+args.seconds+args.tail)):
        parser.error('Use a positive duration, a non-negative tail and a finite angle and speed')
    if STAGES.index(args.from_stage)>STAGES.index(args.through):parser.error('Reversed stage range')
    if args.out and args.out.exists():parser.error('Use a new batch directory')
    if set(subjects)&set(RESIDENTS):
        subprocess.run([sys.executable,'-B',PLUGIN/'Tools/Residents/cache.py'],cwd=ROOT,check=True)
    if 'M02' in subjects:
        subprocess.run([sys.executable,'-B',PLUGIN/'Tools/Creatures/game.py'],cwd=ROOT,check=True)
    if set(subjects)&{'G01','G02'}:
        subprocess.run([sys.executable,'-B',ROOT/'Editor/derived_assets.py','giants'],cwd=ROOT,check=True)
    binary=build()
    times=markers(binary,args.seconds,args.tail,args.fps,args.speed)
    first=times[args.from_stage];end=times[list(times)[STAGES.index(args.through)+1]]
    if end<=first:parser.error('Choose a range containing at least one frame')
    out=args.out.resolve() if args.out else ROOT/'LocalProof/AF14/重建入场'/datetime.now().strftime('%Y%m%d-%H%M%S-%f')
    out.mkdir(exist_ok=False,parents=True)
    data=dict(version=1,fps=args.fps,width=args.width,height=args.height,stageFrames=times,
              sourceFirst=first,endExclusive=end,frames=end-first,speed=args.speed,seconds=args.seconds,
              tail=args.tail,angle=args.angle,orbit=args.orbit,finish=args.finish,renderer=binary.name,clips={})
    for subject in subjects:
        files=[]
        for kind in (('preview','prores') if args.format=='both' else (args.format,)):
            files.append(export(binary,subject,args,kind,out,first,end))
        data['clips'][subject]=files
        (out/'timeline.json').write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    print(out)

if __name__=='__main__':
    main()
