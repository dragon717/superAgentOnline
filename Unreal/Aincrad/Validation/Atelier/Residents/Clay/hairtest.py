from groom import *
from plates import *
def test(keys,label,complete=False):
    for key in keys:
        p=get_fit(CODES.index(key));m=build(p)
        hair=Hair(p,m)
        if complete:hair.make()
        else:hair.cap();hair.crown();hair.nape();hair.fringe()
        d=W/label/key;d.mkdir(exist_ok=True,parents=True)
        f=d/'study.glb';m.write(f)
        print(key,hair.count)
        layers='Head+Body+Hair'+('+Trim' if 'Trim.Jewels' in m.mesh else '')
        shots=[(d/f'hair{a}.png',layers,704,704,2,0,-12,EYES[p.i]-20,442,a,0,0,17,1) for a in ANGLES]
        for nm,ang,pitch,span in [('high',-20,48,458),('low',31,-38,458),('face',-27,0,295),('drape',-65,2,802)]:
            shots.append((d/f'{nm}.png',layers,704,704,2,0,-20 if span>300 else 18,EYES[p.i]-(130 if span>700 else 8),span,ang,pitch,0,19,1))
        run_views(f,shots)
        sheet(d/'spins.png',392,392,4,[(d/f'hair{a}.png',name) for a,name in zip(ANGLES,LABELS)]+[(d/(nm+'.png'),nm) for nm in ['high','low','face','drape']])
if __name__=='__main__':
    test(sys.argv[2:] or CODES,sys.argv[1],os.getenv('FULL')=='1')
