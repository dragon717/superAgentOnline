"""Bake deterministic AF head-relative NeDO tracks from a mesh and its groom."""
import argparse
import json
from pathlib import Path
import subprocess
import time
import numpy as np
from bind import CODES, KNOTS, prepare, load, digest, pivot, FORMAT

HERE=Path(__file__).resolve().parent

def ramp(t,start,duration):
    x=np.clip((t-start)/duration,0.,1.)
    return x*x*(3.-2.*x)

def brake(t,start,end,up,down):
    # Constant angular velocity with finite acceleration and a short braking interval.
    a=np.clip(t-start,0.,up)
    b=np.clip(t-start-up,0.,end-start-up-down)
    c=np.clip(t-end+down,0.,down)
    return (a*a/(2*up)+b+c*(1.-c/(2*down)))/(end-start-.5*(up+down))

def inputs(name,fps=60):
    t=np.arange(4*fps+1)/fps
    angle=np.zeros_like(t)
    wind=np.zeros((len(t),3))
    if name=='turn':
        angle=-.88*(ramp(t,.3,.95)-ramp(t,1.66,1.04))
    elif name=='stop':
        angle=.71*ramp(t,.25,.65)-1.48*brake(t,.90,1.60,.17,.05)
    elif name=='gust':
        strength=ramp(t,.37,.46)*(1.-ramp(t,1.82,.18))
        wind[:]=strength[:,None]*[4.8,-1.25,.38]
    else:raise ValueError(name)
    return np.column_stack((t,angle,np.cos(angle),np.sin(angle),wind)).astype('<f4')

def apply(q,t,p):
    v=2.*np.cross(q[...,:3],p)
    return p+v*q[...,3:4]+np.cross(q[...,:3],v)+t

def movement(path,frames,hair):
    rest=hair['guides'].astype('d')*.001
    transforms=np.memmap(path,mode='r',dtype='<f4',shape=(len(frames),len(rest),KNOTS,8))
    if not np.all(np.isfinite(transforms)):raise ValueError('invalid transform')
    if np.max(np.abs(np.linalg.norm(transforms[...,:4],axis=-1)-1))>1.e-5:raise ValueError('invalid rotation')
    q=apply(transforms[...,:4].astype(float),transforms[...,4:7],rest[None,...])*1000.
    parent=hair['parent'];branches=np.flatnonzero(parent>=0)
    root=float(np.linalg.norm(q[:,parent<0,0]-rest[parent<0,0]*1000.,axis=-1).max())
    branchError=0.
    if len(branches):
        u=hair['attach'][branches].astype(float)*(KNOTS-1)
        j=np.minimum(u.astype(int),KNOTS-2)
        def carry(k):
            data=transforms[:,parent[branches],k].astype(float)
            return apply(data[...,:4],data[...,4:7],rest[None,branches,0])
        start=carry(j)
        anchor=start+(carry(j+1)-start)*(u-j)[None,:,None]
        branchError=float(np.linalg.norm(q[:,branches,0]-anchor*1000.,axis=-1).max())
    locked=hair['zone']==5
    tied=float(np.linalg.norm(q[:,locked,-1]-rest[locked,-1]*1000.,axis=-1).max(initial=0.))
    length=np.linalg.norm(np.diff(rest,axis=1),axis=-1)*1000.
    drift=float(np.abs(np.linalg.norm(np.diff(q,axis=2),axis=-1)-length).max())
    if max(root,tied,drift,branchError)>.001:raise AssertionError((root,tied,drift,branchError))
    duration=int(round(1./frames[1,0]))
    tail=q[:,:,-1]
    response=np.linalg.norm(tail-tail[0],axis=-1)
    travel=np.linalg.norm(np.diff(tail,axis=0),axis=-1)
    return dict(packedRootMm=root,branchErrorMm=branchError,branches=len(branches),packedEndMm=tied,packedSegmentErrorMm=drift,
                peakMm=float(response.max()),p95Mm=float(np.percentile(response.max(0),95)),
                tipStepMm=float(travel.max()),lastHalfRmsMm=float(np.sqrt(np.mean(travel[-duration//2:]**2))))

def solve(source,dest,code,names,keep=False):
    folder=source/code
    out=dest/code
    out.mkdir(parents=True,exist_ok=True)
    digest_info=dict(mesh=digest(folder/'left-full.buf'),binding=digest(folder/'hair.npz'))
    stamp=out/'source.json'
    marker=dict(digest_info,format=FORMAT,encoder=digest(HERE/'bind.py'))
    if keep and (out/'bind.bin').is_file() and stamp.is_file() and json.loads(stamp.read_text())==marker:
        _,_,hair=load(folder)
    else:
        hair=prepare(folder,out/'bind.bin')
        stamp.write_text(json.dumps(marker,indent=2))
    manifest=dict(version=1,code=code,fps=60,guides=len(hair['zone']),knots=KNOTS,
                  pivot=pivot(hair),axis=[0.,0.,1.],clips=[],sha256=digest_info)
    metrics={}
    for name in names:
        motion=inputs(name)
        stream=out/(name+'.input')
        motion.tofile(stream)
        path=out/(name+'.f32')
        start=time.perf_counter()
        p=subprocess.run([dest/'tools/groom',out/'bind.bin',stream,path],capture_output=True,check=True)
        stats=json.loads(p.stdout)
        stats['msPerFrame']=1000.*(time.perf_counter()-start)/len(motion)
        assert path.stat().st_size==len(motion)*manifest['guides']*KNOTS*32
        stats.update(movement(path,motion,hair))
        metrics[name]=stats
        frames=[dict(time=i/60,angle=float(f[1]),wind=f[4:].tolist()) for i,f in enumerate(motion)]
        manifest['clips'].append(dict(name=name,file=path.name,count=len(motion),frames=frames))
        print(code,name,json.dumps(stats),flush=True)
    (out/'metrics.json').write_text(json.dumps(metrics,indent=2,allow_nan=False))
    (out/'manifest.json').write_text(json.dumps(manifest,separators=(',',':'),allow_nan=False))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('actors',nargs='*')
    p.add_argument('--motion',choices=('turn','stop','gust'))
    p.add_argument('--native',action='store_true')
    p.add_argument('--keep-bind',action='store_true')
    args=p.parse_args()
    if args.output.resolve()==args.source.resolve():p.error('Use a separate output folder')
    todo=args.actors or CODES
    if any(v not in CODES for v in todo):p.error('Unknown resident')
    subprocess.run(['zsh',HERE/'build.zsh',args.output/'tools',*(['--native'] if args.native else [])],check=True)
    for code in todo:
        solve(args.source,args.output,code,[args.motion] if args.motion else ['turn','stop','gust'],args.keep_bind)
if __name__=='__main__':main()
