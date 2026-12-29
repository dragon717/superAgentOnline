"""Native landmarks on the approved three-view study sheets, in pixels."""
from dataclasses import dataclass
import numpy as np
from scipy.ndimage import gaussian_filter1d
from atelier import Z
from portrait import surface_depth
from likeness import STUDIES

@dataclass(frozen=True)
class Plate:
    # Landmarks on native 2172 x 724 art: mid-eye x, oblique pupils x,
    # near eye y, profile crown/eye/bridge/tip/upper seam/chin, tip x,
    # width of the nose, mouth parting and vermilion heights in pixels.
    cx: float
    oblique: tuple
    profile: tuple
    tip_x: int
    ala: int
    mouth: tuple
    # Frontal x from centre and y from the top for each half brow.
    brow: tuple
    # Frontal cheek (+z) to jaw half-widths below the temple (missing hair/ear).
    jaw: tuple

PLATES=(
    Plate(373,(1112,1247,339),(57,340,350,428,492,590),2046,80,(63,18,22,11),
          (31,99,143,307,285,296,18),(172,163,150,139,118,94,66,39)),
    Plate(379,(1164,1258,342),(113,340,343,407,465,543),2046,66,(53,16,21,7),
          (25,87,118,310,296,310,17),(145,137,126,117,104,82,58,36)),
    Plate(375,(1131,1228,365),(121,365,369,441,499,579),2005,61,(46,16,22,3),
          (26,83,126,334,319,330,15),(153,143,133,124,109,85,61,35)),
    Plate(383,(1119,1234,302),(64,302,309,383,448,539),2066,70,(54,17,24,1),
          (22,89,126,277,256,266,21),(149,140,134,127,116,93,68,44)),
    Plate(383,(944,1054,297),(79,294,300,374,431,521),1581,62,(49,14,19,0),
          (23,93,120,282,264,269,19),(140,133,124,117,109,90,65,38)),
    Plate(393,(1109,1212,323),(79,322,333,401,457,543),1986,56,(48,12,19,3),
          (22,89,131,293,279,291,18),(149,138,125,117,105,81,55,34)),
    Plate(386,(1127,1244,299),(67,300,307,385,450,544),2025,66,(50,14,21,0),
          (17,88,126,286,268,269,15),(145,134,124,117,109,89,64,42)),
    Plate(405,(1107,1208,310),(72,309,317,388,448,537),2029,58,(48,14,20,1),
          (22,91,120,287,269,278,17),(145,135,122,113,103,82,59,40)),
)
def view_specs(i, strict=False):
    # Native framing, including the actual amount of headroom in each study.
    a=PLATES[i];s=STUDIES[i]
    x0,x1,ey=a.oblique
    sign=-1 if i==4 else 1
    phi=45 if strict else np.degrees(np.arccos(np.clip((x1-x0)/s.pupils,.68,.88)))
    # Orthographic horizontal coordinate is -x cos(yaw) + y sin(yaw).
    scale=s.mm
    angle=sign*phi
    eyeproj=np.sin(np.radians(angle))*14.
    sx=(x0+x1)*.5-724
    tip=a.tip_x-1448
    cy=0.
    return [(0,np.array([(a.cx-362)*scale,cy,(s.eye-362)*scale]),724*scale),
            (angle,np.array([-np.cos(np.radians(angle)),np.sin(np.radians(angle)),0.])*
             (eyeproj+(362-sx)*scale)+Z*((ey-362)*scale),724*scale),
            (sign*90,np.array([0.,s.projection+sign*(362-tip)*scale,(a.profile[1]-362)*scale]),724*scale)]

def lip_guide(s,skin,f):
    # A crease measured *on the actual tied lip rows*. Its middle can move
    # independently of the corners when the cheek lifts.
    depth=surface_depth(skin-Z*s.z(s.lip),f,16,34,9,9)
    x=np.linspace(-34.,34.,depth.shape[1])
    local=depth[144-52:144+83]
    z=gaussian_filter1d(np.clip(local,3.,36.).argmin(0).astype(float)-52.,5.1)/16
    return x,z
