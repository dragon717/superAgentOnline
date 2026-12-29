"""Measure fitted A02 triangles after native generation and render binding.

Run from Unreal/Aincrad with the two executables in the same build directory.
The AF meshes and the scale room's A02 rig are read only.
"""
import argparse
import ctypes
import itertools
import json
import os
import platform
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from urllib.parse import urlencode
from urllib.request import urlopen

import numpy as np

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
sys.path.insert(0,str(ROOT/'Plugins/AetherForge/Tools/CharacterRoom'))
import meshes

FIELDS=('height-mm','span-mm','hip-ratio','frame','chest','soft')
CASES={
    'A02':(1623,1622,.529,1,1,1),
    'soft':(1623,1622,.529,1,1,1.45),
    'study':(1700,1715,.515,1.03,1.16,1.12),
    'short':(1490,1490,.55,1.13,1.32,1.33),
    'tall':(1850,1900,.48,1.16,1.35,1.45),
    'wide':(1490,1490,.565,1.16,1.35,1.45),
    'slim':(1490,1490,.565,.87,.55,1.45)
}
# Check moving layers against the actual surfaces, including both walls of
# each textile. Deliberately sewn trim touching its support is not a failure.
MOTION=(('hose','skirt'),('hose','overlay'),('skirt','overlay'),('skirt','cape'),
        ('cape','hose'),('cape','mantle'),('cape','vest'),('skirt','bag'),
        ('overlay','bag'),('cape','shirt'),('skirt','belt'),('skirt','vest'))
STATIC=(('shirt','vest'),('shirt','strap'),('shirt','mantle'),('vest','strap'),
        ('mantle','strap'),('belt','strap'),('vest','belt'),('hose','bag'))

def compile_probe(folder):
    lib=Path(folder)/'LayerProbe.dylib'
    subprocess.run(['clang++','-std=c++17','-O3','-Wall','-Wextra','-Werror',
                    '-dynamiclib',str(HERE/'LayerProbe.cpp'),'-o',str(lib)],check=True)
    fn=ctypes.CDLL(str(lib)).garmentCrossings
    ptr=ctypes.c_void_p
    fn.argtypes=(ptr,ptr,ctypes.c_int,ptr,ctypes.c_int,ptr,ctypes.c_int)
    fn.restype=ctypes.c_int
    return fn

def read_figure(binary,settings,tier,wear):
    args=[str(binary),'--out','-','--hair','off','--wear',wear,'--tier',tier]
    for k,v in settings.items():args+=['--'+k,str(v)]
    raw=subprocess.check_output(args,timeout=20)
    magic,n,count,width=struct.unpack_from('<4I',raw)
    assert magic==0x31524641 and width==meshes.SOURCE.itemsize and count%3==0
    src=np.frombuffer(raw,meshes.SOURCE,n,16)
    tri=np.frombuffer(raw,'<u4',count,16+n*width).reshape(-1,3)
    assert tri.max()<n and np.isfinite(src['p']).all()
    return src,tri

def parts(src,faces):
    # A02 materials can appear on several pieces. Split each solid by its
    # contiguous material run and extents, independent of vertex density.
    mat=src['rgba'][:,3]
    tags={'hose':mat==41,'skirt':mat==33,'overlay':mat==47,
          'cape':mat==46,'shirt':mat==31}
    for key in ('strap','bag','mantle','vest','belt'):
        tags[key]=np.zeros(len(src),bool)
    bounds=np.r_[0,np.flatnonzero(np.diff(mat))+1,len(mat)]
    for a,b in zip(bounds,bounds[1:]):
        if mat[a] not in (8,32,34,35):continue
        pos=src['p'][a:b]
        w,_,h=np.ptp(pos,axis=0)
        if mat[a]==8 and w>150:tags['mantle'][a:b]=True
        elif mat[a]==32 and w>205:tags['vest'][a:b]=True
        elif mat[a] in (34,35):
            if mat[a]==35 and h>240:tags['strap'][a:b]=True
            elif w>205 and pos[:,0].min()<0<pos[:,0].max():tags['belt'][a:b]=True
            elif pos[:,1].mean()>80 and pos[:,2].mean()>500:tags['bag'][a:b]=True
    result={k:np.ascontiguousarray(faces[m[faces[:,0]]]) for k,m in tags.items()}
    for key,tri in result.items():assert len(tri),key
    return result

def exercise(probe,args,name,values,tier):
    opts=dict(zip(FIELDS,values))
    src,f=read_figure(args.bin,opts,tier,'full')
    bare,tri=read_figure(args.bin,opts,tier,'base')
    groups=parts(src,f)
    height,span,hip,*_=values
    # Opening edges at the neck, boots and hands are not enclosed regions.
    # Mask entire triangles rather than chopping them at the test boundary.
    q=bare['p']
    covered=(bare['rgba'][:,3]==0)&(np.abs(q[:,0])<span*.5-164.75-15)
    low=np.interp(115,[74.07,858.49],[74.07,height*hip])
    covered&=(q[:,2]>low)&(q[:,2]<height-269)
    groups['skin']=np.ascontiguousarray(tri[covered[tri].all(1)]+np.uint32(len(src)))
    assert len(groups['skin'])
    rest=np.ascontiguousarray(np.vstack((src['p'],bare['p'])),dtype='<f4')
    sample=np.zeros((1,5),'<f4')
    def check(points,pairs,i):
        for a,b in pairs:
            left,right=groups[a],groups[b]
            count=probe(points.ctypes.data,left.ctypes.data,len(left),right.ctypes.data,len(right),sample.ctypes.data,1)
            if count:
                raise AssertionError((name,tier,values,a,b,'frame',i,'pairs',count,
                                      'first_mm',sample[0,:3].tolist()))
    check(rest,STATIC+tuple(('skin',layer) for layer in
          ('hose','shirt','vest','belt','strap','skirt','mantle','cape','bag')),0)
    mesh=meshes.generated(args.bin,args.gm,True,{**opts,'hair':0},tier)
    assert mesh.solver and np.array_equal(mesh.faces,f.ravel())
    assert np.max(np.abs(mesh.v['p']*1000-src['p']))<.001
    indices=mesh.v['indices'];weights=mesh.v['weights']
    moving=np.flatnonzero(np.any(weights,axis=1))
    assert len(moving)>1000 and (weights[moving].sum(1)==32000).all()
    idx=indices[moving];blend=weights[moving].astype('<f4')[:,:,None]
    base=mesh.v['p'][moving]
    for wind in args.wind:
        stats,track=meshes.simulate(args.gm,mesh,wind)
        assert stats['layerSamples']>0 and stats['layerResidualMm']<.05,stats
        assert stats['mainAccepted']>0 and not track[0].any() and np.isfinite(track).all()
        if args.port:
            params=urlencode(dict(opts,hair=0,source='new',wear='full',tier=tier,wind=wind))
            with urlopen('http://127.0.0.1:%d/motion?'%args.port+params,timeout=24) as r:
                assert r.read()==track.tobytes(),'different result on live endpoint'
        points=rest.copy()
        frames=sorted(set(range(0,len(track),args.stride))|{25,26,44,68,70,len(track)-1})
        if args.midpoints:
            frames=[i+.5 for i in frames if i+1<len(track)]
        peak=0.
        for i in frames:
            # Follow studio.js in float32. A pass on the coarse solver alone
            # is insufficient, especially across a seam or a change of LOD.
            k=int(i)
            guide=(track[k]+track[k+1])*.5 if args.midpoints else track[k]
            offset=np.sum(guide[idx,:3]*blend,axis=1)/np.float32(32000)
            points[moving]=(base+offset)*1000
            peak=max(peak,float(np.linalg.norm(offset,axis=1).max()*1000))
            check(points,MOTION,i)
        assert peak>1.,'cloth failed to move'
        print(json.dumps(dict(case=name,tier=tier,values=values,wind=wind,frames=len(frames),
              midpoints=args.midpoints,peakMm=round(peak,3),layerSamples=stats['layerSamples'],repairs=stats['layerCorrections'],
              residualMm=stats['layerResidualMm'],seamMm=stats['seamMm'],pinMm=stats['pinMm'],
              peakStretch=stats['stretch'],testedPairs=len(MOTION),crossings=0)),flush=True)

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--bin',type=Path,default=ROOT/'LocalProof'/('CharacterRoom-'+platform.machine())/'af_character')
    ap.add_argument('--gm',type=Path,default=os.environ.get('AINCRAD_SCALE_ROOT'),
                    help='AF scale room containing cloth/A02.rig. Defaults to the published AF batch or the local scale room.')
    ap.add_argument('--tier',nargs='+',choices=['preview','studio'],default=['preview'])
    ap.add_argument('--cases',nargs='+',choices=list(CASES)+['grid'],default=['tall','short','wide','A02'])
    ap.add_argument('--wind',type=float,nargs='+',default=[1.85,8.])
    ap.add_argument('--stride',type=int,default=1)
    ap.add_argument('--midpoints',action='store_true',help='test halfway between consecutive motion samples')
    ap.add_argument('--port',type=int,help='also compare with a running room on localhost')
    args=ap.parse_args()
    args.bin=args.bin.resolve()
    if args.stride<=0:ap.error('stride must be positive')
    if not args.bin.is_file() or not args.bin.with_name('af_cloth').is_file():
        ap.error('build af_character and af_cloth together and supply --bin')
    if args.gm is None:
        batch=args.bin.parent.parent/'AF'
        args.gm=batch if (batch/'cloth/A02.rig').is_file() else ROOT/'ScaleGM'
    if not (args.gm/'cloth/A02.rig').is_file():
        ap.error('supply --gm or AINCRAD_SCALE_ROOT with an AF cloth/A02.rig')
    matrix=list(itertools.product((1490,1850),(.48,.565),(.87,1.16),(.55,1.35),(.6,1.45)))
    with tempfile.TemporaryDirectory() as folder:
        probe=compile_probe(folder)
        for tier in args.tier:
            for name in args.cases:
                if name=='grid':
                    for i,(h,*dims) in enumerate(matrix):
                        exercise(probe,args,'grid-%02d'%i,(h,h,*dims),tier)
                else:exercise(probe,args,name,CASES[name],tier)
if __name__=='__main__':main()
