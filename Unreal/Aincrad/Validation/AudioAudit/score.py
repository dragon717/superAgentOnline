"""Inspect three frozen reference streams. No production score is generated or changed."""
from pathlib import Path
import sys, subprocess, re, hashlib, csv, json
import numpy as np
from scipy.io import wavfile

root=Path(__file__).resolve().parents[2]
reference=root/'Design/Audio/Reference'
manifest=json.loads((reference/'sources.json').read_text())
BEATS=manifest['beats']
p=Path(sys.argv[1]).resolve()
sr=48000
def save(name,rows):
    with (p/name).open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys(),lineterminator='\n')
        w.writeheader();w.writerows(rows)
def db(power):return round(10*np.log10(max(float(power),1.e-14)),3)
def energy(y):return float(np.mean(y*y,dtype=np.float64))
def meter(y):
    proc=subprocess.run(['ffmpeg','-nostdin','-nostats','-hide_banner','-f','f32le','-ar','48000',
        '-ac','2','-i','-','-af','ebur128=peak=true:framelog=verbose','-f','null','-'],
        input=y.astype('<f4',copy=False).tobytes(),stderr=subprocess.PIPE,check=True)
    return [float(re.findall(k+r':\s+(-?\d+\.\d+)',proc.stderr.decode())[-1]) for k in ('I','Peak')]
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
names=['hymn','stride','summit']
stems=[];info=[]
for name in names:
    source=reference/(name+'.mp3')
    record=manifest['stems'][name]
    assert digest(source)==record['mp3']
    raw=subprocess.check_output(['ffmpeg','-v','error','-i',source,'-f','f32le','-'])
    y=np.frombuffer(raw,'<f4').reshape(-1,2)
    assert len(y)==sr*90
    stems.append(y)
    info.append(dict(声部=name,资源SHA256=record['source'],载荷SHA256=digest(source),PCM帧=len(y),秒=len(y)/sr,
                     首尾最大跨样本差=float(np.max(abs(y[0]-y[-1])))))
save('旧配乐来源.csv',info)
combos=[];seams=[]
for mask in range(1,8):
    idx=[j for j in range(3) if mask & (1<<j)]
    x=sum(stems[j] for j in idx)
    loud,tp=meter(x)
    power=energy(x)
    combos.append(dict(组合='+'.join(names[j] for j in idx),积分LUFS=loud,真峰dBTP=tp,
        降混差dB=db(energy(x.mean(axis=1))/power),叠加能量相对各轨能量和dB=db(power/sum(energy(stems[j]) for j in idx)),
        跨缝最大样差=float(np.max(abs(x[-1]-x[0]))),尾100ms均方dBFS=db(energy(x[-4800:])),首100ms均方dBFS=db(energy(x[:4800]))))
    seams.append(np.vstack([x[-2*sr:],x[:2*sr]]))
save('旧配乐组合.csv',combos)
wavfile.write(p/'score-seams.wav',sr,(np.concatenate(seams)*.5).astype('f4'))
def ewin(y,t,d=.10):return energy(y[round(t*sr):round((t+d)*sr)])
grid=[]
for j,(a,b) in enumerate(zip(BEATS,BEATS[1:])):
    row=dict(小节=j+1,起点秒=a,终点秒=b,起点帧=round(a*sr),四拍网格BPM=round(240/(b-a),4))
    for name,y in zip(names,stems):
        pre=ewin(y,a-.1) if a else ewin(y,89.9)
        row[name+'_后100ms减前100ms_dB']=round(db(ewin(y,a))-db(pre),2)
    grid.append(row)
save('旧配乐节拍对照.csv',grid)
print(combos)
print('73.5s',grid[26])
