"""Rebuild the nine 32 kHz spatial cues retained by the UE sound bank.

Run with a fresh output directory. Each cue is checked against its source digest.
"""
import hashlib, json
from pathlib import Path
import sys, zlib, wave
import numpy as np
from scipy import signal

OUT = Path(sys.argv[1])
expected = json.loads((Path(__file__).parent/'Reference/sources.json').read_text())['legacy']
OUT.mkdir(exist_ok=True, parents=True)
RATE = 32000
TAU = 2*np.pi
def time(duration):
    return np.arange(round(duration*RATE))/RATE

def noise(t, lo, hi):
    bp=signal.butter(2, (lo, hi), 'bandpass', fs=RATE, output='sos')
    x=signal.sosfilt(bp,rng.standard_normal(len(t)))
    return x/x.std()

def sine(hz, t):
    if np.isscalar(hz): return np.sin(TAU*t*hz)
    return np.sin(TAU/RATE*np.cumsum(hz))

def bump(t, a, peak, end):
    return np.sin(.5*np.pi*np.clip((t-a)/(peak-a),0,1))**2*np.cos(.5*np.pi*np.clip((t-peak)/(end-peak),0,1))**2

def flutter(t, rate):
    return np.interp(t, np.arange(0,t[-1]+1/rate,1/rate), rng.uniform(.13,1.,int(np.ceil(t[-1]*rate))+1))

def place(x, start, sound):
    a=round(RATE*start)
    n=min(len(sound),len(x)-a)
    if n>0: x[a:a+n]+=sound[:n]

def emit(key,data):
    path=OUT/('Legacy_'+key+'.wav')
    if path.name not in expected:return
    n=round(.035*RATE)
    data[:96]*=np.linspace(0,1,96)
    data[-n:]*=np.linspace(1,0,n)
    data=signal.sosfilt(signal.butter(1,28,'highpass',fs=RATE,output='sos'),data)
    gain=.19/np.sqrt(np.mean(data*data))
    data=np.tanh(data*min(gain,.95/np.percentile(abs(data),99.94)))
    with wave.open(str(path),'wb') as f:
        f.setparams((1,2,RATE,len(data),'NONE','not compressed'))
        f.writeframes((data*30700).astype('<i2').tobytes())

def pebbles(x,duration,count,kind):
    for k in range(count):
        f=rng.uniform(.2,1.)
        t=time(.16 if kind=='stone' else .08)
        u=rng.uniform(.0,.98)
        if kind=='stone':
            # Irregular aftershocks and grit, quite separate from the deep initial crack.
            start=(.08+u*u*.88)*duration
            y=(noise(t,170,800)*.7+noise(t,1090,6400)*.6)*np.exp(-t*235)
            for h in [257,398,674,840]:
                y+=sine(h/f,t)*np.exp(-t*122/f)*.142
            vol=f*(1-u*.82)*.77
        elif kind=='water':
            start=u*duration
            y=sine((310/f**2)*(1+.36*np.minimum(1,t*52)),t)*np.exp(-t*(125/f))
            y+=noise(t,950,5900)*np.exp(-105*t)*.24
            vol=f*.148
        else:
            start=u*duration
            y=noise(t,300 if f>.64 else 1050,9900)*np.exp(-t*440*f)
            y+=sine((690/f)*np.exp(-74*t),t)*np.exp(-155*t)*1.15
            vol=f**3*1.12
        place(x,start,vol*y)

def breakage():
    t=time(2.18)
    shatter=noise(t,39,163)*np.exp(-3.6*t)*.42+noise(t,765,7256)*np.exp(-39*t)*.47
    shatter+=sine(41+101*np.exp(-23*t),t)*np.exp(-5.5*t)*.56
    pebbles(shatter,2.12,91,'stone')
    shatter+=noise(t,87,513)*bump(t,0,.14,1.58)*.14*flutter(t,16)
    for onset in [.023,.094,.125,.23,.51]:
        a=time(.29)
        place(shatter,onset,(noise(a,51,325)+.26*noise(a,580,4030))*np.exp(-a*21.)*.59)
    body=noise(time(.72),70,1250)*np.exp(-time(.72)*8.)*.012
    emit('fault',shatter+signal.fftconvolve(shatter,body)[:len(t)])
    for key, f, speed in [('ash',1.,.82),('plunge',1.37,1.52),('collapse',.72,.63)]:
        t=time(2.13/speed)
        u=t*speed
        y=noise(t,32,118)*.51+noise(t,120,460)*.30
        y+=noise(t,780,4200)*.34*np.exp(-u*5.)+noise(t,2700,9800)*np.exp(-u*20)*.45
        y*=np.exp(-u*(1.77 if key=="plunge" else 2.8))*(.51+flutter(t,12))
        if key=='plunge':
            pebbles(y,1.33,274,'water')
            y+=noise(t,970,6500)*.32*bump(u,.08,.26,1.85)*flutter(t,30.)
        else:
            y+=sine(46*f+116*np.exp(-27*u),t)*np.exp(-4.3*u)*.73
            pebbles(y,1.65/speed,85,'fire' if key=='ash' else 'stone')
        emit(key,y)
    t=time(1.42)
    frost=noise(t,130,1780)*np.exp(-4*t)*.4
    for i in range(67):
        a=time(.27)
        f=rng.uniform(1250,6200)
        ice=(np.sin(a*TAU*f)+.3*np.sin(a*TAU*1.78*f))*np.exp(-28*a)*rng.uniform(.06,.39)
        place(frost,rng.random()**2*1.26,ice)
    emit('rime',frost)

def currents():
    t=time(.64)
    u=bump(t,.0,.21,.63)
    y=(noise(t,78,420)*.3+noise(t,620,3300)*.1+sine(110+u*106,t)*.08)*u**2
    y+=noise(t,2700,10920)*bump(t,.12,.23,.41)*.055
    emit('sweep',y)
    t=time(1.18)
    chime=(noise(t,810,9400)*.57+noise(t,81,360)*.65)*np.exp(-t*32)
    for f,a in [(588,.20),(1175,.18),(2050,.12),(2370,.19),(3871,.11),(6905,.047)]:
        chime+=sine(f,t)*np.exp(-t*(5.+a*6))*a
    chime+=sine(65+234*np.exp(-37*t),t)*np.exp(-11*t)
    emit('edge',chime)
    t=time(1.36)
    breathe=bump(t,0,.72,1.30)
    y=breathe*(noise(t,51,310)*.35+noise(t,460,5600)*.17+sine(140+116*t*t,t)*.1)
    y+=bump(t,.31,.76,1.18)*noise(t,1450,9800)*.11
    emit('lift',y)
    t=time(.82)
    y=(sine(710+t*t*776,t)*.12+noise(t,130,2520)*.13)*bump(t,.01,.48,.59)
    y+=sine(392+268*t,t)*bump(t,.19,.5,.56)*.16
    emit('ink',y)
    t=time(1.7)
    glint=np.zeros_like(t)
    for i in range(8):
        a=time(.66)
        f=293.66*rng.choice([2.,3.,4.,5.,6.])
        place(glint,.168*i,(sine(f,a)+.28*sine(2.011*f,a))*bump(a,0,.006,.65)*np.exp(-7.*a))
    pebbles(glint,1.49,84,'water')
    emit('pearls',glint)
    # Sparse glass partials for an audible QTE edge and its octave answer.
    t=time(.66)
    y=(sine(880,t)+.34*sine(1320,t)+.18*sine(4401,t))*np.exp(-7.*t)
    emit('cue',y)


for fn in (breakage,currents):
    rng=np.random.default_rng(zlib.crc32(fn.__name__.encode()))
    fn()
for name,sha in expected.items():
    if hashlib.sha256((OUT/name).read_bytes()).hexdigest()!=sha:raise ValueError(name)
print("Verified",len(expected),"spatial waveforms")
