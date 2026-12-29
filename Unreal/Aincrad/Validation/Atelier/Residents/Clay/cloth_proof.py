"""Test the solver and the actual per-vertex GM transfer, with/without NeDO."""
from pathlib import Path
import json,sys,subprocess,time,argparse
import numpy as np
from atelier import CODES,gl,norm,vnorm
from hair_sculpt import load_arrays
from neck_fit import mesh_writer
from study_proof import camera,renderer
from plates import sheet

def solve(root,code,fit,wind,learned=True):
    folder=root/'cloth'
    start=time.monotonic()
    raw=subprocess.check_output([folder/'ScaleCloth',folder/(code+'.rig'),str(fit),str(wind),'1' if learned else '0'],timeout=10)
    msg,rest=raw.split(b'\n',1)
    meta=json.loads(msg)
    motion=np.frombuffer(rest,'<f4').reshape(meta['frames'],meta['nodes'],3)
    assert np.isfinite(motion).all()
    assert not np.any(motion[0]) and meta['pinMm']<.05 and meta['seamMm']<.05
    assert meta['groundMm']>0 and meta['bodyMm']<.1 and meta['unloadMm']<.01
    assert bool(meta['mainAccepted'])==learned
    meta['computeMs']=round((time.monotonic()-start)*1000)
    return meta,motion

def load(root,code):
    folder=root/'cloth'
    meta=json.loads((folder/(code+'.json')).read_text())
    m=np.fromfile(folder/(code+'.map'),'<i2').reshape(-1,8)
    mapping={}
    for row in meta['parts']:
        offset=row['offset']//16
        ix=m[offset:offset+row['count']]
        mapping[row['name']]=(ix[:,:4],ix[:,4:].astype('f')/32000.)
    return list(load_arrays(root/'residents'/(code+'.glb'))),mapping

def pose(model,maps,nodes,metrics):
    for k,a,t in model:
        if k not in maps:
            yield k,a,t
            continue
        ids,w=maps[k]
        delta=(nodes[ids]*w[:,:,None]).sum(1)
        v=a['POSITION']
        f=t.reshape(-1,3)
        q=v+delta
        def normal(points):
            a,b,c=points[f].transpose(1,0,2)
            return np.cross(b-a,c-a)
        before=normal(v);after=normal(q)
        area=norm(before)
        flipped=((before*after).sum(1)<0)&(area>2.e-10)
        metrics[k]=[round(float(norm(delta).max()*1000),3),int(flipped.sum()),round(float(area[flipped].sum()/max(1e-10,area.sum())),6)]
        out=dict(a,POSITION=q)
        if k.split('.')[-1] in ['Hem','Cape','Tunic','Overlap','Apron','Blouse']:
            out['NORMAL']=vnorm(q,f).astype('f')
        if k=='Body':
            assert np.array_equal(v[v[:,1]<.13],q[v[:,1]<.13])
            assert np.max(abs(v.min(0)-q.min(0))[:2])<1.e-6
            assert abs(v[:,0].max()-q[:,0].max())<1.e-6
        yield k,out,t

def proof(root,code,dest,render,wind,fit):
    d=dest/code;d.mkdir(exist_ok=True,parents=True)
    meta,sim=solve(root,code,fit,wind)
    model,maps=load(root,code)
    report={'solver':meta,'frames':{}}
    for i in (0,17,38,61,89,120):
        q=report['frames'][i]={}
        posed=list(pose(model,maps,sim[i],q))
        if render and i in (0,38,89):
            mesh_writer(code,d/'Trial.glb',iter(posed))
            row=[(d/f'f{i}-{a}.png','Head+Body+Hair+Suit+Outfit',700,890,2,0,0,970,2050,a,0,0,35,1) for a in (0,66,142)]
            camera(renderer(dest),d/'Trial.glb',row,'trial')
            (d/'Trial.glb').unlink()
    if render:
        sheet(d/'试穿.png',448,570,3,[(d/f'f{i}-{a}.png',f'{i/30:.2f} s') for i in (0,38,89) for a in (0,66,142)],25)
    case,base=solve(root,code,0.,0.)
    assert case['indentMm']<1e-4 and meta['indentMm']>.4
    plain,off=solve(root,code,fit,wind,False)
    changed=float(norm(sim-off).max()*1000)
    assert changed>1.e-6
    report.update(noFit=case,withoutNeDO=plain,maxNeDODifferenceMm=changed)
    (d/'trial.json').write_text(json.dumps(report,indent=1)+'\n')
    bad={k:max(m[k][2] for m in report['frames'].values()) for k in maps}
    print(code,'mm',round(meta['indentMm'],2),'worst reversed area',sorted(bad.items(),key=lambda p:-p[1])[:3],meta['computeMs'],flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('gm',type=Path);p.add_argument('dest',type=Path)
    p.add_argument('codes',nargs='*');p.add_argument('--render',action='store_true')
    p.add_argument('--wind',type=float,default=3.);p.add_argument('--fit',type=float,default=.6)
    args=p.parse_args()
    for code in args.codes or CODES:proof(args.gm,code,args.dest,args.render,args.wind,args.fit)
