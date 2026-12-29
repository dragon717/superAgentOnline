"""Local original score and edit. No sound is sampled from the reference film."""
import argparse,json,subprocess
from pathlib import Path
import numpy as np
from scipy import signal
from scipy.io import wavfile

opts=argparse.ArgumentParser()
opts.add_argument('--out',type=Path,required=True)
opts.add_argument('--field',type=Path,required=True)
opts.add_argument('--bank',type=Path,default=Path.home()/'Code/Botanica v4 520+ SFX/Botanica V4/Botanica V4')
cfg=opts.parse_args()
cfg.out.mkdir(exist_ok=True,parents=True)
sr=48000
sec=55
rng=np.random.default_rng(1156)
frames=sr*sec
synth,beats,fx,steps=[np.zeros((frames,2),dtype='f') for k in range(4)]
pi=2*np.pi
def clock(t):return np.arange(round(t*sr),dtype='f')/sr
def hz(n):return 440*2**((n-69)/12.)
def noise(t):return rng.normal(size=len(t)).astype('f')
def eq(x,f,kind='lowpass',order=2):
    return signal.sosfilt(signal.butter(order,f,btype=kind,fs=sr,output='sos'),x,axis=0).astype('f')
def put(bus,at,x,v,pan=0):
    k=round(at*sr)
    if x.ndim==1:x=x[:,None]
    vv=np.sqrt([1-pan,1+pan])
    end=min(frames,k+len(x))
    if end>k:bus[k:end]+=x[:end-k]*vv*v
def bell(at,n,v=.09,pan=0,length=1.15,bright=1):
    t=clock(length);w=pi*hz(n)*t
    u=np.sin(w+.41*np.exp(-24*t)*np.sin(w*1.996))
    for k,vol,tau in [(2.003,.29,.55),(3.991,.137,.29),(6.046,.041,.152)]:
        u+=bright*vol*np.sin(k*w)*np.exp(-t/(length*tau*.51))
    u*=(1-np.exp(-t*442.))*np.exp(-t*5.26/length)
    u*=np.minimum(1,(length-t)*69)
    put(synth,at,u,v,pan)
def string(at,n,dur,v,pan,lead=False):
    t=clock(dur+.49);a=pi*(hz(n)*t+.019*np.sin(2*np.pi*(5.01+rng.random()*.33)*t)+.12*rng.random())
    sh=np.zeros_like(t)
    for r in [-.0041,0,.0031]:
        b=a*(1+r)+rng.random()*.4
        for k,level in enumerate([1,.48,.29,.17,.157,.087,.076,.05,.041] if lead else [1,.42,.22,.125,.067,.048],1):
            sh+=np.sin(k*b)*level/3
    env=(1.-np.exp(-t*(19 if lead else 5.7)))*np.exp(-max(0.,.14)*t)*np.exp(-np.maximum(0,t-dur)*8)
    env*=np.clip((dur+.49-t)*10,0,1)
    put(synth,at,sh*env,v,pan)
def low(at,n,length,v=.124):
    t=clock(length);a=pi*hz(n)*t
    u=(np.sin(a)+.32*np.sin(a*2)+.14*np.sin(a*3)+.064*np.sin(a*4))
    x=np.tanh(u*(1.1+.8*np.exp(-17*t)))*(1.-np.exp(-248*t))*np.minimum(1,(length-t)*11)*np.exp(-1.36*t)
    put(synth,at,x,v)
def kick(at,v=1):
    t=clock(.404)
    b=pi*(51*t+93*(1-np.exp(-31*t))/31)
    x=np.sin(b)*(1.-np.exp(-1360*t))*np.exp(-13.8*t)
    put(beats,at,.318*x+.069*noise(t)*np.exp(-261*t),v)
def snare(at,v):
    t=clock(.31)
    metal=noise(t);a=pi*(190*t+1.84*(1-np.exp(-34*t)))
    body=.67*np.sin(a)*np.exp(-29*t)+.64*np.sin(1.39*a)*np.exp(-39*t)
    clap=eq(metal,[800,13000],'bandpass')*np.exp(-18*t)*(.9+.61*np.sin(2*np.pi*57*t)*np.exp(-62*t))
    put(beats,at,.145*body+.115*clap,v)
def hat(at,v,open_=False):
    t=clock(.24 if open_ else .105)
    x=eq(noise(t),8460,'highpass',3)*np.exp(-(20 if open_ else 64)*t)
    put(beats,at,x,.054*v,rng.uniform(-.45,.45))
def rise(at,dur,v):
    t=clock(dur)
    u=eq(noise(t),[1600,5900],'bandpass',2)*np.clip(t/dur,0,1)**2
    put(fx,at,u,v)
    put(fx,at+.018,np.roll(u,681),v*.31,.7)

# A four-chord theme. The upper voice returns above a different bass at the bridge.
score=[
 (35,[54,57,61,62,66,69,73]),(31,[55,59,62,66,69,71,74]),
 (38,[54,57,62,64,69,74,76]),(33,[52,57,61,64,69,71,73]),
 (35,[54,57,61,62,66,69,73]),(31,[55,59,62,66,69,71,74]),
 (38,[54,57,62,64,69,74,76]),(33,[52,57,61,64,69,71,73]),
 (31,[55,59,62,66,69,71,74]),(33,[57,61,64,69,71,73,76]),
 (35,[54,57,62,66,69,73,74]),(37,[52,57,61,64,69,71,73]),
 (31,[55,59,62,66,69,71,74]),(33,[57,61,64,69,71,73,76]),
 (35,[54,57,62,66,69,73,74]),(38,[54,57,62,64,69,74,76]),
 (31,[55,59,62,66,69,71,74]),(33,[57,61,64,69,71,73,76]),
 (35,[54,57,61,62,66,69,73])]
motif=[2,3,0,1,3,5,4,3,2,0,1,4,5,3,1,0]
for b,(root,tones) in enumerate(score):
    start=1.+2*b
    for k in range(16):
        if b<4 and k in (3,7,12,15):continue
        idx=motif[(k+8*(b%2))%16]
        at=start+k*.125+rng.uniform(-.003,.003)
        bell(at,tones[idx]+(12 if b<4 else 0),(.066 if b<4 else .042)*([1.,.56,.71,.59][k%4]),.52*np.sin(.8*k+.23*b),.82 if b<9 else 1.14)
    if b>=2:
        for j,n in enumerate(tones[:5]):
            string(start+j*.016,n,1.881,.030 if b<4 else .046,(-.8+j*.4))
    if b>=4:
        for delay,pitch,length,fac in [(0,0,.573,1),(.741,12,.172,.66),(1,0,.34,.89),(1.504,7,.207,.70),(1.75,12,.188,.55)]:
            low(start+delay,root+pitch,length,fac*.158)
        for beat in ([0,.757,1.524] if b<11 else [0,.75,1,1.746]):
            kick(start+beat,.88 if beat==0 else .58)
        for beat in [.5,1.5]:snare(start+beat,.864 if b>=9 else .65)
        for j in range(8):
            hat(start+j*.25,.41 if j%2==0 else .673,j==7 and b%2)
            if b>15:hat(start+j*.25+.126,.31)
    if b in (7,11,15,18):
        for i in range(4):snare(start+1.629+.0875*i,.28+.167*i)
    if b in (8,9,10,12,13,14,15,16,17,18):
        for dt,k,ln in [(0,5,.47),(.5,4,.22),(.75,3,.639),(1.5,2,.27),(1.75,3,.245)]:
            string(start+dt,tones[(k+int(b in (9,13,17)))%7]+12,ln,.032,.13,True)
            bell(start+dt,tones[k]+12,.039,-.26,.986,.67)
# Space opens after the stopped bar. Let the room ring, then leave the last heels alone.
for j,n in enumerate((61,66,69,73,78)):bell(39.03+.026*j,n,.043,.32-.14*j,2.55)
for j,n in enumerate([50,54,59,62,66,69,73]):string(40.94+j*.086,n,.95,.023,-.76+j*.226)
for b,ind in enumerate([1,3,0,2,2]):
    root,tones=score[ind];start=42.35+2*b
    gain=.89 if b<4 else .54
    for j,n in enumerate(tones[:5]):
        string(start+.013*j,n,1.823 if b<4 else 1.,gain*.069,-.78+j*.37)
        string(start+.012*j,n+12,1.634 if b<4 else .736,gain*.036,.75-j*.3)
    low(start,root,1.21,.185*gain);kick(start,.934*gain)
    if b<4:
        low(start+1.25,root+7,.645,.132)
        kick(start+.751,.45);kick(start+1.5,.61)
        for dt in [.5,1.5]:snare(start+dt,.63)
        for j in range(8):
            bell(start+.25*j,tones[[1,3,4,6,5,4,2,3][j]]+12,.049,.55*np.sin(.96*j),1.671)
            hat(start+.25*j,.47)
            if j%2:hat(start+.25*j+.127,.32)
    for j in range(1 if b==4 else 3):
        n=[[78,81,83],[85,83,81],[78,74,73],[74,76,78],[74]][b][j]
        at=start+[0,.75,1.5][j]
        string(at,n,[.65,.61,.486][j],.065*gain,.04,True)
        bell(at,n,.056*gain,-.22,1.82)
for at in [8.15,16.23,25.54,29.53,38.008,41.04]:
    rise(at,.849 if at!=41.04 else 1.267,.048)


sources=[]
def cue(file,start,gain,pan=0,pitch=1.,dur=10,offset=0,target=fx):
    full=cfg.bank/file if not isinstance(file,Path) else file
    data=subprocess.check_output(['ffmpeg','-nostdin','-v','error','-i',str(full),'-f','f32le','-ar',str(int(sr/pitch)),'-ac','2','-'])
    x=np.frombuffer(data,dtype='<f4').reshape(-1,2).copy()
    x/=max(.0001,abs(x).max())
    x=x[np.flatnonzero(abs(x).max(axis=1)>.015)[0]+int(sr*offset):][:int(sr*dur)]
    x=eq(x,61,'highpass')
    t=np.arange(len(x))/sr;x*=(np.minimum(1,t*480)*np.minimum(1,(len(x)/sr-t)*11.))[:,None]
    put(target,start,x,gain,pan)
    sources.append({'sample':full.name,'at':round(start,5),'pitch':pitch,'gain':gain,'length':round(float(len(x)/sr),3)})
def typeAt(n,duration=.63,speed=1):
    cue('Typing __/v1) Typing (short).wav',n,.115,-.427,speed,duration)
cue('Transition _/Botanical/Botanical Whoosh (4).wav',.0,.181,.16,1.27,2.16)
cue('Glitch & Flicker _/Scan, Flicker, Text (5).wav',.218,.095,.24,.864)
for i,start in enumerate([.61,1.33,2.393,3.293,4.076,5.561,6.601,7.63,9.02,11.227,12.706,13.749,14.87,21.45,22.36,24.568,26.30,27.51,30.77,31.46,32.45,33.14,39.17,39.83]):
    typeAt(start,.641 if i%3 else .462,1.+.12*np.sin(i*2.1))
for n in [1.963,5.23,8.816,11.127,15.489,17.873,20.734,27.262,29.004,32.029]:
    cue('Typing __/v1) Enter.wav',n,.087,-.36,1.2)
for n in [2.701,5.384,6.377,7.666,9.261,13.148,19.065,26.424,31.07,37.4]:
    cue('Transform __/Sliding Count.wav',n,.065,.197,1.24,1.)
for n in [3.28,11.32,14.652,20.861,27.127,30.702,38.506]:
    cue('Transform __/Free Spiral.wav',n,.063,.19,1.61,1.531)
for n in [5.044,9.663,15.637,21.083,24.606,32.10]:
    cue('Granular __/Granular, Transform, Move, Splash (33).wav',n,.075,.146,1.25)
cue('Transform __/Shimmer, Sparkle, Glimmer.wav',11.34,.104,.21,1.17,3.92)
cue('Transform __/Formation.wav',15.51,.111,.136,1.21,1.647)
for n in [16.994,17.847,18.84,19.713]:
    cue('Transform __/Spin, Rotation, Flip (2).wav',n,.066,-.26,1.033)
cue('Transition _/Botanical/Botanical Whoosh (5).wav',21.53,.092,.284,1.53)
cue('Transform __/Shimmer, Sparkle, Glimmer.wav',26.77,.079,.273,1.308,2.991)
cue('Glitch & Flicker _/Glitch, Flicker, Text  (1).wav',31.166,.072,.102,1.392)
cue('Transform __/Speed Transform.wav',34.384,.048,.27,1.046)
cue('Transform __/Formation.wav',38.72,.19,.032,.865,2.26)
cue('Transition _/Botanical/Botanical Whoosh (3).wav',40.141,.168,.0,1.173,4.93)
cue('Transform __/Free Spiral.wav',41.284,.109,-.33,1.08,2.41)
cue('Transform __/Formation.wav',42.37,.168,.139,.923,2.49)
cue('Transition _/Botanical/Botanical Whoosh (2).wav',47.233,.061,.02,1.18,3.48)
hits=json.loads(subprocess.check_output(['node','--experimental-default-type=module',str(Path(__file__).with_name('steps.mjs'))]))
for i,q in enumerate(hits):
    at=q['at'];v=.118 if not q['world'] else (.152 if at<51.8 else .266)
    pan=(q['side']-.5)*.238
    cue(cfg.field/f'footstep_concrete_{i%5:03}.ogg',at,v,pan,.88+.034*(i%4),.52,target=steps)
    # Soft leather sole, with a short rear reflection from the metal deck.
    b=clock(.156);kick2=np.sin(pi*(69*b+.72*(1.-np.exp(-90*b))))*np.exp(-34*b)*(1-np.exp(-899*b))
    put(steps,at+.003,kick2,.43*v,pan)
    if at>42.2:
        vfx=eq(noise(b),[422,3220],'bandpass')*np.exp(-43*b)
        put(steps,at+.037,vfx,.201*v,pan-.102)
        put(steps,at+.084,kick2,v*.086,-pan)
def diffuse(x,gain,decay):
    impulses=clock(decay)
    for ch in [0,1]:
        noiseTail=noise(impulses)*np.exp(-impulses*6.7/decay)*np.clip((impulses-.019)*62,0,1)
        ir=eq(noiseTail,7810)
        ir/=np.sqrt((ir*ir).sum())
        x[:,ch]+=gain*signal.oaconvolve(x[:,ch],ir)[:frames]
music=synth.copy()
for j in range(1,4):
    d=int(sr*.376*j);music[d:]+=eq(synth[:-d,::-1],4180)*(.206**j)
diffuse(music,.241,1.71);diffuse(steps,.193,1.06);diffuse(fx,.132,.977)
t=clock(sec)
music*=np.clip((52.779-t)*1.37,0,1)[:,None]
beats*=np.clip((52.43-t)*1.66,0,1)[:,None]
# The end stays open for five separate footfalls.
for bus,name in [(music,'score'),(beats,'percussion'),(fx,'events'),(steps,'shoes')]:
    print(name,round(float(abs(bus).max()),4),round(float(np.sqrt(np.mean(bus**2))),4))
    wavfile.write(cfg.out/(name+'.wav'),sr,bus.astype('f'))
mix=eq(music*1.04+beats+fx*1.028+steps,33,'highpass')
mix=np.tanh(mix*1.34)*.937
mix*=np.clip((sec-t)*7.,0.,1.)[:,None]
wavfile.write(cfg.out/'track.wav',sr,np.round(mix*32766).astype('<i2'))
(cfg.out/'events.json').write_text(json.dumps(sources,ensure_ascii=False,indent=2))
