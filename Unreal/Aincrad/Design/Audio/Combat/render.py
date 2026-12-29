"""Edit recorded one-shots. Run with a new output directory. No oscillator or model at playback."""
import json,hashlib,sys,subprocess
from functools import lru_cache
from pathlib import Path
from fractions import Fraction
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter,sosfilt,resample_poly

HERE=Path(__file__).resolve().parent
LIBRARY=Path.home()/'Code/Botanica v4 520+ SFX/Botanica V4'
B4=json.loads((HERE/'botanica.json').read_text())
RECORDINGS=json.loads((HERE/'sources.json').read_text())
SR=48000

@lru_cache(None)
def source(key):
    if key in B4:
        name,sha=B4[key]; path=LIBRARY/name
    else:
        path=HERE/'Originals'/RECORDINGS[key]['file']
        sha=RECORDINGS[key]['sha256']
    assert hashlib.sha256(path.read_bytes()).hexdigest()==sha
    raw=subprocess.check_output(['ffmpeg','-v','error','-i',path,'-ac','1','-ar',str(SR),'-f','f32le','-'])
    return np.frombuffer(raw,'<f4').astype(float)

def layer(name,at_ms,span_ms,gain,rate=1,delay=0,band=(50,15000),fall=0):
    i=round(at_ms*48); x=source(name)[i:i+round(span_ms*48)]
    ratio=Fraction(1/rate).limit_denominator(250)
    x=resample_poly(x,ratio.numerator,ratio.denominator)
    x=sosfilt(butter(2,band,fs=SR,btype='band',output='sos'),x)
    # Remove only the quiet lead-in to align the hammer and the body.
    peak=max(abs(x)); idx=np.flatnonzero(abs(x)>peak*.035)
    x=x[max(0,int(idx[0])-72):]
    n=len(x); fade=min(n//3,round(SR*.052))
    x[:36]*=np.linspace(0,1,36)
    x[-fade:]*=np.cos(np.linspace(0,np.pi/2,fade))**2
    if fall:x*=np.exp(-np.arange(n)/(fall*48))
    x*=gain/max(abs(x))
    return np.pad(x,(round(48*delay),0))

def mix(*layers,peak=.76):
    x=np.zeros(max(map(len,layers)))
    for y in layers:x[:len(y)]+=y
    # Softly round the highest transient; leave headroom on the encoded output.
    x=np.tanh(1.28*x/max(abs(x)))
    x*=peak/max(abs(resample_poly(x,4,1)))
    end=min(len(x),np.flatnonzero(abs(x)>.00032)[-1]+550)
    x=x[:end];x[-240:]*=np.linspace(1,0,240)
    return np.rint(np.clip(x,-1,1)*32767).astype('<i2')

def build(out):
    out.mkdir(parents=True,exist_ok=True)
    def save(key,*layers,peak=.76):
        wavfile.write(str(out/(key+'.wav')),SR,mix(*layers,peak=peak))
    blunt=[350,2480,5422,7192]
    steel=[118,3790,7490,8483]
    claws=[3200,4160,3710]
    for j,suffix in enumerate('abc'):
        tap=['5612d','3a233','a53c2'][j]
        # Hammer hitting the boss of an iron shield. Distinct takes, very short sympathetic ring.
        save('guard_iron_'+suffix,
             layer('SamsterBirdies',[130,865,3770][j],410,.85,[.82,.91,.78][j],band=(140,7350),fall=224),
             layer('sfx_iron',steel[j],450,.48,[.75,.8,.92][j],5,(520,12000),185),
             layer('Duasun',[182,2532,5224][j],650,.15,[.7,.77,.65][j],3,(340,9000),158),
             layer('sfx_blunt',blunt[j],238,.79,.94,1,(60,2000)),peak=.73)
        # A shorter, rougher scrape for a blade catching a hard surface.
        save('blade_bind_'+suffix,
             layer('sfx_iron',steel[(j+1)%4],460,.76,[.65,.78,.71][j],0,(180,11700),190),
             layer('Kastenfrosch',[0,183,369][j],163,.47,.86,1,(190,9200)),
             layer('sfx_blunt',blunt[(j+1)%4],190,.73,.86,2,(45,1600)),
             layer('3310c',13,182,.14,1.21,11,(840,7900)))
        # Short leather and cloth impacts. No metal or pitched confirmation on a body.
        save('strike_body_'+suffix,
             layer('sfx_blunt',blunt[[0,3,2][j]],310,0.91,[1.20,.88,1.065][j],band=(55,5050)),
             layer(['025cf','d2b98','db87f'][j],[22,0,73][j],148,0.59,[.83,.78,.94][j],0,(350,6600),61),
             layer('f86cb',[24,134,354][j],145,[.25,.21,.33][j],[.86,.72,1.05][j],0,(330,8200),66),
             layer('3310c',[5,77,142][j],171,[.18,.09,.24][j],1.06,7,(210,5200),70),
             layer('6be89',0,240,.23,1.18,0,(64,430),86),peak=[.83,.84,.82][j])
        save('armor_thump_'+suffix,
             layer('sfx_blunt',blunt[(j+3)%4],284,.98,[.78,.73,.81][j],1,(48,2200)),
             layer('Kastenfrosch',[0,183,369][j],148,.30,.72,0,(230,5100),70),
             layer(tap,42,120,.14,1.01,17,(950,7800),58),
             layer('3310c',[74,240,32][j],220,.12,.78,21,(220,3800),80),
             layer('6be89',0,327,.28,1.02,3,(44,380),115),peak=.78)
        hoof=[]
        for k,ms in enumerate([[0,106,252],[0,139,246],[0,94,268]][j]):
            hoof.extend([layer('sfx_blunt',blunt[(j+k+1)%4],213,[[.52,.68,1.],[.74,.56,.92],[.63,.78,.96]][j][k],[1.34,1.17,1.04][k]+.075*j,ms,(48,2600)),
                         layer('sfx_hog',claws[(j+k)%3],195,.25+.026*k,1.05+.12*j,ms+6,(140,6150),66)])
        save('boar_hooves_'+suffix,*hoof,layer('sfx_hog',[9169,10445,1340][j],297,.17,.88,[32,42,115][j],(235,4950)),peak=.73)
    save('boar_warning',layer('sfx_hog',490,480,1,.89,0,(72,6200)),layer('sfx_hog',1330,352,.30,.96,267,(115,3900),215),peak=.78)
    save('grip_draw',layer('7e52b',7,539,.65,.92,0,(250,5600)),layer('3310c',10,162,.23,1.15,1,(415,6800),96),peak=.53)
    save('gear_tap',layer('eae71',12,149,.81,1.12,0,(145,6100),39),layer('5612d',42,136,.37,.89,3,(300,8100),46),peak=.52)
if __name__=='__main__':build(Path(sys.argv[1]))
