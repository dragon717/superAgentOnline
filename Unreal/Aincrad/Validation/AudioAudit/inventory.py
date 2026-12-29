"""Read-only audio census. Launch from Unreal/Aincrad; all outputs under a new local directory."""
import csv, hashlib, json, math, re, subprocess, sys
from collections import Counter
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import numpy as np

root = Path(__file__).resolve().parents[2]
bank = Path.home()/'Code/Botanica v4 520+ SFX/Botanica V4'
out = Path(sys.argv[1]).resolve()
out.mkdir(exist_ok=True, parents=True)
if len(sys.argv)>2:
    bank = Path(sys.argv[2]).expanduser().resolve()
used={v[1] for v in json.loads((root/'Design/Audio/Combat/botanica.json').read_text()).values()}
field = {i['name']:i for i in json.loads((root/'Art/Field/sources.json').read_text())['tracks']}
def hashfile(f):
    with f.open('rb') as stream:
        return hashlib.file_digest(stream,'sha256').hexdigest()

def save(name,rows):
    with (out/name).open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys(),lineterminator='\n')
        w.writeheader()
        w.writerows(rows)

def measure(job):
    base,f = job
    rel=f.relative_to(base)
    s=json.loads(subprocess.check_output(['ffprobe','-v','error','-select_streams','a:0',
        '-show_entries','stream=codec_name,sample_rate,channels','-of','json',f]))['streams'][0]
    rate,ch=int(s['sample_rate']),s['channels']
    proc=subprocess.run(['ffmpeg','-nostdin','-nostats','-hide_banner','-xerror','-threads','1',
        '-i',f,'-map','0:a:0','-filter_threads','1','-af','ebur128=peak=true:framelog=verbose',
        '-f','f32le','-'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,check=True)
    log=proc.stderr.decode('utf8',errors='replace')
    a=np.frombuffer(proc.stdout,dtype='<f4').reshape(-1,ch)
    if not len(a) or not np.isfinite(a).all():raise ValueError(str(f))
    duration=len(a)/rate
    def db(p):return round(20*math.log10(max(1.e-10,p)),2)
    def summary(name):
        m=re.findall(r'\b'+name+r':\s+(-?\d+\.\d+|-inf)\s',log)
        return float(m[-1]) if m and m[-1]!='-inf' else None
    lufs, tp=summary('I'),summary('Peak')
    peak=float(np.max(np.abs(a)))
    above=np.abs(a)>max(.0001,peak*.01)
    onset=round(np.argmax(above)//ch*1000/rate,2) if above.any() else ''
    mono=''
    if ch==2:
        energy=np.mean(a*a,dtype='f8')
        if energy>0:mono=db(math.sqrt(np.mean(np.square((a[:,0]+a[:,1])*.5),dtype='f8')/energy))
    sha=hashfile(f)
    if base==bank:
        group='主库' if rel.parts[0]=='Botanica V4' else '加赠'
        source='B4'; role='已用于战斗拟音' if sha in used else '候选，未绑定'
    elif base==root:
        group=rel.parts[1]
        source={'Field':'CC0','Audio':'UE-FX','LegacySound':'G-LEG','Score':'UE-FILM'}[group]
        role={'Field':'原始外采','Audio':'核对路由表','LegacySound':'visionOS 优先候选','Score':'离线配乐或环境'}[group]
        if group=='Audio' and f.stem.startswith(('guard_iron_','armor_thump_','blade_bind_','strike_body_','boar_','gear_tap','grip_draw')):
            source='FOLEY'; role='战斗拟音，见 Design/Audio/Combat'
        if group=='Field' and field[f.name]['sha256']!=sha: raise ValueError(str(f))
    else:
        group='Reference';source='G-REF';role='90 秒分轨对照'
    return dict(编号=source+'-'+sha[:12],库=group,分类=rel.parts[1],相对路径=rel.as_posix(),
        来源码=source,用途=role,字节=f.stat().st_size,SHA256=sha,编码=s['codec_name'],Hz=rate,
        声道=ch,每通道解码帧=len(a),秒=round(duration,6),采样峰dBFS=db(peak),真峰dBTP=tp,
        积分LUFS=lufs if duration>=.4 and lufs is not None and lufs>-70 else '',
        降混能量差dB=mono,起音ms=onset)

def files(base,child):
    return [(base,p) for p in sorted((base/child).rglob('*')) if p.suffix.lower() in
            {'.wav','.ogg','.mp3','.flac','.aif','.aiff','.opus','.m4a','.aac'}]
with ThreadPoolExecutor(max_workers=2) as pool:
    for name,jobs in [('工程声音.csv',files(root,'Art')+files(root/'Design','Audio/Reference')),
                      ('Botanica.csv',files(bank,'.'))]:
        assert jobs, name
        rows=list(pool.map(measure,jobs))
        counts=Counter(r['SHA256'] for r in rows)
        for r in rows:r['同表同内容数']=counts[r['SHA256']]
        save(name,rows)
        print(name,len(rows),len(counts),'unique',flush=True)
        for k in ['库','编码','Hz','声道']:
            print(k,Counter(r[k] for r in rows),flush=True)
