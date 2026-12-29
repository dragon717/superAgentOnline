"""Export the exact neutral joint locations and fang endpoints to UE."""
from finish import register
from anatomy import stance
from forms import *
def axes():
    out=['#pragma once','#include "Spatial/Space.h"','// Neutral anchor coordinates baked from the two finished sculptures. Metres.','namespace ain::tide::rig {']
    def v(p):return '{'+','.join(f'{c:.8f}' for c in p)+'}'
    out+=['inline constexpr V leg[2][4][4]={']
    tips=[]
    for k in 'AB':
        out.append('{')
        for j in range(4):
            coords=register(np.vstack(stance(k,j)),k)
            out.append('{'+','.join(v(q) for q in coords)+'},')
        out.append('},')
        data=np.load(ROOT/'versions'/(k+'-full.npz'))
        for j,part in enumerate(data['parts']):
            if part[0].startswith('04 ') and part[1]=='tusk':
                a=data['v'+str(j)];tips.append(a[np.argmax(a[:,0])]);break
    out+=['};','inline constexpr V hornTip[2]={'+','.join(v(p) for p in tips)+'};',"inline constexpr V skull[2]={"+",".join("{"+",".join(map(str,CARDS[k].skull))+"}" for k in "AB")+"};",'}']
    (ROOT/'BindPoints.h').write_text('\n'.join(out)+'\n')
if __name__=='__main__':axes()
