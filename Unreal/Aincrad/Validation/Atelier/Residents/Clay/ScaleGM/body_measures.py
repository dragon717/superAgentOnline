"""Sample the active scale room and bind its dimensions to Motion.bin's rest pose."""
from pathlib import Path
import sys,struct,json
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from atelier import CODES,UE,unit
from inspect_mesh import read

def shoulder_profile(pieces,joint,eye,half,width):
    """Measure the continuous skin in the AF shoulder frame, independent
    of hair, overlying cloth, pads and the upper-arm joint centres."""
    xyz,tri,_=pieces['Body']
    # inspect_mesh returns X, forward, up in mm. The catalogue is glTF XYZ.
    offset=joint[[0,2,1]]*[1.,-1.,1.]
    v=xyz.astype(float)*.001-offset
    centre=eye[[0,2,1]]*[1.,-1.,1.]-offset
    def crest(x):
        patch=v[(np.abs(np.abs(v[:,0])-x)<.003)&(np.abs(v[:,1])<.083)]
        return patch[:,2].max()
    inner=crest(width*1.36)
    middle=crest(half*.546)
    outer=crest(half*.847)
    # The upper cut is shared with the head. Take horizontal sections
    # below its lowest vertex and above the splay of the clavicles.
    top=v[:,2].max()-.005
    bottom=inner+.006
    assert .03<inner<.115 and top>bottom+.008 and .02<min(middle,outer)<.105
    subset=v[tri]
    subset=subset[(subset[:,:,2].max(1)>=bottom)&(np.abs(subset[:,:,0]).min(1)<.12)]
    def section(h):
        f=subset[(subset[:,:,2].min(1)<h)&(subset[:,:,2].max(1)>=h)]
        b=f[:,[1,2,0]]
        mask=(f[:,:,2]<h)&(b[:,:,2]>=h)
        a,b=f[mask],b[mask]
        t=(h-a[:,2])/(b[:,2]-a[:,2])
        points=a[:,:2]+(b[:,:2]-a[:,:2])*t[:,None]
        near=points[np.abs(points[:,0])<.104]
        x,y=np.ptp(near,axis=0)*.5
        assert .023<x<.091 and .021<y<.089 and len(near)>=12
        return h,x,y,(near[:,1].min()+near[:,1].max())*.5
    rings=[section(h) for h in np.linspace(top,bottom,4)]
    # Local pivot lies on the axis of the measured upper ring, halfway
    # down the distance from eye line to the cut. No clip scale is applied.
    atlasY=rings[0][3]-centre[1]
    atlasZ=(top-centre[2])*.50
    line=lambda a:', '.join(f'{v:.7f}' for v in a)
    rows=', '.join('{'+line(sample)+'}' for sample in rings)
    return '    {'+line([centre[1],atlasY,atlasZ,half,inner,middle,outer])+', {'+rows+'}}, '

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
    values=[];sections=[]
    # Mirror MotionLibrary::frame including the yaw and roll of frame zero.
    vertical=unit(bind[4]-bind[1]*.67-bind[2]*.33)
    rotation=np.stack([unit(np.cross(front,vertical)),front,vertical],axis=1)
    basis=', '.join('{'+', '.join(f'{x:.12f}' for x in axis)+'}' for axis in rotation)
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
        half=abs(m['jointsMm']['upperarm_r'][0])*.001
        sections.append(shoulder_profile(pieces,joint,eye,half,width)+'// '+code)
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
// AF bind landmarks relative to the midpoint of the humeral heads.
// Section heights are above that plane, never above the top of a sleeve.
struct NeckSection {double height,radiusX,radiusY,centreY;};
struct ShoulderProfile {
    double eyeForward,pivotY,pivotZ,halfSpan,inner,mid,outer;
    NeckSection neck[4];
};
inline constexpr double shoulderRest[3][3]={'''+basis+'''};
inline constexpr ShoulderProfile shouldersAF[]={
'''+'\n'.join(sections)+'''
};
} // namespace ain::people::town
'''
if __name__=='__main__':
    dst=UE/'Source/Aincrad/People/ResidentDimensions.h'
    body=generate(Path(sys.argv[1]))
    if '--check' in sys.argv:assert dst.read_text()==body
    elif not dst.exists() or dst.read_text()!=body:dst.write_text(body)
    print('PASS 8 measurements and Motion.bin rest pose')
