"""Analytical two-link support and a travelling gait on the AF bind skeleton.
Positions are evaluated in millimetres before conversion to glTF metres.
"""
import numpy as np
from scipy.spatial.transform import Rotation

TO_GL=np.array([[1.,0.,0.],[0.,0.,1.],[0.,-1.,0.]])
I=np.eye(3)
Z=np.array([0.,0.,1.])

def unit(v):
    return v/max(np.linalg.norm(v),1.e-10)

def rotation(x=0.,y=0.,z=0.):
    return Rotation.from_euler('xyz',(x,y,z)).as_matrix()

def align(a,b):
    a=unit(a);b=unit(b)
    cross=np.cross(a,b);s=np.linalg.norm(cross)
    if s<1.e-9:
        if np.dot(a,b)>0:return I
        raise ValueError('Reversed leg')
    return Rotation.from_rotvec(cross*(np.arctan2(s,a@b)/s)).as_matrix()

def step(rig,time,*,settled=False):
    # The root advances uniformly. The foot's relative velocity is exactly
    # opposite until toe-off. Hermite tangents match at both landing events.
    theta=2.*np.pi*time
    stride=rig.stride
    duty=.392 if rig.running else .617
    rest=rig.rest
    world={};local={}
    height=-94.-23.*np.cos(2*theta-2.45) if rig.running else -54.-9.*np.cos(2*theta)
    root=rest['pelvis']+np.array([15.*np.cos(theta),stride*time,height])
    if settled:
        root=rest['pelvis']+np.array([6.*np.cos(theta),0.,-56.+3.*np.sin(theta)])
    def link(k,orientation=I):
        parent=rig.parent[k]
        if parent is None:
            point=root;basis=orientation
        else:
            parentPos,parentR=world[parent]
            point=parentPos+parentR@(rest[k]-rest[parent])
            basis=parentR@orientation
        world[k]=point,basis
        local[k]=orientation
    link('pelvis',rotation(.027,0.,.049*np.sin(theta)))
    link('spine',rotation(-.097 if rig.running and not settled else -.034,0.,-.079*np.sin(theta)))
    link('chest',rotation(-.017,.026*np.cos(theta),-.036*np.sin(theta)))
    link('neck',rotation(.021,-.029*np.cos(theta),.046*np.sin(theta)))
    link('head',rotation(.018*np.sin(2*theta),0.,.053*np.sin(theta-.28)))
    link('jaw')
    link('belt')
    supports={}
    for sign,side in ((-1.,'L'),(1.,'R')):
        phase=(time+(.5 if sign<0 else 0.))%1.
        u=max(0.,phase-duty)/(1.-duty)
        air=np.sin(np.pi*u)**2
        travel=stride*(time+.5*duty-phase+u*u*(3.-2.*u))
        hip,calf,foot,toe=[word+side for word in ('thigh','calf','foot','toe')]
        at=root+world['pelvis'][1]@(rest[hip]-rest['pelvis'])
        end=rest[foot]+np.array([sign*16.*air,travel,(144. if rig.running else 100.)*air])
        if settled:end=rest[foot]+np.array([0.,sign*85.,0.])
        up=rest[calf]-rest[hip];low=rest[foot]-rest[calf]
        delta=end-at;axis=unit(delta);span=np.linalg.norm(delta)
        distance=(up@up-low@low+span**2)/(2.*span)
        h2=up@up-distance**2
        if h2<0.:raise ValueError('AF knee beyond reach')
        pole=np.array([.059*sign,1.,.04])
        knee=at+axis*distance+unit(pole-axis*(pole@axis))*np.sqrt(h2)
        thighR=align(up,knee-at);calfR=align(low,end-knee)
        link(hip,world['pelvis'][1].T@thighR)
        link(calf,thighR.T@calfR)
        footR=I if settled else rotation(-.168*air,0.,0.)
        link(foot,calfR.T@footR);link(toe)
        assert np.linalg.norm(world[foot][0]-end)<1.e-6
        supports[side]=(settled or phase<=duty,world[toe][0])
        swing=(-.56 if rig.running else .35)*np.cos(2*np.pi*(phase-.056))
        if settled:swing=.075*sign+.031*np.sin(theta)
        # Fold the arm about the shoulder in the sagittal plane after it
        # leaves the reference spread. Axial twist alone rotates a wrist
        # through the hip during the carrying phase.
        humerus=rotation(swing)@rotation(0.,sign*1.173,0.) if rig.running else rotation(swing,sign*1.29,0.)
        link('upperarm'+side,humerus)
        link('forearm'+side,rotation(0.,-.04*sign,(.42 if settled else .742 if rig.running else .247)*sign))
        link('hand'+side,rotation(.06*sign,.043*sign,-.08*sign))
        link('digits'+side,rotation(0.,.06*sign,.043*sign))
    # Carry the tail behind the pelvis. Use the next tapered section's
    # actual cross-section as a floor constraint, pivoting the link instead
    # of displacing individual vertices or shortening the free chain.
    for j in range(8):
        name='tail'+str(j)
        parent=rig.parent[name]
        at,rot=world[parent]
        joint=at+rot@(rest[name]-rest[parent])
        pitch=.017*np.sin(theta-.5*j)-(.048 if not j else 0.)
        swing=.088*np.sin(theta-.48*j)+.022*np.cos(.34*j)
        candidate=rot@rotation(pitch,0.,swing)
        if j<7:
            offset=rest['tail'+str(j+1)]-rest[name]
            delta=candidate@offset
            minimum=[167.,148.,127.,105.,83.,63.,30.][j]-joint[2]
            if delta[2]<minimum:
                planar=delta-Z*delta[2]
                radius=np.sqrt(max(0.,delta@delta-minimum*minimum))
                correction=unit(planar)*radius+Z*minimum
                candidate=align(delta,correction)@candidate
        link(name,rot.T@candidate)
    if set(world)!=set(rest):raise ValueError('Incomplete gait')
    return local,world,supports

def animation(rig,scale,floor,steps=48):
    sample=np.linspace(0.,1.,steps+1)
    poses=[step(rig,t)for t in sample]
    times=sample*rig.cycle
    root=TO_GL@np.asarray([w['pelvis'][0]-Z*floor for l,w,s in poses]).T
    tracks=[('pelvis','translation',root.T*scale)]
    for name in rig.rest:
        rotations=np.array([TO_GL@local[name]@TO_GL.T for local,world,supports in poses])
        if np.allclose(rotations,I):continue
        q=Rotation.from_matrix(rotations).as_quat()
        for i in range(1,len(q)):
            if q[i]@q[i-1]<0:q[i]*=-1.
        tracks.append((name,'rotation',q))
    return times,tracks

def pose(v,n,ids,weights,rig,world):
    """Evaluate exactly the same inverse-bind and vertex weight convention."""
    xyz=np.zeros_like(v,dtype=float);nn=np.zeros_like(n,dtype=float)
    rest=np.array(list(rig.rest.values()))
    basis=np.array([world[k][1] for k in rig.rest])
    trans=np.array([world[k][0] for k in rig.rest])-np.einsum('nij,nj->ni',basis,rest)
    for slot in range(4):
        mask=weights[:,slot]>0
        if not np.any(mask):continue
        k=ids[mask,slot];m=basis[k];w=weights[mask,slot,None]
        xyz[mask]+=(np.einsum('nij,nj->ni',m,v[mask])+trans[k])*w
        nn[mask]+=np.einsum('nij,nj->ni',m,n[mask])*w
    return xyz,nn/np.maximum(1.e-9,np.linalg.norm(nn,axis=1)[:,None])
