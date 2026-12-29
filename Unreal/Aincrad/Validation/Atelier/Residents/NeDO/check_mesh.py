"""Independent intersection test on the fully bound AF hair and clothing."""
from pathlib import Path
import argparse
import ctypes
import json
import subprocess
import time
import numpy as np
from bind import load, CODES, digest
from solve import HERE, KNOTS

def compile_probe(work):
    work.mkdir(exist_ok=True,parents=True)
    lib=work/'layer.dylib'
    subprocess.run(['clang++','-std=c++17','-O3','-Wall','-Wextra','-Werror','-dynamiclib',
                    str(HERE/'GroomProbe.cpp'),'-o',str(lib)],check=True)
    lib=ctypes.CDLL(str(lib))
    p,i=ctypes.c_void_p,ctypes.c_int
    lib.makeGroomProbe.argtypes=(p,i,p,i,p,i)
    lib.makeGroomProbe.restype=p
    lib.freeGroomProbe.argtypes=(p,)
    lib.freeGroomProbe.restype=None
    lib.testGroomProbe.argtypes=(p,p,p,i,p,p,p,p,ctypes.c_float,p,i)
    lib.testGroomProbe.restype=i
    return lib

def bindings(hair,n):
    guide=np.full(n,-1,'i4');t=np.zeros(n,'f')
    guide[hair['vertex']]=hair['guide'];t[hair['vertex']]=hair['t']*(KNOTS-1)
    k=np.minimum(t.astype(int),KNOTS-2)
    return guide,k,(t-k).astype('f')

def check(fn,source,root,code,stride,face=False):
    mesh,tri,hair=load(source/code)
    folder=root/code
    manifest=json.loads((folder/'manifest.json').read_text())
    if manifest['sha256']!=dict(mesh=digest(source/code/'left-full.buf'),binding=digest(source/code/'hair.npz')):
        raise ValueError('Input files changed after baking')
    guide,k,t=bindings(hair,len(mesh))
    centre=np.array(manifest['pivot'],'f')
    surface=(mesh['part']&2)!=0
    if face:
        # In this region all head vertices receive exactly the same
        # yaw as the hair. Work in the head frame. Exclude planted roots.
        p=mesh['p']*1000.-hair['eye']
        surface=((mesh['part']&3)==0)&(p[:,2]>-85.)&(p[:,2]<35.)&(p[:,1]>-26.)&(abs(p[:,0])<70.)
    isHair=(mesh['part']&1)!=0
    pos=np.ascontiguousarray(mesh['p'])
    # Include every hair face that can cross the shoulder at any sampled time.
    # Yaw leaves z invariant, so a face whose lowest vertex is above the top
    # cannot have a proper intersection.
    obstacles=np.ascontiguousarray(tri[surface[tri].all(1)])
    hairFaces=np.ascontiguousarray(tri[isHair[tri].all(1)])
    active=np.flatnonzero(isHair).astype('<u4')
    offsets=np.ascontiguousarray(guide*KNOTS+k,dtype='<i4')
    witness=np.empty((128,5),'<f4')
    pts=pos*1000.
    handle=fn.makeGroomProbe(pts.ctypes.data,len(pts),obstacles.ctypes.data,len(obstacles),
                             active.ctypes.data,len(active))
    if not handle:raise ValueError(f'No target or hair faces for {code}')
    def query(frame=None,angle=0.):
        n=fn.testGroomProbe(handle,pos.ctypes.data,hairFaces.ctypes.data,len(hairFaces),
                            offsets.ctypes.data,t.ctypes.data,frame.ctypes.data if frame is not None else None,
                            centre.ctypes.data,angle,witness.ctypes.data,len(witness))
        if not n:return 0,None
        ids=hairFaces[witness[:min(n,len(witness)),4].astype(int),0]
        examples=np.unique(guide[ids])
        return n,dict(guides=examples[:8].tolist(),point=witness[0,:3].tolist())
    base=query()
    print(code,'rest',base,flush=True)
    totals={'source':base[0]}
    for clip in manifest['clips']:
        if (clip['count']!=len(clip['frames']) or manifest['guides']!=len(hair['guides']) or
            (folder/clip['file']).stat().st_size!=clip['count']*manifest['guides']*KNOTS*32):
            raise ValueError('Invalid clip dimensions')
        frames=np.memmap(folder/clip['file'],dtype='<f4',mode='r',
                        shape=(clip['count'],manifest['guides'],KNOTS,8))
        tested=sorted(set(range(0,len(frames),stride))|{0,48,80,95,96,97,99,102,106,112,119,120,133,144,162,200,240})
        tested=[i for i in tested if i<len(frames)]
        start=time.perf_counter();worst=0;count=0;example=None
        for i in tested:
            f=clip['frames'][i]
            n,w=query(frames[i],0. if face else f['angle'])
            if n:count+=1
            if n>worst:worst=n;example=(i,w)
        totals[clip['name']]=dict(frames=len(tested),crossed=count,maxPairs=worst,worst=example)
        print(code,clip['name'],totals[clip['name']],round(time.perf_counter()-start,2),flush=True)
    fn.freeGroomProbe(handle)
    (folder/('frontface.json' if face else 'crossings.json')).write_text(json.dumps(totals,indent=2))
    return sum(totals[c['name']]['crossed'] for c in manifest['clips'])

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path);parser.add_argument('cache',type=Path)
    parser.add_argument('actors',nargs='*');parser.add_argument('--stride',type=int,default=1)
    parser.add_argument('--face',action='store_true',help='Test the exposed front of the face, including lashes')
    parser.add_argument('--strict',action='store_true',help='Fail if any measured frame intersects')
    args=parser.parse_args()
    if args.stride<=0:parser.error('stride must be positive')
    fn=compile_probe(args.cache/('tools/face' if args.face else 'tools'))
    failures=sum(check(fn,args.source,args.cache,c,args.stride,args.face) for c in args.actors or CODES)
    if args.strict and failures:raise SystemExit(f'{failures} intersecting frames')
if __name__=='__main__':main()
