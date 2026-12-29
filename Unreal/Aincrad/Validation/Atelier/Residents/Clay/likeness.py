"""Design measurements for AF on the resident frontal reference sheets."""
from dataclasses import dataclass

@dataclass(frozen=True)
class Study:
    # Measured in the frontal panel of HeadStudies/Bare (pixels, 2172 x 724).
    top: int
    eye: int
    nose: int     # apex
    base: int     # columella
    lip: int      # closed seam
    chin: int
    breadth: int  # across the parietals
    pupils: int
    fissure: int
    mouth: int
    # Calibrated to the resident's existing stature and the two other views.
    height: float
    depth: float  # nose apex to occiput
    projection: float  # nasal tip (+Y) relative to eye pivot
    jaw: float    # half breadth by the mandibular angle
    cheek: float  # anterior cheek pad
    mentum: float # anterior projection
    lip_y: float
    ear: float    # outer extent
    neck: float   # half width
    iris: float
    tilt: float   # outer corner lift adjustment
    opening: float
    @property
    def mm(self):
        return self.height/(self.chin-self.top)
    def z(self, pixel):
        return (self.eye-pixel)*self.mm

STUDIES = (
    Study(55,338,428,456,493,588,364,156,77,126,204,189,36.0,52.5,3.8,17.3,25.0,79.5,41,6.10, .2,.89),
    Study(113,342,408,435,471,548,308,128,64,105,198,188,34.9,54.4,4.9,17.9,25.6,78.5,40,6.28,-.8,1.04),
    Study(112,365,439,467,503,583,329,135,67,91,209,192,36.8,51.2,3.1,16.5,25.1,80,39,6.02,.6,.90),
    Study(66,302,383,409,447,539,314,138,67,109,214,203,39.1,57.4,2.6,20.0,26.9,82,46,5.76,1.5,.86),
    Study(82,299,377,398,436,526,286,134,68,98,222,210,39.5,57.8,2.5,19.5,25.4,85,54,6.13,-.3,.79),
    Study(78,322,401,425,460,548,319,140,68,96,215,200,36.9,53.8,4.3,16.4,24.5,83,47,6.70,-1.,.91),
    Study(68,299,389,408,450,544,310,138,67,100,230,212,40.6,57.4,2.1,18.3,25.6,85.7,54,6.08,1.1,.72),
    Study(68,310,390,414,451,537,312,129,68,96,222,207,38.0,54.8,2.8,16.8,25.0,82.5,47,6.04,.1,.74),
)
