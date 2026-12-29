"""Static inspection stance and artist's mannequin. The original T-pose with
its measured influences stays in Pre. No animation or runtime binding is baked."""
from portrait import *
# lateral and sagittal variation across landmarks. Arm contour, thigh/calf and
# wrist spaces are controlled separately, not with a character-wide scale.
BLOCKS=[
 # shoulder, ribs, waist, pelvis, leg, arm, calf, hand, knee rise, abdomen rise
 (.964,1.023,1.056,1.048,1.012,1.038,1.02,.967, -4, -5),
 (.954,.952,.951,.985,.974,.968,.98,.959, 8, 10),
 (.939,.94,.927,.979,.985,.937,.95,.960, 7,  5),
 (1.045,1.044,.986,1.022,1.04,1.055,1.09,1.,12, 14),
 (.975,1.046,1.036,1.015,1.049,1.158,1.04,1.03,-7, -8),
 (.925,.938,.932,.979,.960,.941,.94,.969, 4, -4),
 (.964,.988,.925,.979,.987,1.032,1.01,.997, 8, 12),
 (.907,.884,.873,.935,.931,.87,.912,.976,17, 19)]
# These four mannequins are the A-series female neutral studies from
# Proportion.h. Each profile is fitted to her own sternum and shoulder line.
# No positions, contours or weights are copied from a K-series character.
# lateral centre, rib level, relaxed volume, horizontal and vertical spread.
DRESS_FORMS=[(70.,132.,29.,51.,60.),(62.,117.,20.,46.,54.),
             (66.,133.,25.,47.,61.),(72.,121.,19.,53.,56.)]
def female_form(p,v,shoulder_z,hip_z):
    cx,cz,advance,wx,wz=DRESS_FORMS[p.i]
    x,y,z=v.T
    d=shoulder_z-z
    # Smooth, neutral dress form with complete skin. Torso, waist and pelvis
    # stay continuous and independent of which outer pattern is loaded.
    a=abs(x);outer=ramp(171.,112.,a)*ramp(29.,87.,y)
    mound=bell(a,cx+3.*np.tanh((d-cz)/56.),wx)*bell(d,cz,wz)
    under=bell(a,cx,wx*1.14)*bell(d,cz+58.,25.)
    v[:,1]+=outer*(mound*advance-under*3.3+bell(d,cz,71.)*bell(a,25.,69.)*3.6)
    v[:,1]-=outer*bell(d,249.,74.)*bell(a,25.,114.)*[4.5,6.,7.,4.][p.i]
    v[:,0]*=1.-ramp(185.,128.,a)*bell(z,hip_z+149.,107.)*[.041,.048,.059,.029][p.i]
    # Follow the natural waist between the rib margin and the iliac crest.
    # The officer's torso stays athletic; the artisan has a fuller hip arc.
    waist_z=hip_z+[182,174,201,181][p.i]
    pinch=bell(z,waist_z,89.)*ramp(172.,117.,a)
    v[:,0]*=1.-pinch*[.092,.056,.063,.085][p.i]
    v[:,1]-=(y-21.)*pinch*[.065,.049,.052,.072][p.i]
    v[:,0]*=1.+ramp(219.,165.,a)*bell(z,hip_z-28.,77.)*[.021,.013,.028,.012][p.i]
    return v
def landmark(p,key):return p.body.bones[p.body.names.index(key)]
def body_form(p,source):
    i=p.i;H=p.height
    shoulder,ribs,waist,hip,leg,arm,calf,hand,knee,abd=BLOCKS[i]
    s=landmark(p,'upperarm_r');el=landmark(p,'lowerarm_r');wr=landmark(p,'hand_r')
    hipz=landmark(p,'thigh_r')[2];kz=landmark(p,'calf_r')[2]
    x0,y0,z0=source.T;x=abs(x0)
    lift=PchipInterpolator([0,80,kz,hipz,s[2],H],[0,0,knee,abd,0,0])(np.clip(z0,0,H))
    span=PchipInterpolator([0,hipz-45,hipz+38,hipz+.143*(s[2]-hipz)+92,s[2]-140,s[2],s[2]+74,H],
                           [1.,hip,hip,waist,ribs,shoulder,1.,1.])(np.clip(z0,0,H))
    z=z0+lift
    y=(y0-18)*(1+.79*(span-1))+18
    a=x*span
    # Keep a planted, slightly open stance. Shape knees about their centres.
    legmask=ramp(hipz+7,hipz-124,z0)
    midpoint=np.interp(z0,[0,75,kz,hipz],[landmark(p,'foot_r')[0],landmark(p,'foot_r')[0],landmark(p,'calf_r')[0],landmark(p,'thigh_r')[0]])
    lateral=[.76,.708,.69,.82,.845,.748,.79,.712][i]
    stance=mix(1.,lateral,ramp(hipz-10,112,z0))
    calfs=1+(calf-1)*bell(z0,kz*.696,113)+(leg-1)*bell(z0,(hipz+kz)*.5,164)
    a=mix(a,midpoint*stance+(x-midpoint)*calfs,legmask*ramp(0,64,x))
    y+=legmask*(y0-16)*(calfs-1)
    # Push volume through the outside of the deltoid, taper across the wrist.
    armzone=ramp(s[2]-167,s[2]-70,z0)*ramp(s[0]-55,s[0]+63,x)*ramp(s[2]+145,s[2]+65,z0)
    armthick=1.+(arm-1)*(.79+.21*bell(x,s[0]+80,82))*.999
    armthick=mix(armthick,hand,ramp(wr[0]-90,wr[0]+10,x))
    a=mix(a,x+s[0]*(shoulder-1)+(hand-1)*np.maximum(0,x-wr[0]),armzone)
    y=mix(y,s[1]+(y0-s[1])*armthick,armzone)
    z=mix(z,s[2]+(z0-s[2])*armthick,armzone)
    return np.stack((np.sign(x0)*a,y,z),axis=1)
def lower_arms(p,part,v,body_bones):
    # Unit quaternion blend with common hemisphere, rotating around each
    # shoulder/elbow, not a global bend. No deformation of the hand span.
    names=part.names
    joints={name:pos for name,pos in zip(p.body.names,body_bones)}
    n=len(names);Q=np.zeros((n,4));Q[:,3]=1;T=np.zeros((n,3))
    def below(node,root):
        while node>=0:
            if names[node]==root:return True
            node=part.parent[node]
        return False
    for side,post in [(1,'_r'),(-1,'_l')]:
        s=joints['upperarm'+post];e=joints['lowerarm'+post];w=joints['hand'+post]
        alpha=[73,70.5,67.8,69.9,72,72.8,69.1,69.6][p.i]
        alpha+=.4*side
        a=Rotation.from_rotvec(Y*np.deg2rad(alpha*side))
        b=Rotation.from_rotvec(X*np.deg2rad(10.-side)) * Rotation.from_rotvec(Y*np.deg2rad((alpha+8.)*side))
        ne=a.apply(e-s)+s;nw=b.apply(w-e)+ne
        h=Rotation.from_rotvec(X*np.deg2rad(7)) * Rotation.from_rotvec(Y*np.deg2rad(86*side))
        for j,name in enumerate(names):
            if not name.endswith(post) or not below(j,'upperarm'+post):continue
            bone=name[:-2]
            if bone.startswith('upperarm'):
                q=a;t=s-q.apply(s)
            elif bone.startswith('lowerarm'):
                q=b;t=ne-q.apply(e)
            elif below(j,'hand'+post) or bone.startswith('wrist'):
                q=h;t=nw-q.apply(w)
            else:continue
            Q[j]=q.as_quat();T[j]=t
    def mult(l,r):return np.c_[l[:,3:4]*r[:,:3]+r[:,3:4]*l[:,:3]+np.cross(l[:,:3],r[:,:3]),l[:,3]*r[:,3]-np.sum(l[:,:3]*r[:,:3],axis=1)]
    def weighted(a):return np.sum(a[part.j]*part.w[...,None],axis=1)
    q=weighted(Q);sq=np.maximum(1.e-10,np.sum(q*q,axis=1))
    dual=weighted(mult(np.column_stack([T,np.zeros(n)]),Q))
    u=Rotation.from_quat(q).apply(v)+mult(dual,q*np.array([-1,-1,-1,1]))[:,:3]/sq[:,None]
    return u,Rotation.from_quat(Q).apply(body_bones)+T if part is p.body else None
def body(p,pose=True):
    h,hf=face_mesh(p)
    s=p.body
    b=body_form(p,s.v)
    hb=body_form(p,p.head.v)
    # Lower head mesh includes the clavicle patch. Match jacket landmarks across it.
    offset=hb-p.head.v
    h+=offset*ramp(-139,-202,(p.head.v-p.center)[:,2:3])
    joints=body_form(p,s.bones)
    if pose:
        b,new=lower_arms(p,s,b,joints)
        h,_=lower_arms(p,p.head,h,joints)
        joints=new
    # Splay the distal toe chains in their own forefoot plane. Some of the
    # original neutral donors have intersecting third through fifth toes.
    toe_push=np.zeros(len(s.names))
    for j,name in enumerate(s.names):
        for q,finger in enumerate(('bigtoe','indextoe','middletoe','ringtoe','littletoe')):
            if name.startswith(finger+'_'):
                toe_push[j]=[-2.2,-.35,3.25,7.9,13.1][q]*(1. if name.endswith('_r') else -1.)
    toe_push*=([.26,.26,.86,.32,1.22,.98,1.25,1.17][p.i])
    step=np.sum(s.w*toe_push[s.j],axis=1)
    b[:,0]+=step;b[:,1]-=np.abs(step)*.192
    joints[:,0]+=toe_push;joints[:,1]-=np.abs(toe_push)*.192
    p.joints=dict(zip(s.names,joints))
    dist,match=cKDTree(s.v).query(p.head.v)
    seam=np.where(dist<.01)[0]
    assert len(seam)==92
    h[seam]=b[match[seam]]
    # Neutral dressmaker's form. Full underlying geometry remains when all
    # garments and attachments are unloaded. Remove skin-level micro-detail.
    x,y,z=b.T;hip=landmark(p,'pelvis')[2];sz=landmark(p,'upperarm_r')[2]
    pelvic=bell(z,hip-72,99)*ramp(135,28,abs(x))
    chest=bell(z,sz-129,94)*ramp(177,98,abs(x))*ramp(29,89,y)
    b=smooth(b,s.f,13,.43,np.maximum(pelvic,chest*.61)[:,None])
    b[:,1]+=pelvic*(np.where(y>26,9.,-7.))+chest*bell(x,0,35)*10.
    if pose:
        # The rest-space axillary row must remain between chest and inner arm
        # after the shoulders adduct. Spread the two walls about the fold.
        wh=landmark(p,'upperarm_r')[0]
        rel=abs(s.v[:,0])-wh
        dr=sz-b[:,2]
        gain=[1.045,1.073,1.02,1.019,1.39,1.086,1.21,.98][p.i]
        side=np.sign(b[:,0])
        wall=ramp(-wh*.64,-wh*.08,rel)
        delta=(-17.+49.*ramp(2.,98.,rel))*wall*ramp(-21.,67.,dr)*ramp(369.,174.,dr)
        inward=ramp(wh*1.74,wh*.78,abs(b[:,0]))
        b[:,0]+=side*(delta*gain*(.39+.61*inward)+ramp(36.,139.,rel)*ramp(8.,124.,dr)*ramp(680.,241.,dr)*6.)
        # Relax the axillary fold after separating skin surfaces; preserve volume at shoulder and wrist.
        b=smooth(b,s.f,15,.41,(ramp(-57,16,rel)*ramp(214.,128.,rel)*ramp(235.,133.,dr)*ramp(7.,66.,dr))[:,None])
        for j,name in enumerate(s.names):
            if name.startswith(('upperarm','lowerarm','hand','wrist','index_','middle_','ring_','pinky_','thumb_')):
                up=sz-joints[j,2]
                joints[j,0]+=np.sign(joints[j,0])*ramp(4.,122.,up)*ramp(680.,200.,up)*(6.+12.*ramp(369.,174.,up))
        p.joints=dict(zip(s.names,joints))
    if p.i<4:
        b=female_form(p,b,sz,hip)
        # Independent line of the shoulder on the relaxed figure.
        sag=[-8.,-2.,-3.,3.][p.i] if pose else 0.
        b[:,2]+=sag*ramp(54.,137.,abs(b[:,0]))*bell(b[:,2],sz,122.)
        for name in ('upperarm_r','upperarm_l'):p.joints[name][2]+=sag
    # Relax the inner-thigh join while retaining a single, complete figure.
    medial=ramp(57.,8.,abs(b[:,0]))*bell(b[:,2],hip-128.,63.)
    b=smooth(b,s.f,8,.37,medial[:,None])
    b[:,0]+=np.tanh(b[:,0]/9.)*medial*3.2
    # Keep the toe chains independent of each digit in the hand.
    assert not pose or np.max(np.abs(b[b[:,2]<120,0])) < 245.
    # Smooth only the shoulder cap and the muscle transition at the elbow.
    mask=bell(b[:,2],sz-17,104)*ramp(86,151,abs(b[:,0]))
    if not pose:mask*=ramp(landmark(p,"hand_r")[0]-30,landmark(p,"lowerarm_r")[0],abs(b[:,0]))
    b=smooth(b,s.f,6,.34,mask[:,None])
    h[seam]=b[match[seam]]
    # Smooth the assembled yoke as one connected surface, including both
    # sides of the seam. Unweld the two parts after this local sculpt.
    cut=len(b);remap=np.arange(len(h))+cut;remap[seam]=match[seam]
    combined=np.vstack((b,h));triangles=np.vstack((s.f,remap[hf]))
    band=ramp(sz-158,sz-35,combined[:,2])*ramp(sz+108,sz+31,combined[:,2])
    selected=band*ramp(18,120,abs(combined[:,0]))
    if not pose:selected*=ramp(340,198,abs(combined[:,0]))  # Leave fingers in bind space.
    combined=smooth(combined,triangles,16,.47,selected[:,None])
    if pose:
        # Ease the axillary fold where the original T-pose support loops
        # bunch together after lowering the upper arm.
        ax=abs(combined[:,0]);az=combined[:,2]
        armpit=ramp(sz-235,sz-150,az)*ramp(sz-36,sz-90,az)*ramp(.45*s.bones[s.names.index('upperarm_r'),0],.89*s.bones[s.names.index('upperarm_r'),0],ax)
        axilla=ramp(255 if p.i>=4 else 214,170 if p.i>=4 else 139,ax)
        elbow=bell(az,p.joints['lowerarm_r'][2],60.)*ramp(119,216,ax)
        wrist=bell(az,p.joints['hand_r'][2]+24,43.)*ramp(126,204,ax)
        band2=ramp(sz-64,sz,az)*ramp(sz+114,sz+19,az)
        zone=np.maximum.reduce([armpit*axilla,elbow*.31,wrist*.18,band2*.30])
        combined=smooth(combined,triangles,28,.46,zone[:,None])
    b=combined[:cut];h=combined[remap]
    # Do not shrink the forefoot or leave loose crossed toes from the donor.
    foot=ramp(106,147,s.v[:,1])*ramp(48,22,s.v[:,2])
    b=smooth(b,s.f,4,.34,foot[:,None])
    b[:,2]-=np.min(b[:,2])
    h[seam]=b[match[seam]]
    # Recompute common normals across the uncut shoulder rim.
    bn=vnorm(b,s.f);hn=vnorm(h,hf)
    bn[match[seam]]=hn[seam]=unit(bn[match[seam]]+hn[seam])
    return h,hf,hn,b,s.f,bn
def build(p,pose=True):
    m=Model(p.i);h,hf,hn,b,bf,bn=body(p,pose)
    m.add('Body',b,bf,bn);m.add('Head',h,hf,hn)
    eyes(m,p,h,hf)
    return m
def tests(ids,dest='Study01'):
    for key in ids:
        i=CODES.index(key);p=get_fit(i)
        m=build(p)
        d=W/dest/key;d.mkdir(exist_ok=True,parents=True)
        file=d/'form.glb';m.write(file)
        masks='Head+Body'
        shots=[(d/f'bare{a}.png',masks,704,704,2,0,15,EYES[i],325,a,0,0,17,1) for a in [0,-45,-90,-135,180,90]]
        shots+=[(d/f'body{a}.png',masks,600,1000,2,0,0,965,2080,a,0,0,46,1) for a in [0,-45,-90,180]]
        run_views(file,shots)
if __name__=='__main__':tests(sys.argv[1:] or CODES)
