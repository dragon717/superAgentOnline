from tailor import *
from plates import *
def preview(ids,tag,stage):
    for key in ids:
        p=get_fit(CODES.index(key));m=build(p)
        if stage>=3:Hair(p,m).make()
        dress=Cloth(p,m);dress.base()
        if stage>=1:dress.under()
        if stage>=2:dress.coats()
        if stage>=3:
            from clearance import fit_drape
            dress.finish();fit_drape(p,m)
            if stage>=4:
                from trade import Articles
                Articles(dress).make()
            print(key,m.report,flush=True)
        d=W/tag/key;d.mkdir(exist_ok=True,parents=True)
        fl=d/'Fit.glb';m.write(fl)
        layers='+'.join(dict.fromkeys(k.split('.')[0] for k in m.mesh))
        shots=[(d/f'look{a}.png',layers,630,1080,2,0,0,965,2080,a,0,0,44,1) for a in ANGLES]
        shots+=[(d/f'waist{a}.png',layers,720,808,2,0,0,dress.s-148,860,a,0,0,27,1) for a in (0,43,90,180)]
        run_views(fl,shots)
        sheet(d/'views.png',330,530,4,[(d/f'look{a}.png',label) for a,label in zip(ANGLES,LABELS)])
        sheet(d/'details.png',552,620,2,[(d/f'waist{a}.png',str(a)) for a in (0,43,90,180)])
if __name__=='__main__':
    preview(sys.argv[3:] or CODES,sys.argv[1],int(sys.argv[2]))
