"""Build the observer study from the same rest mesh as the T-pose editor.
The arm centreline bends by its arc length, keeping cross sections normal.
The visible sports shell is fully opaque. Positions use millimetres.
"""
import struct
import numpy as np

def exercise_mesh(mesh,params):
    h=params.get('height-mm',1623.)
    width=params.get('frame',1.)
    hip=h*params.get('hip-ratio',.529)
    trunk=(h-388.-hip)/(1235.-858.49)
    anchor=h-388.-37*trunk
    shoulder=h-317.32
    # Exclude the head group in both local views. No per-camera deletion of
    # torso triangles. Close-up geometry starts at the base of the neck.
    p=mesh.v['p']*1000.
    skin=(mesh.v['rgba'][:,3]==8)|(mesh.v['rgba'][:,3]==1)
    # Footwear encloses the low ankle ring. Omit the separate toe and
    # nail shells in this view so the shoe replaces their silhouette.
    mask=skin&(p[:,2]<h-205.)&(p[:,2]>71.)
    triangles=mesh.faces.reshape(-1,3)
    keep=triangles[mask[triangles].all(axis=1)]
    ids,remap=np.unique(keep,return_inverse=True)
    points=p[ids].astype('f8')
    # Procedural trainers cut at the ankle. Store their rest chart with
    # the same stance transform used for the legs.
    ring=44
    profile=np.array([[-65,1.5,5,32],[-59,22,2,54],[-43,35,1,84],[-15,38,0,106],
                      [12,38,0,109],[42,39,0,91],[83,41,0,66],[127,48,0,55],
                      [161,50,1,48],[185,46,3,41],[202,35,5,36],[212,23,8,29],[218,2,14,21]])
    a=2*np.pi*np.arange(ring)/ring
    def flat(q):return np.sign(q)*abs(q)**.64
    for sign in [-1,1]:
        slices=[]
        for dist,half,sole,upper in profile:
            slices.extend(zip(sign*(88*width+dist*.095)+half*flat(np.cos(a)),
                np.full(ring,dist),.5*(sole+upper)+.5*(upper-sole)*flat(np.sin(a))))
        more=[]
        for j in range(len(profile)-1):
            for k in range(ring):
                i=j*ring+k;u=j*ring+(k+1)%ring
                more+=[(i,i+ring,u+ring),(i,u+ring,u)]
        tail=(len(profile)-1)*ring
        for k in range(1,ring-1):
            more.extend([(0,k,k+1),(tail,tail+k+1,tail+k)])
        remap=np.r_[remap.ravel(),np.asarray(more).ravel()+len(points)]
        points=np.vstack([points,slices])
    x,y,z=points.T
    ax=np.abs(x)
    start=116*width
    extent=152*width
    travel=np.maximum(ax-start,0)
    # Integrate the rotating upper arm, with continuous tangent at both ends.
    arc=np.linspace(0,extent,257)
    t=arc/extent
    angle=(t*t*(3-2*t))*np.deg2rad(76)
    def integrate(v):
        return np.r_[0,np.cumsum((v[1:]+v[:-1])*.5)*(extent/256)]
    phi=np.interp(travel,arc,angle)
    dx=np.interp(travel,arc,integrate(np.cos(angle)))+np.maximum(0,travel-extent)*np.cos(angle[-1])
    dz=np.interp(travel,arc,integrate(np.sin(angle)))+np.maximum(0,travel-extent)*np.sin(angle[-1])
    local=z-shoulder+5.
    use=(ax>start)&(np.abs(local)<82)
    # Skin below the anterior axillary fold belongs to the ribs.
    mask0=(ax-start)/(104*width)
    fade=np.clip((local+83)/36+mask0,0,1)
    factor=use*fade*fade*(3-2*fade)
    shaped=points.copy()
    shaped[:,0]+=np.sign(x)*factor*(dx+local*np.sin(phi)-travel)
    shaped[:,2]+=factor*(-dz+local*(np.cos(phi)-1))
    # Swing the forearm forward at the elbow. Roll the hand toward the
    # body as it leaves the cuff, so the top view sees the knuckles.
    wrist=params.get('span-mm',1622.)*.5-164.75
    elbow=start+(wrist-start)*(392.70-117.57)/(646.25-117.57)
    below=np.clip((ax-elbow+48)/96,0,1)
    beta=.536*below*below*(3-2*below)
    hinge=shoulder-5-integrate(np.sin(angle))[-1]-(elbow-start-extent)*np.sin(angle[-1])
    y0=shaped[:,1]+16
    z0=shaped[:,2]-hinge
    shaped[:,1]=-16+np.cos(beta)*y0-np.sin(beta)*z0
    shaped[:,2]=hinge+np.sin(beta)*y0+np.cos(beta)*z0
    # A loose fist at the end of the wrist. The main hand now lies in
    # the same frame as the glove and does not read as an edge-on blade.
    u=np.maximum(0,ax-wrist-34)
    grip=np.clip(u/124,0,1)
    # Greater flexion toward the little finger. A small difference in
    # pronation between the wrists avoids mirroring a single fixed gesture.
    digit=np.clip((16.-y)/62.,0,1)
    curl=(.52+.48*digit)*np.where(x>0,1.,.87)
    shaped[:,0]-=np.sign(x)*grip**2*(39+28*curl)
    shaped[:,1]-=grip**2*(28+29*curl)
    shaped[:,2]+=grip**3*(4+27*curl)
    wristRoll=np.clip((ax-wrist+50.)/108.,0,1)
    shaped[:,0]+=np.sign(x)*wristRoll*(y+15.)*np.where(x>0,.271,.364)
    shaped[:,1]-=wristRoll*(y+15.)*.21
    # Soft garment folds at flexion and towards the waist. Disabled on the
    # selected anterior chest patch to keep the pressure experiment exact.
    inner=np.exp(-((ax-elbow)/48)**2)
    cuff=np.exp(-((ax-wrist+58)/60)**2)
    folds=(1.7*inner+1.12*cuff)*np.sin(.212*ax+y*.085+local*.055)
    shaped[:,1]+=folds*np.clip(y0/24,-1,1)
    shaped[:,0]+=np.sign(x)*folds*np.clip(local/25,-1,1)
    seam=np.exp(-((z-h+601)/47)**2)*np.sin(.22*z+.051*x+.023*y)*1.4
    shaped[:,1]+=np.clip((y-18)/60,-1,1)*seam
    # A compression shell bridges the sternum, independent of pressure.
    shaped[:,1]+=6.4*np.exp(-(x/33.)**2-((z-anchor)/64.)**2)*np.clip(y/84,0,1)
    # Small offset stance, pivoting through the hip into the ankle.
    leg=np.clip((hip-z)/(hip-90),0,1)
    shaped[:,1]+=np.sign(x)*leg**2*(3-2*leg)*16
    # Keep original rest coordinates for the garment seams and landmarks.
    data=np.column_stack((shaped,points)).astype('<f4')
    return b''.join((struct.pack('<4I4f',0x31474654,len(points),remap.size,24,h,width,trunk,anchor),
                     data.tobytes(),remap.astype('<u4').tobytes()))
