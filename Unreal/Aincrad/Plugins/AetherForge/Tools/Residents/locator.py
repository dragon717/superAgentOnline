"""Anatomy callouts in the current mesh space. Landmarks label surface regions."""
import numpy as np
from scipy.spatial import cKDTree

def eye_frame(v):
    # Calibrate BOTH comparison cameras to the geometric eye centres.
    # The design card's optical target is not the final globe bounding box.
    eyes=v['p'][v['rgba'][:,3]==2].astype('d')*1000
    centres=np.array([.5*(q.min(0)+q.max(0)) for q in (eyes[eyes[:,0]<0],eyes[eyes[:,0]>0])])
    return centres.mean(0),float(np.ptp(centres[:,0]))

def locate(v,shape,base):
    origin,ipd=eye_frame(v)
    q=v['p'].astype('d')*1000-origin
    skin=q[(v['rgba'][:,3]==1)&(q[:,0]>-.25)&(q[:,0]<110)&(q[:,2]>-160)&(q[:,2]<52)]
    pad=skin[(skin[:,1]>-16)&(skin[:,2]<-40)]
    menton=pad[pad[:,2].argmin()]
    H=-menton[2]/119.;W=shape.m.breadth/149.79
    chin=pad[(pad[:,2]<-96*H)&(pad[:,0]<4.)]
    tip=skin[(skin[:,0]<5)&(skin[:,2]<-12)&(skin[:,2]>-56*H)]
    tip=tip[tip[:,1].argmax()]
    nose=tip[2];f=shape.detail
    mouth=shape.eye-origin[2]-shape.m.mouthZ-f.stomionDrop
    width=.5*(shape.m.mouth+f.oralSpan)
    spots=dict(angle=[56*W,-66*W,-78*H],border=[52*W,-31*W,-94*H],
        masseter=[57*W,-46*W,-70*H],chin=[17*W,16*W,-105*H],
        throat=[5,-21*W,-112*H],neck=[44*W,-75*W,-130*H],
        radix=[0,23,2],dorsum=[0,34,nose*.57],sidewall=[9,22,nose*.69],
        ala=[12.5,27,nose-3],groove=[16.5,22,nose-3.5],base=[13.,20,nose-6],
        column=[0,31,nose-9],oral=[9,24,mouth],corners=[width,18,mouth+f.cornerLift],
        bow=[5,24,mouth+5],upper=[11,24,mouth+3],lower=[8,24,mouth-4],
        roll=[11,22,mouth-6],philtrum=[0,23,(nose-9+mouth+5)/2],stomion=[0,23,mouth],
        sulcus=[0,18,.5*(mouth+menton[2])+.06*(-menton[2])])
    marks=dict(base)
    marks.update({key:(skin[j]+origin).tolist() for key,j in zip(spots,cKDTree(skin).query(list(spots.values()))[1])})
    marks['menton']=(menton+origin).tolist()
    marks['pogonion']=(chin[chin[:,1].argmax()]+origin).tolist()
    marks['tip']=(tip+origin).tolist()
    marks['fissure']=np.mean([base['rim'],base['lowerRim']],axis=0).tolist()
    marks['socket']=marks['fissure']
    marks['ridge']=base['body']
    marks['glabella']=[0.,*base['head'][1:]]
    return dict(origin=origin.tolist(),ipd=ipd,marks=marks)
