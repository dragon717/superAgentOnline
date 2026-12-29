"""Sample the active scale room and bind its dimensions to Motion.bin's rest pose."""
from pathlib import Path
import sys,struct,json
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from atelier import CODES,UE,unit
from inspect_mesh import read

def generate(gm):
    root=gm/'residents'
    models={r['id']:r for r in json.loads((root/'index.json').read_text())['items']}
    with open(UE/'Art/People/Motion.bin','rb') as f:
        magic,tracks,n=struct.unpack('<III',f.read(12))
        assert magic==0x31305041 and n==33 and tracks>1
        f.read(16)
        bind=np.fromfile(f,'<f4',count=33*3).reshape(33,3).astype(float)
    shoulder=.5*(bind[12]+bind[24])
    right=unit(bind[24]-bind[12])
    up=unit(bind[4]-bind[1]*.67-bind[2]*.33)
    front=unit(np.cross(up,right));up=unit(np.cross(right,front))
    values=[]
    for code in CODES:
        m=models[code];assert m['pose']=='T' and m['source']=='AetherForge'
        with open(root/(code+'.face'),'rb') as f:
            length=int.from_bytes(f.read(4),'little');spec=json.loads(f.read(length))
        eye=np.array(spec['origin'])
        joint=np.mean([m['jointsMm']['upperarm_'+s] for s in ['l','r']],axis=0)*.001
        scale=joint[1]/shoulder[2]
        mat=np.array([[front[1],up[1]],[front[2],up[2]]])
        anterior,elevation=np.linalg.solve(mat,[(joint[2]-eye[2]),eye[1]-joint[1]])
        pieces=read(root/(code+'.glb'))
        surface=np.vstack([pieces['Body'][0],pieces['Head'][0]])*.001
        neckband=pieces['Outfit.Cover.Lining' if code=='A02' else 'Outfit.Clothes.Neck'][0]*.001
        # Use only the original neckline opening, independent of scarf or cape.
        facing=neckband[(abs(neckband[:,0])<.015)&(neckband[:,1]>-eye[2]-.060)]
        clearance=float(facing[:,2].max()-joint[1])
        stand=float(neckband[:,2].max()-joint[1])
        assert .04<clearance<.115 and clearance<=stand<.145
        height=(m['heightMm']-m['headMm']-30.)*.001
        ring=surface[(abs(surface[:,2]-height)<.005)&(abs(surface[:,0])<.104)]
        width=np.ptp(ring[:,0])*.5;depth=np.ptp(ring[:,1])*.5
        assert .025<width<.064 and .022<depth<.08
        values.append('    {'+', '.join(f'{v:.9f}' for v in [m['heightMm']*.001,eye[1],joint[1],scale,anterior,elevation,width,depth,clearance,stand])+'}, // '+code)
    return '''#pragma once
// AetherForge T-pose / Validation/Atelier/Residents/Clay/ScaleGM/body_measures.py.
// T-pose without hair or shoes. World distances are in metres.
namespace ain::people::town {
struct Dimensions {
    double crownZ,eyeZ,shoulderZ,motionScale,forward,up,neckX,neckY,collarFront,collarStand;
};
inline constexpr Dimensions dimensions[]={
'''+'\n'.join(values)+'''
};
} // namespace ain::people::town
'''
if __name__=='__main__':
    dst=UE/'Source/Aincrad/People/ResidentDimensions.h'
    body=generate(Path(sys.argv[1]))
    if '--check' in sys.argv:assert dst.read_text()==body
    elif not dst.exists() or dst.read_text()!=body:dst.write_text(body)
    print('PASS 8 measurements and Motion.bin rest pose')
