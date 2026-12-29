"""End-to-end verification using an existing Scale GM, without modifying it."""
import argparse
from pathlib import Path
import sys
import struct
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools/CharacterRoom'))
from room import parameters
from meshes import generated,simulate,VIEW

def check(mesh,full):
    packet=mesh.packet()
    magic,n,count,width,fibres,size=struct.unpack_from('<6I',packet)
    assert magic==0x32504f54 and n==len(mesh.v) and count==len(mesh.faces)
    assert width==VIEW.itemsize==52
    assert len(packet)==24+n*width+count*4+fibres*512+size
    assert np.all(np.isfinite(mesh.v['p'])) and mesh.faces.max()<n
    assert bool(mesh.rig)==full and bool(np.any(mesh.v['part']&2))==full
    if not full:
        assert not np.any(mesh.v['part']&0xf8)
        assert not np.any(mesh.v['weights']) and not np.any(mesh.v['part']&1)
        assert np.any(mesh.v['rgba'][:,3]==8)
    assert np.count_nonzero(mesh.v['cavity'])>100
    return packet

def main(root,binary):
    for q in ('source=other&frame=1.12','height-mm=nan','jaw=inf','hair=2',
              'seed=18446744073709551616','tail=.5','frame=1&frame=1','height-mm=1850&span-mm=1420'):
        try:
            parameters(q)
        except ValueError:
            continue
        raise AssertionError(q)
    assert dict(parameters('seed=18446744073709551615')[-1])['seed']==2**64-1
    assert parameters('wind=8&wear=full',motion=True)==(parameters('wear=full'),8.)
    for q,is_motion in [('wind=1',False),('wind=nan',True),('wind=-1',True),('wind=8.01',True),('wind=1&wind=2',True)]:
        try:parameters(q,motion=is_motion)
        except ValueError:continue
        raise AssertionError(q)
    a=generated(binary,root,False)
    b=generated(binary,root,False,{'hair':0,'jaw':1,'pupil-mm':58})
    assert check(a,False)==check(b,False)
    for name in ('studio','preview'):
        def model(full):return generated(binary,root,full,tier=name)
        base=model(False)
        check(base,False)
        height=np.ptp(base.v['p'][:,2])*1000
        assert abs(height-1623)<.5,(name,height)
        dressed=model(True)
        check(dressed,True)
        assert len(dressed.weave)==256*256*4
        flags=dressed.v['part']
        # Diagnostic flags are disjoint. They cannot change the original
        # textile bit (in particular, brass trim and hose stay untextured).
        membership=(flags>>3).astype(int)
        assert np.all((membership&(membership-1))==0)
        assert all(np.any(flags&bit) for bit in (8,16,32,64,128))
        assert not np.any(flags[(flags&32)>0]&4)
        assert np.all((flags[(flags&16)>0]&4)!=0)
        assert np.all(dressed.v['weights'][(flags&(8|16|64))!=0].sum(1)==32000)
        before=dressed.v.copy()
        meta,tracks=simulate(root,dressed)
        assert np.array_equal(before,dressed.v)
        assert tracks.shape==(121,1540,4)
        assert np.isfinite(tracks).all() and not tracks[0].any()
        peak=np.linalg.norm(tracks[:,:,:3],axis=2).max()*1000.
        assert 0<peak<300 and abs(peak-meta['motionMm'])<.01
        assert max(meta[k] for k in ('pinMm','seamMm','bodyMm','contactMm'))<.5
        print(name,'height_mm',round(float(height),3),'tris',len(dressed.faces)//3,
              'guide_peak_mm',round(float(peak),3),'frames',len(tracks))
    print('PASS room protocol, deterministic body, material layers, scale, simulation, input validation')

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--gm',type=Path,required=True)
    cli.add_argument('--bin',type=Path,required=True)
    args=cli.parse_args()
    main(args.gm.resolve(),args.bin.resolve())
