"""Offline dry route comparison. Both outputs share one timeline. Not a device capture."""
from pathlib import Path
import sys,csv,re,subprocess,json
import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly

root=Path(__file__).resolve().parents[2]
work=Path(sys.argv[1]).resolve()
schedule={'fixed_far':.3,'fixed_near':2.6,'sweep_far':5.,'sweep_near':7.,'injury':9.5,'guard':12.6,'meteor':15.8}
events=list(csv.DictReader((work/'trace.csv').open()))
assert set(schedule)<=set(row['scenario'] for row in events)
sr=48000
def meter(path):
    r=subprocess.run(['ffmpeg','-nostdin','-nostats','-hide_banner','-i',path,'-af',
        'ebur128=peak=true:framelog=verbose','-f','null','-'],stderr=subprocess.PIPE,check=True)
    return [float(re.findall(k+r':\s+(-?\d+\.\d+)',r.stderr.decode())[-1]) for k in ('I','Peak')]
def render(legacy):
    mix=np.zeros(20*sr); rows=[]
    for row in events:
        scene=row['scenario']; key=row['cue']; ident=int(row['id']); gain=float(row['gain'])
        if scene not in schedule or (scene in ('guard','injury') and key=='start'):continue
        t=schedule[scene]+float(row['seconds'])
        prefix='Legacy' if legacy else 'regular'
        name=row[prefix+'_file']
        if name=='-':continue
        pitch=float(row[prefix+'_pitch']);level=float(row[prefix+'_gain'])
        path=root/('Art/LegacySound' if name.startswith('Legacy_') else 'Art/Audio')/(name+'.wav')
        rate,y=wavfile.read(path)
        assert y.ndim==1 and y.dtype==np.int16
        y=y.astype(float)/32768
        if rate!=sr:y=resample_poly(y,sr,rate)
        if pitch!=1:y=np.interp(np.arange(0,len(y),pitch),np.arange(len(y)),y,right=0)
        start=round(t*sr)
        assert start>=0 and start+len(y)<=len(mix)
        mix[start:start+len(y)]+=y*level
        rows.append(dict(path='Legacy' if legacy else 'regular',scene=scene,time_s=round(t,6),
            serial=row['serial'],cue=key,id=ident,file=name,pitch=round(pitch,6),level=round(level,6)))
    return mix,rows

results=[]; routes=[]
for use in (False,True):
    label='Legacy' if use else 'regular'
    y,rows=render(use);routes+=rows
    path=work/(label+'.wav')
    wavfile.write(path,sr,y.astype('f4'))
    loud,tp=meter(path)
    results.append((path,y,loud,tp))
target=min(-23.,min(loud-truepeak-2 for _,_,loud,truepeak in results))
for path,y,loud,tp in results:
    trim=target-loud
    z=y*10**(trim/20.)
    assert abs(z).max()<.99
    wavfile.write(path,sr,np.rint(z*32767).astype('<i2'))
    measured=meter(path)
    print(path.name,'before trim LUFS/dBTP',loud,tp,'trim dB',round(trim,2),'final LUFS/dBTP',measured)
    assert abs(measured[0]-target)<.25 and measured[1]<=-1.7
for event in events:
    if event['scenario']!='audition':continue
    routes.append(dict(path='audition',scene='audition',time_s=event['seconds'],serial=event['serial'],
        cue=event['cue'],id=event['id'],file=event['Legacy_file'],pitch=event['Legacy_pitch'],level=event['Legacy_gain']))
with (work/'试听路由.csv').open('w',encoding='utf-8-sig',newline='') as f:
    w=csv.DictWriter(f,fieldnames=routes[0].keys(),lineterminator='\n')
    w.writeheader();w.writerows(routes)
