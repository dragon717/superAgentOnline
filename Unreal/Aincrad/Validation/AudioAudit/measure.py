"""Write observations, never silently bless a new capture as a passing baseline."""
import csv,hashlib,re,sys,subprocess
from pathlib import Path
import numpy as np
from scipy.io import wavfile
p=Path(sys.argv[1]).resolve()
observed=p/'RouteProbe/Saved/BouncedWavFiles/Observed.wav'
sr,pcm=wavfile.read(observed)
assert sr==48000 and pcm.shape==(2048*1600,2) and pcm.dtype==np.int16
log=(p/'mixer.log').read_text()
assert 'render mode: Deterministic' in log and 'PROBE offline shots=' in log
assert 'LogExit: Exiting' in log and 'PROBE stop' in log and 'Critical error:' not in log
print('UE capture sha256',hashlib.sha256(observed.read_bytes()).hexdigest())
def write(name,rows):
    with (p/name).open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys(),lineterminator='\n')
        w.writeheader();w.writerows(rows)
def db(x):return float('-inf') if x==0 else round(20*np.log10(x),3)
def meter(f):
    s=subprocess.run(['ffmpeg','-nostdin','-hide_banner','-nostats','-i',f,'-af',
        'ebur128=peak=true:framelog=verbose','-f','null','-'],stderr=subprocess.PIPE,check=True).stderr.decode()
    return [float(re.findall(k+r':\s+(-?\d+\.\d+)',s)[-1]) for k in ('I','Peak')]
for start,end,label in [(0,20,'常规'),(20,40,'Legacy'),(0,40,'战斗对照'),(40,56,'空间对照'),(56,68,'打击试听')]:
    f=p/('UE-'+label+'.wav')
    wavfile.write(f,sr,pcm[start*sr:end*sr])
    print(f.name,'LUFS dBTP',meter(f))
rows=[]
for i in range(8):
    t=40+i*2
    x=pcm[t*sr:(t+2)*sr].astype(float)/32768
    rms=np.sqrt((x*x).mean(axis=0));pk=abs(x).max(axis=0)
    assert pk.max()>.0001
    rows.append(dict(起点秒=t,衰减='资产自带' if i<4 else '显式线性',方向='左' if i%2==0 else '右',
        米=1 if i%4<2 else 12,L均方根dBFS=db(rms[0]),R均方根dBFS=db(rms[1]),
        左峰值dBFS=db(pk[0]),右峰值dBFS=db(pk[1]),左右最大样差=float(abs(x[:,0]-x[:,1]).max())))
write('UE空间测量.csv',rows)
old=rows[:4];ctrl=rows[4:]
assert all(r['左右最大样差']>0 for r in old)
assert old[0]['左峰值dBFS']>old[1]['左峰值dBFS'] and old[1]['右峰值dBFS']>old[0]['右峰值dBFS']
assert old[0]['左峰值dBFS']-old[2]['左峰值dBFS']>3 and old[1]['右峰值dBFS']-old[3]['右峰值dBFS']>3
assert ctrl[0]['L均方根dBFS']!=float('-inf') and ctrl[0]['R均方根dBFS']==float('-inf')
assert ctrl[1]['L均方根dBFS']==float('-inf') and ctrl[1]['R均方根dBFS']!=float('-inf')
assert abs(ctrl[0]['L均方根dBFS']-ctrl[2]['L均方根dBFS']-11.48)<.25
assert abs(ctrl[1]['R均方根dBFS']-ctrl[3]['R均方根dBFS']-11.48)<.25
counts=[dict(离线帧=int(t),秒=round(int(t)/30,6),活跃源=int(n))
        for t,n in re.findall(r'PROBE frame=(-?\d+) active_sources=(\d+)',log)]
write('UE活跃源变化.csv',counts)
print('Active source maximum',max(x['活跃源'] for x in counts))
print('logged errors',sum('Error:' in line for line in log.splitlines()))

with (p/'RouteProbe/shots.csv').open() as f:
    shots=list(csv.reader(f))
routes=list(csv.DictReader((p/'试听路由.csv').open(encoding='utf-8-sig')))
assert len(shots)==len(routes)==63
calls=re.findall(r'PROBE issued index=(\d+) frame=(\d+) wave=(\w+) ui=(\d+)',log)
assert len(calls)==len(shots)
submitted=[]
for shot,route in zip(shots,routes):
    idx,frame,wave,ui=calls[len(submitted)]
    assert int(idx)==len(submitted) and frame==shot[0] and shot[1]==wave==route['file'] and shot[7]==ui
    submitted.append(dict(路径=route['path'],测试=route['scene'],序号=route['serial'],事件=route['cue'],
        波形=shot[1],模拟编排秒=route['time_s'],UE排定帧=int(shot[0]),UE提交帧=int(frame),UE提交秒=round(int(frame)/30,6),
        北cm=shot[2],东cm=shot[3],相对耳高cm=shot[4],增益=shot[5],音高=shot[6],二维=shot[7]))
for a,b in zip(submitted[:22],submitted[22:44]):
    assert a['事件']==b['事件'] and b['UE提交帧']-a['UE提交帧']==600
for key in ['fixed_far','fixed_near']:
    onset=[x['UE提交帧'] for x in submitted if x['测试']==key and x['路径']=='regular']
    assert len(onset)==(1 if key=='fixed_far' else 2)
    if len(onset)==2:assert onset[1]-onset[0]==5
for cue in ('block','hit','hurt'):
    files=[r['波形'] for r in submitted if r['测试']=='audition' and r['事件']==cue]
    assert len(set(files))==3 and all(a!=b for a,b in zip(files,files[1:]))
write('UE提交帧.csv',submitted)
