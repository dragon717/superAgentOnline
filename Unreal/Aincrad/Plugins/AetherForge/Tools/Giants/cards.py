"""Metric AF cards. Forward X, left Y and vertical Z. Keep anchor precision
until writing the actual game and scale-room buffers."""
from dataclasses import dataclass

@dataclass(frozen=True)
class Quadruped:
    seed: int
    spacing: float
    bounds: tuple
    front: tuple
    rear: tuple
    offset: tuple
    skull: tuple
    shoulder_window: float
    tail: tuple
    trunk: tuple

    def leg(self,index):
        if not 0 <= index < 4:
            raise ValueError('Expected one of four supports')
        side=-1 if index%2 else 1
        return tuple((x-side*lead,y*side,z) for (x,y,z),lead in
                     zip(self.front if index<2 else self.rear,self.offset,strict=True))

# Each volume is (centre, radii, junction radius, pitch, optional exponent).
# Limb and collision landmarks are calculated from the same four supports.
CARDS={
    'A':Quadruped(351,.112,((-20,-10,-1.2),(19.,10,18.3)),
        ((7.16,5.25,10.52),(6.64,5.7,7.04),(9.10,5.77,3.33),(10.01,5.93,0.)),
        ((-10.27,4.86,9.89),(-10.02,5.12,6.76),(-13.18,5.11,3.16),(-13.15,5.29,0.)),
        (0.,0.,0.,0.),(16.34,0,11.42),.71,(10.4,14.),(
            ((-1.,0,9.45),(14.54,6.82,4.91),1.63,0,2.25),
            ((1.78,0,9.46),(11.62,6.75,4.93),1.26,0,None),
            ((-10.2,0,9.07),(5.53,5.92,4.72),1.52,0,None),
            ((7.27,0,10.16),(5.76,6.41,4.71),1.43,0,None),
            ((11.31,0,10.58),(5.22,4.32,3.53),1.08,-.057,None),
            ((11.32,0,9.42),(4.56,3.82,2.61),.86,0,None))),
    'B':Quadruped(716,.081,((-12,-8,-1),(10.6,8,12.8)),
        ((3.48,3.11,7.39),(2.46,3.51,5.11),(4.73,3.77,2.05),(5.57,4.05,0.)),
        ((-5.52,2.76,6.58),(-4.15,3.19,4.39),(-7.43,3.38,2.34),(-7.43,3.65,0.)),
        (0.,.19,.72,.96),(7.61,0,7.27),.52,(5.68,15.5),(
            ((-.69,0,6.72),(8.62,3.45,2.63),1.05,0,None),
            ((3.53,0,6.49),(3.58,3.63,3.23),.88,0,None),
            ((-4.94,0,6.61),(3.76,3.16,2.53),.91,0,None),
            ((-1.47,0,6.06),(4.86,3.13,2.01),.92,0,None),
            ((6.18,0,6.91),(3.47,3.19,2.79),.91,.078,None),
            ((3.42,0,4.81),(2.54,2.39,1.36),.67,0,None)))
}
