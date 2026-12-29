"""Pin upstream drawing measurements and the public tape sheet, without reading 3-D assets."""
from runtime import *
import argparse
def profile(code,s,plate,upper,length):
    # Only two short sequences of silhouette radii survive the concept study.
    # Pixel appearance, textures and all mesh coordinates remain excluded.
    from PIL import Image
    art=np.asarray(Image.open(UE/'Design/Residents/FirstFloor/HeadStudies/Bare'/(code+'.png')).convert('RGB'),float)
    if art.shape!=(724,2172,3):raise ValueError('Unregistered drawing')
    side=art[:,1448:]
    if code=='K01':side=side[:,::-1]
    mask=side[:,:,0]-side[:,:,2]>9.
    axis=(plate.tip_x-1448 if code!='K01' else 2171-plate.tip_x)-s.projection/s.mm
    top,eye,_,nose,lip,chin=plate.profile
    u=np.array([-.965,-.86,-.721,-.632,-.524,-.441,-.377,-.29,-.17,0.,.196,.388,.625,.787,.89,.955])
    z=np.where(u<0,u*(length-upper),u*upper)
    at=np.interp(z,[upper-length,s.z(s.lip),s.z(s.nose),0.,upper],[chin,lip,nose,eye,top])
    sel=mask[np.rint(at).astype(int)]
    if not sel.any(1).all():raise ValueError('Missing profile')
    front=(723-sel[:,::-1].argmax(1)-axis)*s.mm
    rear=(sel.argmax(1)-axis)*s.mm
    return np.stack((u,front,rear),axis=1).round(3).tolist()

def calibrate(file):
    catalog={m['id']:m for m in json.loads(file.read_text())['items'] if m['kind']=='npc'}
    # Traits that can't be reduced to the width and height of a bounding box.
    # mandibular squareness, orbital prominence, chin prominence, fullness of lips,
    # tangent of the mouth corner, tip local lift and sex-specific brow ridge (mm).
    accents=[
      [.26,.25, .3,.94, 2.1,.45, .07],
      [.12,.08, .3,1.0,2.33,0.,.00],
      [.04,-.24,-1.0,.99,.29,-.51,.00],
      [.91,.63, 2.4,.96,-.35,-.75,.33],
      [1.08,1.14,3.5,.74,-1.40,-1.70,1.0],
      [.21,.23,.25,.69,.49,.42,.47],
      [.88,.86,2.93,.72,-1.04,-1.04,.90],
      [.4,.40,1.5,.79,.04,-.91,.55]]
    patterns=['crossApron','postCape','botanical','fieldCape','leatherBib','merchant','plate','brocade']
    styles=['bob','pony','chignon','braid','crop','wave','swept','long']
    out={}
    for i,key in enumerate(CODES):
        s=STUDIES[i];a=PLATES[i];d=catalog[key];b=d['bodyMeasuresMm'];j=d['jointsMm']
        # All values are in millimetres. Keep semantic parameters separate
        # from role labels so faces, attire and builds can be recombined.
        H=s.height
        eye=(s.eye-s.top)*s.mm
        nominal=d['heightMm']
        palette=dict(zip(('skin','hair','iris','cloth','edge','lip'),PALETTE[i]))
        palette['shirt']=LINEN[i]
        out[key]=dict(id=key,name=d['name'],pattern=patterns[i],style=styles[i],swatch=palette,
            fit=dict(height=round(nominal,3),span=round(d['spanMm'],2),neck=round(d['neckMm'],2),
                hand=round(d['handMm'],2),armZ=round(j['upperarm_r'][1],2),elbow=round(j['lowerarm_r'][0],2),
                wrist=round(j['hand_r'][0],2),ankle=round(j['foot_r'][0],2),
                knee=round(j['calf_r'][0],2),thigh=round(j['thigh_r'][0],2),
                **{k:round(v,2) if isinstance(v,float) else v for k,v in b.items()}),
            face=dict(profile=profile(key,s,a,eye*d["headMm"]/H,d["headMm"]),length=round(d['headMm'],3),upper=round(eye*d['headMm']/H,3),breadth=round(s.breadth*s.mm,2),
                depth=s.depth,eyeSpacing=round(s.pupils*s.mm,2),eyeWidth=round(s.fissure*s.mm,2),
                eyeHeight=round(s.opening*10,3),tilt=s.tilt,iris=s.iris,bridge=round((s.nose-s.eye)*s.mm,2),
                tip=s.projection,alar=round(a.ala*s.mm,2),mouthZ=round((s.lip-s.eye)*s.mm,2),mouth=round(s.mouth*s.mm,2),
                ear=s.ear,neck=s.neck,jaw=s.jaw,cheek=s.cheek,mandible=[round(v*s.mm,2) for v in a.jaw],
                brow=[round((s.eye-v)*s.mm,2) for v in a.brow[3:6]],density=round(a.brow[6]*s.mm,2),
                **dict(zip(('square','rim','chin','lipVolume','corner','tipLift','ridge'),accents[i])),
                mark=[[-47,-14],None,[44,-16],None,None,None,None,[42,-20]][i],scar=(i==3)))
    # Remeasuring the reference art must not erase the independently
    # directed expression, brow, lash and jaw controls for each resident.
    from cards import SOURCE as canonical, cards as read_recipes
    if canonical.exists():
        from features import validate
        for code,old in read_recipes(canonical).items():
            if 'detail' in old and code in out:
                validate(old['detail'])
                out[code]['detail']=old['detail']
    return out
if __name__=='__main__':
    Path(sys.argv[2]).write_text(json.dumps(calibrate(Path(sys.argv[1])),ensure_ascii=False,indent=2)+'\n')
