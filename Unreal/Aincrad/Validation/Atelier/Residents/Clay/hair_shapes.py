"""Hand-set clumps for the eight resident clay studies. Coordinates are local mm."""
import numpy as np
from hair_sculpt import Sculpt, CENTRE
from atelier import PI,X,Y,Z,unit,norm,polar,spline,ramp,mix,bell
from surfaces import torus, tube, ellipsoid, shell, axes, section

def gathered(h,knot):
    # A closed procession of roots, each following a curved route from
    # the actual hairline to the same tie. Leave ears and temples free.
    rng=h.rng;end=np.array(knot,float)
    guide=unit(end-CENTRE)
    n=40
    for j in range(n):
        angle=(j+.03+rng.uniform(-.32,.32))*2*PI/n-PI
        sg=1 if angle>=0 else -1
        if abs(angle)<1.51:continue
        t=h.line(angle)-rng.uniform(.007,.057)
        root=h.point(angle,t)
        u=unit(root-CENTRE)
        wedge=unit(u-guide*(u@guide))
        turn=.17*np.sin(angle)*rng.uniform(.53,1.29)+.085*np.sin(4.*angle)
        path=[root]
        # Draw the top roots sideways into a winding hair part, rather than
        # carrying the fringe straight over the scalp.
        tilt=ramp(.83,.18,abs(angle))
        turn+=sg*.32*tilt
        factor=.5+.5*np.cos(angle)
        height=rng.uniform(6.8,12.8)-tilt*4.
        for k in [.16,.35,.52,.72,.875]:
            pathdir=unit(mix(u,guide,k)+np.sin(k*PI)*(X*turn+Z*(-.052+.071*factor)))
            q=h.seat(CENTRE+pathdir,height*np.sin(k*PI)**.49+3.)
            path.append(mix(q,end+wedge*17,ramp(.57,1.,k)*.68))
        path.append(end+wedge*rng.uniform(6.,14.))
        path.append(end+guide*7+wedge*7)
        power=(6.5+7.*np.sin(t))*(1.-.39*tilt)
        w=power*rng.uniform(.77,1.13);depth=rng.uniform(2.9,4.96)
        if abs(angle)<.53:continue
        h.stroke('Hair.Gather',path,w,depth,
            profile=[.08,.68,1.,1.,.96,.84,.68,.53,.28],follow=.79,clear=3.,roll=sg*.32,
            split=1 if j%6==0 else 0)
    # Tension lines which start behind the ear rise towards the knot.
    for sg in [-1,1]:
        for j in range(5):
            a=sg*(1.66+.167*j);t=h.line(a)-.076
            path=[h.point(a,t),h.point(a+sg*.31,t-.16,10.),h.point(a+sg*.47,t-.31,14.),
                  h.seat([sg*(49.-j*4.),-157,26+j*4],14),end+[sg*(8-j),1,-11],end]
            h.stroke('Hair.Tucks',path,5.+.27*j,2.7,follow=.71,clear=5.,roll=sg*.4)

def temple(h,side,points,width,thick,split=1):
    h.stroke('Hair.Temple',np.array(points)*[side,1,1],width,thick,pole=[side,.65,0],
             roll=.65*side,follow=.43,clear=3.,split=split)

def loose(h,points,w=.8,pole=Y,plant=True,key='Hair.Flyaways'):
    h.stroke(key,points,w,w*.56,pole=pole,plant=plant,
             profile=[.26,.89,1.,.84,.58,.34,.12,.026],fine=w<1.6,steps=49)

def wrap(h,knot,normal,radius):
    axis=unit(np.array(normal,dtype=float))
    for j in [-1.,0,1.]:
        torus(h.model,'Hair.Binding',h.world(knot+axis*j*3.2),axis,radius+j*.7,
              2.87,ellip=.94,steps=62,cols=12)

def courier(h):
    pivot=np.array([20.,-142.,97.])
    gathered(h,pivot)
    parted(h,-8,pivot)
    rng=h.rng
    comb_part(h,-8,pivot)
    # Thin, open forelock that bows over the brow and separates in front.
    for q,w,d in [
        ([[-8,4,72],[5,24,79],[17,34,63],[20,33,42],[12,30,24],[4,28,16]],2.56,1.19),
        ([[-6,5,64],[-20,21,79],[-28,33,57],[-26,33,38],[-14,31,23],[1,28,17]],1.38,.78),
        ([[3,2,69],[22,26,77],[43,32,59],[50,20,29],[55,12,6],[61,12,-12]],5.2,2.74),
        ([[-20,0,70],[-42,19,66],[-56,18,45],[-62,11,18],[-57,11,-11],[-65,6,-37]],4.36,2.1)]:
        h.stroke('Hair.Fringe',q,w,d,follow=.43,roll=.59,split=1)
    for j in range(5):
        s=rng.uniform(-4,5)
        loose(h,[[-6+s,2,72],[-16+s,25,78],[-26+s,35,55],[-22+s,33,32],
                 [-10+s,29,19],[4+s,27.,17.]],.31+.125*j)
    for sg in [1.,-1.]:
        loose(h,[[sg*48,-24.,44.],[sg*61,10.,32.],[sg*65,8.,2.],
                 [sg*70,-4.,-26.],[sg*78,-13.,-55.],[sg*72,-9.,-79.]],.65)
        loose(h,[[sg*59,-33.,45.],[sg*75,2.,36.],[sg*78,-4.,15.],
                 [sg*73,-17.,-6.],[sg*66,-12.,-24.]],.48)
    # A full rising arch and cascading, interleaved tails. The bend propagates
    # down the bundle. Tips divide at different heights and swing back inward.
    axis=[.29,-.77,.57]
    wrap(h,pivot,axis,18.)
    for j in range(29):
        a=j*2.39996
        r=np.sqrt((j+.4)/29)
        u,b=np.cos(a)*r,np.sin(a)*r
        twist=rng.uniform(-1,1)
        x0=15*u;z0=13*b
        tail=np.array([[13+x0,-115.+5*b,76+z0],
             [20+x0,-143.+6*b,97+z0],
             [32+22*u,-168.+7*b,125+16*b],
             [52+31*u,-191.+17*b,125+21*b+7*twist],
             [66+35*u,-199.+31*b,91+9*twist],
             [78+33*u+9*twist,-201.+36*b,39+12*twist],
             [89+38*u-5*twist,-193.+36*b,-13+15*twist],
             [106+38*u-9*twist,-194.+31*b,-62+21*twist],
             [117+32*u+5*twist,-185.+28*b,-102+21*twist],
             [111+26*u+18*twist,-185.+31*b,-133+20*twist],
             [112+34*u+22*twist,-192.+26*b,-152+23*twist]])
        # Off-centre swing and a second outward wave at the lower third.
        tail[2:6,1]+=np.array([3.,3.,11.,10.])
        tail[2:6,2]+=np.array([3.,3.,6.,4.])*b
        # The inner length falls almost straight. The outside separates
        # in three staggered waves of different phase and reach.
        angle=(j%4)*1.31+rng.uniform(-.47,.47)
        tt=np.linspace(0.,1.,len(tail))
        tail[:,0]+=ramp(.18,.55,tt)*(14.*np.cos(11.4*tt+angle)-4.)
        tail[:,1]+=ramp(.12,.52,tt)*14.*np.sin(10.6*tt+angle)
        tail[:,2]+=ramp(.4,1.,tt)*(rng.uniform(-23,17)+11*u)
        if j in (1,5,10,16,24):
            tail[5:,0]+=np.array([4.,12.,21.,18.,2.,-10.])
            tail[5:,2]+=np.linspace(1.,45.,6)
        if j in (3,7,13,21):
            tail[4:,1]-=np.array([9.,17.,19.,10.,4.,-8.,-19.])
        tail[2:6,0]+=np.array([-3.,-2.,-6.,-6.])
        tail[7:10,0]+=np.array([4.,-6.,-9.])*twist
        phase=rng.uniform(0.,2*PI)
        t=np.linspace(0,1,len(tail))
        tail[:,0]+=np.sin(t*14.+phase)*t*12.
        tail[:,1]+=np.cos(t*13.+phase)*t*14.
        h.stroke('Hair.Cascade',tail,rng.uniform(9.7,16.1),rng.uniform(6.8,12.2),
            pole=[u,.5+b,.7],roll=[0.,.39*twist,1.3*twist,2.65*twist],
            profile=[.27,.53,.94,1.,.88,.78,.74,.56,.39,.17,.009],
            follow=0.,split=2 if j%3==0 else 1,steps=110)
    for j in range(8):
        a=j*2.4;u,b=np.cos(a),np.sin(a)
        q=[[18+u*8,-140.+b*5,97+7*b],[34+u*28,-165.+b*12,132+18*b],
           [53+u*31,-191+12*b,129+14*b],[74+u*37,-197+28*b,87+14*u],
           [84+u*38,-193+b*33,44.+20*u],[81+u*32,-186+b*27,-12+18*u],
           [112+u*41,-183+b*28,-54.+18*b],[120+u*30,-165+b*21,-95+25*u]]
        loose(h,q,rng.uniform(.39,1.12),[1,.1,0],False)
    # Fine sweeps beside the ear complete the open negative shape beside
    # the brow, remaining outside the exposed line of sight.
    for sg in (1,-1):
        for j in range(3):
            off=j*4.
            q=[[sg*41,-11.,55.],[sg*(49.+off),13.,52.-off*.3],
               [sg*(53.+off),14.,28.-off],[sg*(64.+.8*off),-9.-off,13.-off],
               [sg*(66.+.51*off),-37.-off,3.-off],[sg*59,-69.,5.-off]]
            h.stroke('Hair.Sideburn',q,4.85-j*.55,2.82-j*.24,follow=.85,
                     pole=[sg*.6,1.,0.],roll=sg*.54,split=1)
        for j in range(6):
            d=rng.uniform(-4.,5.)
            q=[[sg*51,-19.,42.],[sg*(65+d),3.,23.],[sg*(72+d),-15.,-2.],
               [sg*(63+d),-16.,-21.],[sg*(70+d),-12.,-38.],[sg*(75+d),-26.,-58.+2*d]]
            loose(h,q,rng.uniform(.20,.53),[sg,.6,0])
    for j in range(4):
        k=[.0,.36,.72,1.][j]
        q=[[23+7*k,-142,96],[39+25*k,-168,141.-8*k],
            [70+29*k,-183.-12*k,119.+17*k],[79+25*k,-206.,76.+10*k],
            [92+17*k,-190.,44.-12*k],[98+10*k,-179.,35.-14*k]]
        loose(h,q,rng.uniform(.31,1.07),Y,False)
    # Two thin tails of cloth indicate the fastening. No ornaments baked
    # into the hairstyle. The full tie and drape are independently hideable.
    for j,points in enumerate([
        [[25,-142,99],[53,-142,93],[82,-138,76],[133,-132,59],[172,-120,48],[193,-113,13]],
        [[30,-142,98],[53,-149,85],[78,-146,56],[122,-136,21],[158,-133,-23],[178,-126,-66],[162,-118,-95]]]):
        path=spline(points,65)
        t=np.linspace(0.,1.,len(path))
        w,d,_=axes(path,Y,[.5,.08,-.28,.14,.6] if not j else [-.3,.16,.51,-.25,-.84])
        u=np.linspace(-1,1,11)
        width=section([5.,8.,9.6,10.,9.3,.3],len(t))
        surf=path[:,None]+w[:,None]*(width[:,None]*u)[...,None]+d[:,None]*(1.45*u*u-.65*np.sin(PI*u))[None,:,None]
        shell(h.model,'Hair.Ribbon',h.world(surf),.74,front=Y)

def style(i,*,surface):
    h=Sculpt(i,surface=surface)
    h.foundation()
    {0:potter,1:courier,2:apothecary,3:scout,4:cropped,5:cropped,6:cropped,7:bard}[i](h)
    return h

def parted(h,part,knot):
    from hair_sculpt import bank
    # Eight stations follow the flow. The first few start at the temple.
    # Subsequent roots trace the hairline up and over the crown.
    knot=np.asarray(knot,float)
    for sg in [1,-1]:
        def row(*pts):
            r=np.asarray(pts,float)
            r[:,0]*=sg
            return r
        rails=np.array([
          row([65,-54,23],[68,-64,20],[70,-73,17],[66,-99,14],[54,-126,18],[41,-141,36],[25,-145,66],[15,-136,83]),
          row([58,-37,39],[68,-36,37],[71,-51,29],[73,-80,23],[68,-107,26],[53,-133,42],[36,-145,69],[19,-134,86]),
          row([46,-8,49],[55,8,52],[67,-9,40],[78,-41,32],[75,-81,30],[66,-115,48],[45,-136,73],[21,-136,91]),
          row([26,3,56],[36,20,62],[57,17,53],[73,-4,43],[80,-42,34],[74,-91,46],[58,-124,72],[22,-136,94]),
          row([6,8,63],[14,24,76],[41,26,69],[62,15,54],[76,-15,48],[79,-71,54],[62,-112,77],[23,-134,95]),
          row([2,6,65],[8,21,84],[24,28,89],[51,23,77],[68,0,64],[73,-48,68],[61,-102,86],[22,-131,99]),
          row([2,-9,84],[8,1,96],[24,10,101],[43,3,98],[59,-15,87],[67,-57,84],[55,-102,94],[21,-130,101]),
          row([2,-26,96],[7,-21,105],[22,-15,111],[36,-18,113],[49,-38,109],[54,-68,102],[45,-105,103],[18,-128,105]),
          row([1,-48,104],[6,-49,111],[18,-47,116],[28,-51,117],[34,-65,113],[35,-84,111],[30,-109,109],[14,-128,105]),
          row([1,-76,107],[5,-77,113],[11,-78,115],[16,-84,116],[20,-91,114],[21,-104,112],[18,-118,109],[11,-129,105]),
          row([0,-101,102],[2,-104,106],[4,-106,109],[6,-110,110],[8,-114,110],[9,-119,108],[8,-124,106],[6,-128,104])])
        # A slight common sidestep is enough to avoid a centre mirror.
        for j in range(len(rails)):
            r=j/(len(rails)-1)
            rails[j,:,0]+=np.array([part,part,part,part*.68,part*.33,0,0,0])*ramp(.1,.43,r)*ramp(1.1,.45,r)
            rails[j,:,0]+=np.array([0,0,0,.018,.05,.15,.38,.94])*knot[0]
            rails[j,:,2]+=np.array([0.,2.,5.,5.,3.,2.,0,0])*np.sin(j*1.36+sg)
            if j>=8:rails[j,0:2,0]+=np.array([1.,.8])*knot[0]*ramp(7.,11.,j)
        heights=[
          [-1.4,1.,1.6,2.2,2.,3.,4.,4.6],
          [-1.4,4.7,7.,8.1,7.,7.,9.,10.],
          [-1.4,7.,10.,10.8,11.,10.,13.,13.],
          [-1.4,10.,15.,13.,13.,14.,14.,14.],
          [-1.4,12.,18.,16.,14.,16.,13.,14.],
          [-1.4,14.,21.,21.,19.,17.,14.,13.],
          [-1.4,14.,21.,20.,19.,16.,14.,13.],
          [-1.4,12.,17.,18.,16.,15.,14.,12.],
          [-1.4,10.,14.,15.,15.,13.,11.,10.],
          [-1.4,8.,11.,12.,12.,11.,9.,8.],
          [-1.4,1.,4.,5.,7.,7.,6.,5.]]
        path=bank(h,'Hair.Parted',rails,heights,
                  [1.3,.91,1.24,.58,1.39,.74,1.63,.91,.72,1.26,.89,1.38,1.0,.64],
                  phase=(.4 if sg>0 else 2.7))
        for j in range(15):
            middle=(j+.46)/15.
            if j==0:continue
            bias=middle+h.rng.uniform(-.017,.017)
            T=np.linspace(0,1,90)
            lift=-2.8+4.6*np.sin(PI*T)**.68
            q=path(bias,0.,h.rng.uniform(.83,1.),h.rng.uniform(-.065,.064),lift)
            w=h.rng.uniform(1.74,4.02)
            h.stroke('Hair.Accents',q[::4],w,w*.47,plant=False,pole=unit(q[2]-CENTRE),
                     profile=[.06,.73,1.,.85,.68,.32,.13,.012],roll=-.21*sg,steps=66)
        for j in range(15):
            T=np.linspace(0,1,90)
            offset=-1.8+np.sin(PI*T)*h.rng.uniform(3.,9.)
            q=path(h.rng.uniform(.16,.86),.018,h.rng.uniform(.61,.96),.044*sg,offset)
            loose(h,q[::5],h.rng.uniform(.36,.91),unit(q[2]-CENTRE),False)
        # An open gesture held in front of the temple, tensioned behind it.
        for j,f in enumerate([.07,.89]):
            q=[[part+sg*5.,7.-18.*f,68.+18*f],
               [part+sg*(17.+12*f),25.-12*f,87.+15*f],[part+sg*(41.+11*f),31.-37.*f,73.+18*f],
               [sg*(61.+9*f),18.-44.*f,38.+32*f],[sg*(78.+6*f),-29.-43.*f,14.+35*f],
               [sg*(79.-7*f),-94.-8*f,36.+18*f],[sg*46.,-134.,65.],knot]
            h.stroke('Hair.Sweep',q,5.6+1.2*f,2.26+.87*f,roll=sg*.52,
                     pole=[0,1,.8],follow=.77,clear=7.,split=1)
        for j in range(3):
            k=j*4
            q=[[48,-21,54],[56+k,11.,51.-k],[58+k,16,25.-k],
               [62.+k,7.,-2.-k],[59.+k,4.,-22.-k],[49.+k,12.,-40.-k]]
            temple(h,sg,q,4.-j*.82,1.87-j*.33,1)
        for j in range(4):
            d=h.rng.uniform(-7.,5.)
            loose(h,[[sg*41,-15.,51.],[sg*(63+d),11.,45.],[sg*(75+d),2.,11.],
                     [sg*(76+d),-14.,-17.],[sg*(72+d),-15.,-51.],[sg*(61+d),-2.,-78.+d]],.34+j*.18)
        for j in range(3):
            q=[[sg*45.,-102.,-15.],[sg*(53.-j*3),-122.,-31.],[sg*(54.-j*7),-126.,-56.],
               [sg*(48.+j*4),-102.,-73.],[sg*55.,-82.,-83.]]
            loose(h,q,.98-j*.23,[sg,.1,0])

def comb_part(h,part,knot):
    r=h.rng
    for sg in (1,-1):
        # Follow one side of the part along the crown. These arches grow
        # out of the part and turn back towards the elastic, not across it.
        for j in range(11):
            f=(j+.32)/11
            sx=part*(1-f)+knot[0]*f*.55+sg*r.uniform(.7,3.5)
            y=8.-108.*f
            root=h.seat([sx,y,70+f*45.])
            mid=h.seat(root+[sg*13.,-13.,8.],13.5+r.uniform(-2.,3.))
            bend=h.seat(mid+[sg*(16.-7*f),-19.,7.],18.9+r.uniform(-3,3))
            near=h.seat(bend+[sg*(9.-8*f),-36.,-7.],14.5)
            q=[root,mid,bend,near,knot+[sg*(8+16*(1-f)),6,7],knot]
            if j>8:q=[root,mid,bend,knot+[sg*9,8,8],knot]
            h.stroke('Hair.Crest',q,r.uniform(4.3,8.1),r.uniform(2.,4.1),
                     pole=unit(root-CENTRE),roll=sg*.75,steps=46,profile=[.17,.81,.99,.73,.39,.16,.006])
        # Just behind the crest, the part is lost in swept-back lengths.
        # Anchor on the far bank and follow the surface up into the whorl.
        for j in range(5):
            f=(j+.65)/5
            v=r.uniform(-1.,1.)
            q=[[part+sg*6.,-22.-49*f,76.+18*f],
               [part+sg*(5.+6*f),-35.-40*f,104.+6*f],
               [part+sg*(9.+12*f),-56.-28*f,123.+4*v],
               [13.+sg*(15.+8*f),-88.-17*f,118.+4*v],
               knot+[sg*10.,12.,16.+2*v],knot]
            h.stroke('Hair.Whorl',q,8.+2.4*v,4.1+v,pole=Z,follow=.56,clear=4.,
                    profile=[.05,.8,1.,.92,.69,.38,.02],roll=-sg*.38)
        for j in range(5):
            k=r.uniform(-1.,1.);u=j/4
            q=[[sg*54,-25.,39.],[sg*67,-18.,28.+k*3.],
               [sg*73.,-42.,21.+u*10],[sg*77.,-73.,18.+u*9],
               [sg*66.,-100.,24.+u*11.],[sg*44.,-128.,50.+u*10.],knot]
            h.stroke('Hair.EarFan',q,7.5+1.2*k,3.55+.55*k,pole=[sg,.3,.1],
                roll=.42*sg,follow=.93,clear=2.8+u*.9,split=j==4)
        # A small lifted secondary wave bridges the forelock and crown.
        for j in range(5):
            f=(j+.15)/5.
            q=[[part+sg*4.,5.-15*f,68.+12*f],
               [part+sg*(12+8*f),23.-20*f,87.+11*f],
               [part+sg*(31+8*f),21.-25*f,93.+12*f],
               [part+sg*(58+7*f),8.-39*f,79.+11*f],
               [sg*(69+6*f),-29.-30*f,61.+9*f],
               [sg*68,-81.,55.+11*f],[sg*47,-120.,73.],knot]
            h.stroke('Hair.Overhang',q,5.+1.62*f,2.38+1.2*f,roll=sg*.54,follow=.81,clear=4.,split=1)
        for j in range(6):
            v=r.uniform(-4.,4.)
            q=[[part+sg*6,3,68.],[part+sg*21.,26.,86.+v],
               [part+sg*(38+v),36.,68.+2*v],[sg*(49.+v),27.,41.+v],
               [sg*(55.+v),14.,19.+v],[sg*(63.+v),-4.,-4.+3*v]]
            h.stroke('Hair.Hairline',q,3.1+.55*j,1.34+.12*j,follow=.64,
                     pole=[0,1,.55],roll=sg*.38,split=j%3==0)
        for j in range(6):
            f=j/5.
            k=r.uniform(-3,3)
            q=[[sg*50.,-28.,44.],[sg*(62.+k),-8.+9*f,38.+k],
               [sg*(73.+k),-28.,16.+k-8*f],[sg*(80.+k),-65.,11.+k+7*f],
               [sg*71.,-95.,22.+k+6*f],[sg*49.,-121.,61.+k]]
            h.stroke('Hair.Earline',q,4.2,2.6,pole=[sg,.54,.3],roll=sg*.66,follow=.91,clear=2.,split=j==3)

def potter(h):
    """An oblique chin-length bob. The near side follows a cheek sweep,
    the other side tucks over the ear. Back ends curve in at the nape."""
    rng=h.rng
    # Underturn: higher roots in the back and a progressively shorter hem.
    for j in range(25):
        a=1.11+j*(2*PI-2.22)/24+rng.uniform(-.046,.046)
        d=polar(a);across=polar(a+PI*.5)
        f=abs(np.sin(a))
        tip=-97.+rng.uniform(-9,8)-8*f
        shift=rng.uniform(-7,7)
        def point(radius,z,swipe):
            return [0,-66,z]+d*radius+across*swipe
        q=[h.point(a,.77),h.point(a,1.24,9),
           point(87.+(1-f)*5.,14,shift),point(89.+(1-f)*7.,-29,shift+3),
           point(80.,-69,shift+5),point(62.,tip+8,shift+8),point(49.,tip,shift+14)]
        h.stroke('Hair.Underturn',q,rng.uniform(9.,16.),rng.uniform(4.8,8.6),
                 follow=.47,clear=3.,pole=d,roll=rng.uniform(-.6,.6),split=1)
    # Long continuous locks from the off-centre part. The top and the
    # underside belong to the same stroke. A few tips turn out against it.
    for side in (1.,-1.):
        for j in range(16):
            f=j/15
            a=side*(.97+2.16*f)
            d=polar(a);across=polar(a+1.57)
            k=rng.uniform(-1,1)
            root=[-19.+19*f+2*side,5.-111*f,71.+43.*np.sin(f*2.31)]
            arc=[-17.+side*(19+8*f)+21*f,23.-143*f,96.+27.*np.sin(f*PI)+6.*k]
            high=h.point(a*.82,.76,14.+5*np.sin(PI*f)+k*4)
            crown=h.point(a*.94,1.10,16.+3*np.sin(PI*f)+k*5)
            body=h.point(a,1.48,15.+4*k)
            if side<0 and f<.22:body[1]-=27.
            if side>0 and f<.26:
                body[1]-=36.;body[0]-=9.
                crown[1]-=24.;crown[0]-=7.
            if j<6:
                high[2]-=10.;arc[2]-=12.
            back=1.-abs(np.sin(a))
            bottom=[0.,-67.,-30.+8*k]+d*(100.+k*5+back*4)+across*8*side
            fall=[0.,-67.,-74.+10*k]+d*(88.+k*8)+across*(5+9*k)*side
            tip=[0.,-64.,-104.+k*12]+d*(51.+10*k)+across*(-12.+5*k)*side
            if j in (3,8,11,14):
                tip+=d*17.;tip[2]+=9
            q=[root,arc,high,crown,body,bottom,fall,tip]
            h.stroke('Hair.Bob',q,rng.uniform(10.4,16.9),rng.uniform(4.3,7.8),follow=.67,
                     clear=6.7,pole=[.21*side,.69,1],roll=[-.17,.2*side,.56*side+.46*k],
                     profile=[.04,.86,.96,1.,.94,.78,.59,.44,.13,.007],split=2)
        for j in range(9):
            f=j/8
            a=side*(1.18+1.59*f)
            d=polar(a)
            root=h.point(a*.94,.51,0.)
            loose(h,[root,h.point(a,.92,21.),h.point(a,1.36,21.),
                  [0,-68,-28]+d*(104+2*np.sin(PI*f)),[0,-67,-77]+d*(92+4*np.cos(f*13)),
                  [0,-63,-103+7*np.cos(f*4)]+d*63.],.41+.28*(j%3),d)
    # Fill the crown to the nape with uninterrupted, occasionally
    # outward-flicking lengths. No part continuing down the back of the head.
    for j in range(17):
        t=(j+.5)/17.;k=rng.uniform(-1.,1.)
        x=(t-.5)*139.
        q=[[x*.37,-70.,99.],[x*.71,-97.,116.+k*6.-abs(x)*.31],
           [x*.92,-143.+.35*abs(x),88.+6*k],
           [x*1.11,-165.+.39*abs(x),42.+4*k],
           [x*1.2+6*k,-170.+.52*abs(x),-15.+9*k],
           [x*1.11+8*k,-154.+.5*abs(x),-70.+6*k],
           [x*.92+11*k,-109.+.43*abs(x),-106.+8*k]]
        h.stroke('Hair.Fall',q,rng.uniform(9.,16.),rng.uniform(4.6,7.6),pole=Z,roll=k*.58,follow=.62,clear=6.,split=1)
    # Three dominant diagonal forelocks. Only the outer brow can be
    # covered, never the centre of the eye.
    for j in range(6):
        u=j/5;v=rng.uniform(-1,1)
        q=[[-20.+u*3,8.-62*u,69.+30*u],[-2.,26.-56*u,89.+27*u+3*v],
           [26.+20*u,33.-39*u,74.+33*u+5*v],[46.+26*u,28.-27*u,30.+41*u+4*v],
           [67.+18*u,12.-33*u,-1.+35*u],[90.+6*u,-12.-41*u,-28.+32*u],
           [93.-8*u,-47.-58*u,-65.+40*u],[71.-5*u,-76.-51*u,-96.+26*u]]
        q[2][0]+=4*v;q[2][2]+=4*v;q[3][2]+=6*v;q[4][1]+=9+5*v
        q[5][0]+=4+5*v;q[5][2]+=7*v;q[6][0]+=6*v
        h.stroke('Hair.Sidesweep',q,10.2+3.4*u,4.8+1.7*u,pole=[.22,.91,.63],
                 follow=.69,clear=3.5,roll=[-.19,.46,.24,-.5],split=2)
    for j in range(7):
        f=j/6;d=rng.uniform(-3.,3.)
        q=[[-19,5.-46*f,64+38*f],[-39,13.-32*f,84+24*f],
           [-59.,8.-45*f,62+23*f],[-72.,-22.-51*f,30.+12.*f],
           [-78.-d,-69.-37*f,14.-11*f],[-84.,-101.-26*f,-26.-11*f],
           [-71.,-122.-17*f,-72.+d],[-44.,-103.,-106.]]
        h.stroke('Hair.Tucked',q,10.+1.6*d,4.5+.52*d,pole=[-.21,1,.63],
                 follow=.68,clear=3.4,roll=[.51,-.31,-.96],split=1)
    for j in range(4):
        f=j/3
        q=[[-22,4.,69.],[-6,28.,80.+7*f],[29.+11*f,37.,62.+9*f],
           [45.+17*f,28.,24.+12*f],[60.+18*f,8.,-9.+10*f],
           [76.+9*f,-21.,-26.],[84.,-57.,-24.-13*f],[78.,-95.,-10.-26*f]]
        q[1][0]+=5.*f;q[3][1]+=6.*np.sin(8*f)
        q[4][2]-=6.*np.cos(5*f)
        q[4][1]+=8*f
        q[5][0]+=7.*np.sin(4*f)
        loose(h,q,.88+1.1*f)
    for j in range(5):
        u=(j+.5)/5
        q=[[-20.,4.,69.],[-35.-9*u,18.-12*u,74.+5*u],[-49.-7*u,13.,51.+5*u],
           [-63.-4*u,-8.,23.+6*u],[-73.,-44.,7.+6*u],[-75.,-93.,-8.+11*u]]
        h.stroke('Hair.Hairline',q,5.+2*u,3.1,pole=[-.5,1.,0.],follow=.87,clear=3.3,split=1)
    for s in (1.,-1.):
        temple(h,s,[[45,-19,44],[58,10,34],[63,4,7],[58,5,-18],[49,17,-43]],3.4,1.9,2)
        for j in range(4):
            f=j/3
            loose(h,[[s*48,-12.,44.],[s*66,13,24.],[s*(76.-7*f),-2.,-7.],
                     [s*(81.+6*f),-29.,-29.-16*f],[s*71.,-17.,-68.-6*f]],.32+.19*j)
    for j in range(7):
        a=-16.+j*3.
        loose(h,[[-20.,-37.,102.],[1.,-36.,121.+j*.95],[41.,-46.,114.+a*.36],
                 [69.,-46.+a,91.+a*.37],[83.,-57.+2*a,68.]],.34+.051*j)

def drape(h,bard=False):
    """Long rear lengths lie behind the shoulders, with curved free ends."""
    rng=h.rng
    for j in range(27):
        a=1.62+j*3.04/26
        s=np.sin(a);c=np.cos(a);k=rng.uniform(-1,1)
        side=np.sign(s)
        base=-127.+c*42.
        top=[s*60.,-68.+c*49.,72.+22*np.cos(j*2.13)]
        bottom=(-409 if not bard else -486)+k*56.+35*abs(s)
        q=[top,[s*75,-103+c*55,22.+k*14],[s*86,-119+c*58,-49.+k*16.],
           [s*(87.+9*k),base-13,-106.+9*k],[s*(93.+12*k),base-38,-184.+k*26],
           [s*(89.+10*k)+5.,base-38,-255.+k*32],
           [s*(81.+19*k),base-22,-320.+k*19],[s*(70.+22*k)-9.,base-15,bottom]]
        for k0 in range(2,8):
            q[k0][0]+=np.sin(j*1.52+k0*1.83)*[0,0,4,6,10,11,16,22][k0]
            q[k0][1]+=np.cos(j*2.63+k0*2.42)*[0,0,4,8,13,10,14,24][k0]
        if bard:
            q[4][0]+=21.;q[5][0]+=27.;q[6][0]-=5.;q[7][0]-=16.
            q[4][1]-=18.;q[5][1]-=25.;q[6][1]-=47.;q[7][1]-=40.
        h.stroke('Hair.Length',q,rng.uniform(9.2,15.7),rng.uniform(4.7,8.2),pole=[s,c,.3],
                 roll=[0,.34*side,1.25*k],follow=.27,clear=4.,steps=117,split=2,
                 profile=[.16,.71,.97,1.,.9,.88,.71,.6,.42,.19,.006])

def apothecary(h):
    knot=np.array([7.,-133.,102.])
    drape(h)
    gathered(h,knot)
    parted(h,-3,knot)
    comb_part(h,-3,knot)
    # The loose hair is rooted under the bun. The overlying locks must
    # bridge the horizontal start of the lower lengths from both sides.
    for j in range(20):
        k=h.rng.uniform(-1.,1.)
        s=2*(j+.5)/20-1
        q=[[s*23.,-108.,84.],[s*52.,-139.+27*abs(s),87.+k*11],
          [s*75.,-165.+45*abs(s),52.+k*9],[s*86.,-186.+48*abs(s),14.+13*k],
          [s*93.+9*k,-194.+68*abs(s),-54.+k*24.],
          [s*96.-6*k,-199.+74*abs(s),-141.+34*k],
          [s*93.+14*k,-202.+48*abs(s),-217.+33*k],
          [s*89.+17*k,-173.+29*abs(s),-323.+38*k]]
        h.stroke('Hair.Overfall',q,h.rng.uniform(8.,15.),h.rng.uniform(4.2,7.4),pole=-Y,
                 roll=[0.,.54*s,.61*k],follow=.29,clear=4.,split=1,steps=99)
    # Inclined coil, folded over a continuous wrapped core. No open
    # whirlpool through the centre when viewing from the back.
    center=np.array([10.,-145.,112.])
    normal=unit(np.array([.08,-.78,.64]))
    a=unit(np.cross(normal,X));b=unit(np.cross(a,normal))
    wrap(h,knot,normal,25.)
    ellipsoid(h.model,'Hair.Knot',h.world(center),[39.,45.,33.],(a,b,normal),steps=54,stacks=32)
    for j in range(14):
        phase=j*2*PI/14
        t=np.linspace(0,1,19)
        v=phase+2.29*t+.12*np.sin(2*PI*t+j)
        cross=np.cos(v)[:,None]*a*42.+np.sin(v)[:,None]*b*48.
        path=center+cross*(np.sin(t*PI)**.83)[:,None]+normal*((t-.5)*68.+3*np.sin(2*v))[:,None]
        path[0]=knot
        path[-1]=center+normal*21.
        h.stroke('Hair.Chignon',path,11.+2.2*np.cos(j*4),6.9,pole=unit(path[1]-center),
                profile=[.24,.72,1.,1.,.86,.69,.2],roll=[0.,.51,1.36],
                plant=False,steps=72,split=j%4==2)
    for j in range(6):
        s=j/5.;v=np.linspace(.6+s*.62,4.45+s*.98,16)
        q=center+normal*(15.+9*s)+a*(38*np.cos(v))[:,None]+b*(46*np.sin(v))[:,None]
        q[0]=knot;q[-1]=center+14.*normal
        h.stroke('Hair.Wrap',q,6.+1.23*s,3.9,pole=normal,plant=False,
                 profile=[.18,.81,1.,.83,.46,.12],roll=1.26*s,steps=67)
    for j in range(5):
        v=np.linspace(j*1.2,j*1.2+3.3,11)
        q=center+(a*np.cos(v[:,None])+b*np.sin(v[:,None]))*(49+3*np.sin(v*3))[:,None]
        q+=normal*(11+8*np.sin(v))[:,None]
        q[0]=knot;q[-1]=center
        loose(h,q,.45+j*.111,normal,False)
    for sg in (1.,-1.):
        for j in range(3):
            t=j/2
            q=[[sg*(24.+t*9),9.,60.],[sg*41.,28.,54.],[sg*(53.+7*t),18.,19.],
               [sg*(59.+8*t),4.,-23.],[sg*52.,7.,-63.-14*t],[sg*57.,1.,-89.-13*t]]
            h.stroke('Hair.Lappets',q,1.03+t*1.5,.94,pole=Y,follow=.41,split=1)
        loose(h,[[sg*51.,-16.,39.],[sg*74.,0.,22.],[sg*82.,-33.,-8.],
                 [sg*79.,-66.,-38.],[sg*71.,-94.,-71.],[sg*64.,-82.,-109.]],.71)

def half_bound(h,part,knot,wind):
    """Loose high banks that cross the temple before turning to the back."""
    r=h.rng
    for side in (1.,-1.):
        for j in range(11):
            u=j/10.;k=r.uniform(-1,1)
            rel=wind*np.sin(u*4+.18)*side
            px=part*(1-u)+knot[0]*u*.47
            q=[[px+2*side,6.-89*u,68.+42*u],
               [px+side*(17+5*k),27.-98*u,87.+34*u+6*k],
               [px+side*(43+3*k),32.-108*u,74.+34*u+10*k],
               [side*(66+7*k),16.-99*u,34.+63*u+6*k+rel],
               [side*(82+6*k),-29.-84*u,10.+69*u+5*k],
               [side*(79-24*u),-88.-55*u,7.+68*u+11*k],
               [side*(51.-24*u),-129.-28*u,34.+56*u+6*k],
               knot+[11.*side,-2.,5.*k],knot]
            h.stroke('Hair.Drape',q,r.uniform(9,14),r.uniform(3.8,6.7),
                pole=[.17*side,.74,.75],follow=.85,clear=5.+3*u,
                roll=[0,.48*side,side*.64*k,-.2*side],split=1)
        for j in range(9):
            f=j/8;v=r.uniform(-1,1)
            q=[[part+side*3.,5.-62.*f,62.+39*f],
               [part+side*(11.+9*f),22.-71.*f,94.+26.*f],
               [part+side*(29.+13*f),29.-68*f,97.+13*f+v*5],
               [side*(59.+6.*v),9.-70.*f,59.+43.*f+7*v],
               [side*(87.+7*v),-27.-56*f,39.+28*f+8*v],
               [side*(75.-6*v),-92.-41*f,21.+35*f],
               [side*49,-141.,50.],knot]
            h.stroke('Hair.Loose',q,r.uniform(2.2,6.7),r.uniform(1.35,2.73),
                pole=[.18*side,.6,1.],follow=.83,clear=6.2,roll=[0,.33*side,side*.85],split=j%2)
        for j in range(4):
            d=r.uniform(-1.,1.)
            q=[[side*49,-33.,52.],[side*(63+5*d),7.,39+9*d],[side*(77+4*d),-17.,9.+8*d],
               [side*(82.+5*d),-56.,6+10*d],[side*74,-99.,21.+21*d],[side*41,-136.,41.+14*d]]
            h.stroke('Hair.Sideburn',q,4.2+j*.52,1.78+j*.35,follow=.85,clear=4.,
                     pole=[side,.45,.31],roll=side*.49,split=1)
        for j in range(9):
            v=r.uniform(-1,1)
            loose(h,[[part,4.,67.],[part+side*(16.+11*v),21.,105.+16*v],
                [side*(44+9*v),8.-22*v,108.+10*v],[side*(70+4*v),-28.,96.+5*v],
                [side*(84+7*v),-65.,68.+7*v],[side*83,-107.,64+13*v],[side*71.,-121.,74.+18*v]],
                r.uniform(.27,.62),[.11*side,.34,1.])

def scout(h):
    rng=h.rng
    # The foremost lock leans to the wearer's right, opposed by a smaller
    # pair on the other side. The whole back is swept down to the right.
    knot=np.array([60.,-133.,-39.])
    for j in range(21):
        a=1.25+j*(2*PI-2.5)/20
        root=h.point(a,.48)
        arc=h.point(a,.94,14.+6.*rng.random())
        temple0=h.point(a,1.36,11.+4*rng.random())
        sg=1 if a<PI else -1
        bend=h.point(a+.2*sg,1.71,9.+3*rng.random())
        q=[root,arc,temple0,bend,
           [26.+46*np.sin(a),-153.+26*np.sin(a)**2,-31.+13*np.cos(a)],
           knot+[14*np.sin(a),7*np.cos(a),-6.]]
        h.stroke('Hair.Nape',q,11.8+2.7*rng.random(),rng.uniform(4.2,7.1),
            follow=.85,clear=4.,pole=[np.sin(a),np.cos(a),.7],roll=.52*sg,split=1)
    for sg in (1.,-1.):
        for j in range(14):
            u=j/13.;k=rng.uniform(-1.,1.)
            x0=18*(1-u)+8*u
            q=[[x0+sg*3,6.-116*u,67.+46.*np.sin(u*2.18)],
               [x0+sg*(18+8*k),23.-131*u,91.+26*np.sin(PI*u)+6*k],
               [sg*(42.+17*u),24.-139*u,77.+30.*np.sin(PI*u)+13*k],
               [sg*(69.+9*u),6.-146*u,46.+34*u+9*k],
               [sg*(83.-12*u),-32.-128*u,22.+23*u+6*k],
               [sg*(77.-12*u),-88.-62*u,9.+25*u+8*k],
               [sg*51.,-141.,-17.+16*u],[18.+25*sg,-163.,-35.+9*k],knot]
            if sg<0:q[2][2]-=12.;q[3][1]-=9.
            if u>.48:q[3][0]*=.78;q[4][0]*=.72
            q[1][2]-=5.;q[2][2]-=5.
            if sg<0:
                q[4][2]+=9.;q[5][2]+=8.
            h.stroke('Hair.Banks',q,rng.uniform(9.,15.6),rng.uniform(4.1,7.6),follow=.9,clear=6.,
                pole=[.24*sg,.58,.9],roll=[sg*.17,-sg*.6,k*1.28],split=1)
        for j in range(5):
            f=j/4;k=rng.uniform(-1.,1.)
            q=[[16+sg*2.,4.-36*f,64.+32*f],
               [19+sg*(19.+10*f),28.-26*f,89.+25.*f],
               [sg*(49.+9*f),31.-39*f,70.+17*f+12*k],
               [sg*(72+8*k),10.-37*f,28.+37*f],
               [sg*(90.+6*k),-27.-31*f,10.+26.*f+5*k],
               [sg*83.,-87.,25.+19*f+6*k],[sg*60.,-135.,10.+27.*f]]
            h.stroke('Hair.Earline',q,7.6-f,3.44,pole=[0,1,.65],roll=sg*.52,follow=.75,clear=5.,split=2)
        for j in range(4):
            k=rng.uniform(-1,1)
            temple(h,sg,[[42,-17.,60.],[56+3*k,19.,46.],[59+5*k,21.,22.],
                    [54.-3*k,17.,-7.],[59+7*k,10.,-35.],[54+8*k,15.,-68.+16*k]],2.3+j*.57,1.31,1)
        for j in range(12):
            k=rng.uniform(-1.,1.)
            loose(h,[[sg*24,-72.,102.],[sg*40,-81.,119+6*k],
                   [sg*(66+8*k),-70.,107.+8*k],[sg*(80.+11*k),-78+42*k,66.+17*k],
                   [sg*(95.+6*k),-83+65*k,32.+13*k],[sg*(87.+6*k),-88+61*k,26.+17*k]],
                  rng.uniform(.28,.86),[sg,.2,.5])
    # Cross the open posterior crown with a continuous descending wave
    # that is carried into the first exchange of the three plait sections.
    for j in range(17):
        f=(j+.5)/17;v=rng.uniform(-1,1)
        x=114.*(f-.5)
        q=[[x*.4,-81.,95.],[x*.69,-110.,109.-.39*abs(x)+v*3],
           [x-.7,-151.+.25*abs(x),85.+8*v],[x*1.14,-167.+.43*abs(x),39.+10*v],
           [x*.88+12,-171.+.21*abs(x),-3.+8*v],
           [x*.5+40,-159.+.3*x,-25.+4*v],knot]
        h.stroke('Hair.Combed',q,10+2.46*v,4.7+.77*v,pole=Z,roll=[0,.18,1.1],follow=.83,clear=5.,split=j%3==1)
    # Bold lock over the brow descends to one side, briefly lifting in the wind.
    for j in range(6):
        f=j/5
        q=[[14.,7.,64.],[24.,30.-6*f,79.+6*f],[49.,41.-7*f,63.+15*f],
           [71.,28.-15*f,41.+10*f],[87.,-9.-35*f,31.+8*f],[100.,-54.-29*f,40.-6*f],[96.,-78.,56.-9*f]]
        h.stroke('Hair.Windswept',q,5.8-2*f,3.1-f,follow=.58,clear=4.,roll=[0.,-.2,.94],split=1)
    for j in range(8):
        z=rng.uniform(-1.,1.)
        path=[[9,-44,97.],[26,-36.,120.+8*z],[57,-39+12*z,115.+4*z],
              [83,-45.,91.+4*z],[87.+8*z,-70.,60.],[72.,-118.,41.]]
        h.stroke('Hair.Crest',path,4.+1.8*z,2.8,follow=.78,clear=5.,roll=.7*z,split=1)
    for j in range(6):
        x=9.-5*j
        q=[[x,-7,68.],[x-13,19.,82.],[x-35,24.,56.],[x-51.,9.,28.],
           [-69.,-28.,19.],[-74.,-71.,26.]]
        h.stroke('Hair.Hairline',q,6.1,2.8,pole=[-.2,1.,.4],follow=.88,clear=3.,roll=-.26,split=j%2)
    braid(h,knot)

def braid(h,knot):
    # Three real lobes exchange front/back order over the plait. The
    # transport frame bends from behind the ear to the front of the shoulder.
    path=spline([knot,[72,-114,-45],[80,-87,-64],[81,-60,-90],
        [82,-36,-113],[84,-11,-135],[86,15,-157],[88,29,-182]],134)
    t=np.linspace(0.,1.,len(path))
    tang=unit(np.gradient(path,axis=0))
    wide=unit(X-(tang@X)[:,None]*tang)
    outward=unit(np.cross(wide,tang))
    amp=np.interp(t,[0,.14,.38,.67,.84,1.],[.47,1.03,1.,.92,.81,.43])
    for j in range(3):
        phase=2*PI*(t*2.08+j/3)+.38
        q=path+wide*(amp*14.2*np.sin(phase))[:,None]+outward*(amp*10.4*np.sin(phase*2))[:,None]
        h.stroke('Hair.Plait',q[::3],15.8,13.9,pole=X,roll=[0.,.52,1.1],
             profile=[.58,1.,1.05,.98,.94,.89,.82,.74,.46],steps=149,plant=False,split=0)
        for a in [-1,1]:
            loose(h,(q+wide*(amp*8.*a)[:,None]+outward*(amp*9.4)[:,None])[::3],1.1,X,False)
    end=path[-1]
    wrap(h,end,tang[-1],16.4)
    for j in range(12):
        a=j*2.4
        d=wide[-1]*np.cos(a)+outward[-1]*np.sin(a)
        root=end+d*9.
        q=[root-tang[-1]*8.,root,root+d*8+[1,14,-25],
           root+d*17+[8,20,-58],root+d*14+[4,18,-91-16*np.sin(a)],
           root+d*9+[-13.,11.,-114.-19.*np.cos(a)]]
        h.stroke('Hair.Brush',q,8.2,5.,pole=d,roll=.93*np.sin(a),plant=False,split=1)

def bard(h):
    knot=np.array([16.,-138.,87.])
    drape(h,True)
    gathered(h,knot)
    parted(h,-11,knot)
    half_bound(h,-11,knot,8.)
    comb_part(h,-11,knot)
    wrap(h,knot,[.22,-.76,.48],19.)
    for j in range(15):
        f=(j+.5)/15;k=h.rng.uniform(-1.,1.)
        x=2*f-1.
        q=[[x*46.,-90.,83.],[x*74.,-129.+32*abs(x),72.+9*k],
           [x*90.,-172.+46*abs(x),44.+10*k],[x*90.,-196.+57*abs(x),1.+11*k],
           [x*104.+k*8,-203.+69*abs(x),-79+27*k],
           [x*94.+k*18,-219.+60*abs(x),-157.+25*k],
           [x*96.+k*9,-224.+51*abs(x),-248.+15*k],
           [x*75.-14*k,-199.+45*abs(x),-363.+49*k]]
        h.stroke('Hair.Overfall',q,h.rng.uniform(8.,15.),h.rng.uniform(4.1,7.4),pole=-Y,
                 roll=[0.,.41*x,.9*k],follow=.32,clear=4.1,split=1,steps=114)
    # The upper fan folds back into the dressed half-tail. Lower lengths
    # are loose, breaking away from the tied portion on both sides.
    for j in range(16):
        a=j*2.4;u=np.cos(a);v=np.sin(a)
        q=[knot+[8*u,14.,8*v],knot+[13*u,-2,12*v],
           [26+24*u,-167+6*v,109+9*v],
           [38+41*u,-200+22*v,88.+14*u],[54+61*u,-214+26*v,9.+14*v],
           [44.+61*u,-203.+46*v,-83.+19*v],[37.+48*u,-198+38*v,-172.+22*u],
           [-6.+56*u,-213.+34*v,-283.+27*v],
           [-16.+48*u,-221.+29*v,-405.+53*u]]
        for k0 in range(4,9):
            q[k0][0]+=np.sin(j*1.5+k0*1.57)*[0,0,0,0,8,14,16,21,28][k0]
            q[k0][1]+=np.cos(j*3.2+k0*1.94)*[0,0,0,0,6,10,13,19,32][k0]
        h.stroke('Hair.HalfTail',q,12.9+2*u,7.8+1.4*v,pole=[u,v,.69],roll=[0.,.35,u*1.7],
               plant=False,profile=[.34,.85,1.,.89,.78,.74,.61,.35,.009],steps=118,split=1)
    for sg in [1.,-1.]:
        for j in range(5):
            f=j/4
            q=[[sg*40.,-62.,72.],[sg*70.,-72.,40.],[sg*86.,-105.,-16.],
              [sg*93.,-129.,-68.],[sg*(101+11*f),-107.,-134.],
              [sg*(97.+13*f),-83.,-202.],[sg*(115-16*f),-101.,-268.],[sg*(96+20*f),-135.,-335.]]
            h.stroke('Hair.Sway',q,6.2+3.*f,3.8,follow=.33,roll=[0.,.5*sg,-sg*1.5],split=1)
        temple(h,sg,[[43,-22,60],[58,17,41],[60,11,2],[55,12,-21],[41,21,-36],[27.,20.,-37.]],2.42,1.28,2)
    for j in range(4):
        f=j/3
        q=[[-11.,6,65.],[-10.+7*f,27.,84.],[.4+7*f,34.,57.],[1.+6*f,32.,20.],
           [8.+6*f,35.,-5.],[20.+6*f,37.,-21.],[31.+8*f,33.,-26.]]
        h.stroke('Hair.Fringe',q,2.65-1.9*f,1.23-.59*f,follow=.38,roll=.68,split=1)

def cropped(h):
    """Layered short cuts. Crown, intermediate fan and low nape are offset
    in angle, length and pitch. Free tips turn over their own silhouette."""
    r=h.rng
    smith,fruit,guard=h.i==4,h.i==5,h.i==6
    gust=1. if guard else .45 if smith else .2
    part=-18. if guard else -8. if fruit else -15.
    short_fall(h,fruit,guard)
    short_part(h,part,fruit,guard)
    fringe(h)
    windbreak(h)

def fringe(h):
    rng=h.rng
    catalogue={
      4:[
        (9.,[[-14,4,66],[-8,28,85],[10,37,61],[13,37,31],[6,41,6],[-5,42,-9]]),
        (6.,[[-11,-12,75],[7,30,83],[14,38,52],[10,42,22],[-5,44,-1],[-16,44,-10]]),
        (8.,[[-21,1,63],[-34,27,78],[-45,32,47],[-48,27,16],[-56,13,-9],[-45,19,-28]]),
        (8.,[[1,0,69],[14,31,77],[34,39,44],[42,28,20],[52,14,2],[45,21,-19]]),
        (5.,[[12,-18,80],[38,25,75],[52,31,46],[57,19,13],[53,17,-13],[40,21,-19]]),
        (4.,[[-19,-21,76],[-32,17,86],[-42,30,61],[-39,36,36],[-27,33,25],[-22,33,12]])],
      5:[
        (10.,[[-6,4,65],[8,27,91],[28,38,70],[15,46,35],[3,47,8],[-9,46,-12]]),
        (7.,[[-12,3,72],[-19,33,79],[-17,41,53],[-6,46,18],[12,47,-8],[27,43,-16]]),
        (6.,[[3,-28,80],[34,17,88],[37,43,66],[26,44,36],[14,44,15],[6,41,-2]]),
        (8.,[[15,-13,70],[49,23,73],[61,31,41],[60,19,11],[50,22,-15],[30,25,-23]]),
        (9.,[[-21,-10,70],[-44,27,75],[-56,26,47],[-54,24,10],[-43,29,-20],[-32,30,-28]]),
        (4.,[[7,7,65],[22,33,76],[25,37,52],[15,42,33],[13,40,4],[25,37,-17]]),
        (5.,[[-13,-20,85],[-30,25,83],[-46,36,43],[-54,28,27],[-56,23,2],[-43,30,-16]])],
      6:[
        (9.,[[-17,6,65],[-1,28,103],[21,43,83],[20,43,49],[10,44,17],[-16,46,-15]]),
        (5.5,[[-17,-11,73],[5,22,108],[32,38,78],[38,35,48],[50,27,17],[65,14,-3]]),
        (4.,[[-22,-6,62],[-37,24,85],[-44,34,61],[-40,37,35],[-28,39,13],[-12,39,4]]),
        (7.,[[-20,-12,69],[-39,26,94],[-51,30,64],[-56,20,33],[-55,15,0],[-47,21,-24]]),
        (3.,[[-9,2,61],[12,36,87],[17,42,64],[14,45,32],[2,45,7],[-22,42,-20]])]}
    for j,(w,p) in enumerate(catalogue[h.i]):
        if h.i==5:
            # Off-centre strands with unequal lengths avoid a hard V over
            # both irises. The shortest leading curl ends at the temple.
            w*=.67
            p=np.array(p,dtype=float)
            t=np.linspace(0.,1.,len(p))
            p[:,0]+=ramp(.18,.95,t)*(7.2*np.sin(t*5.+j)+[4.,-8.,13.,9.,-12.,-4.,-3.][j])
            p[:,2]+=ramp(.28,.97,t)*[3.,8.,14.,14.,12.,11.,2.][j]
            p[:,1]+=ramp(.28,.92,t)*np.sin(t*5.5+j)*6.7
        h.stroke('Hair.Fringe',p,w,w*.46,pole=Y,roll=[-.12,.4,-.33,.71],follow=.42,
                 clear=3.,profile=[.09,1.,.9,.77,.45,.21,.008],split=2,steps=51)
        for r in range(2):
            q=np.array(p,float)
            q[1:]+=rng.uniform(-4,4,q[1:].shape)
            q[1:4,1]+=3.3
            q[-1,0]+=rng.uniform(-6,6)
            loose(h,q,rng.uniform(.44,.88))
    if h.i==5:
        # The small knotted ribbon sits below the ear, in its own layer.
        for j in [1,-1]:
            start=np.array([46.,-148.,-27.])
            path=spline([start,[76.,-159.,-25.],[91.+12*j,-146.,-39.],
                         [104.+16*j,-141.,-76.],[98.+11*j,-136.,-124.+17*j]],53)
            s,d,_=axes(path,Y,[0.,.27*j,-.81*j])
            u=np.linspace(-1.,1.,9)
            w=section([6.,15.,14.,10.,12.],53)
            surface=path[:,None]+s[:,None]*(w[:,None]*u)[...,None]+d[:,None]*(2.8*u*u)[None,:,None]
            shell(h.model,'Hair.Ribbon',h.world(surface),1.,front=Y)
            q=[[54,-132,-22],[69,-148,-18],[92,-156,-9-8*j],[104,-165,-16-11*j],[87,-170,-29],[63,-151,-26]]
            h.stroke('Hair.Ribbon',q,9.,3.,pole=Y,plant=False,roll=.96*j,profile=[.41,1.,.95,.89,.67,.3])

def short_fall(h,fruit,guard):
    rng=h.rng
    # Three overlapping fans from the posterior crown. Their part is
    # displaced a little to the side and each row ends at a different level.
    for tier,(num,angle0) in enumerate([(18,2.04),(21,1.81),(25,1.33)]):
        for j,u in enumerate((np.arange(num)+.35+rng.uniform(-.20,.20,num))/num):
            a=angle0+u*(2*PI-2*angle0)
            edge=abs(u-.5)*2
            sg=1. if a<PI else -1.
            k=rng.uniform(-1.,1.);v=rng.uniform(-1.,1.)
            curl=.13*np.sin(3*a)+.19*sg+.086*k
            if tier==0:
                d=polar(a+.09*sg)
                tip=-85+11*k+12*edge+(14 if fruit else 1.)
                q=[h.point(a,1.34),h.point(a,1.69,5.5),h.point(a+.08*sg,1.96,8.),
                   [0,-71.,-40.+k*4]+d*(78.+4*v),[0,-70.,tip+17]+d*(67.+2*k),
                   [0,-68.,tip]+polar(a+.09*sg+.1*v)*(57.+9*k)]
                width,thick=8.7+2*v,4.1+.6*k
            elif tier==1:
                q=[h.point(a-.12,.68),h.point(a-.06,1.15,11.),h.point(a,1.53,14.+k*2),
                   h.point(a+curl*.5,1.84,17.+2*v),h.point(a+curl,2.08+.095*k,12.),
                   h.point(a+curl+.15*v,2.33+.08*k,8.+8*v)]
                q[-1][2]-=9+9*edge
                width,thick=12.+3.*k,5.2+1.3*v
            else:
                r0=h.point(a-.21,.14)
                end=1.82+v*.14-edge*.27
                q=[r0,h.point(a-.13,.48,14.),h.point(a-.04,.83,18.+3*v),
                   h.point(a+.01,1.16,17.+4*k),h.point(a+curl*.39,1.43,20.+3*k),
                   h.point(a+curl*.86,end,18.+5*k),h.point(a+curl+v*.1,end+.21,12.+9*k)]
                if j%4==1:q[-1]+=polar(a)*9.+Z*17.
                width,thick=12.8+3.1*k,5.6+.75*v
            h.stroke(['Hair.Nape','Hair.Arc','Hair.Crown'][tier],q,width,thick,pole=unit(q[1]-CENTRE),
                     follow=.74,clear=3.2,roll=[0.,.43*k,.5*sg+v*.74],split=1+(j%5==3),steps=54,
                     profile=[.06,.8,.97,1.,.77,.51,.29,.104,.007])
    # Last strokes pass over the whorl in the same direction as the backs.
    for j in range(13):
        f=(j+.5)/13
        k=rng.uniform(-1,1)
        x=115*(f-.5)
        q=[[x*.24,-65.,96.],[x*.61,-104.,114.-abs(x)*.23+3*k],
           [x*.94,-143.+.26*abs(x),95.+6*k],[x*1.12,-169.+.39*abs(x),63.+6*k],
           [x+8,-179.+.56*abs(x),28.+17*k],[x*.98+12*k,-175.+.44*abs(x),-4.+11*k],
           [x*.87+16*k,-167.+.46*abs(x),-22.+14*k]]
        h.stroke('Hair.Whorl',q,10.+2.9*k,5.3+1.38*k,pole=Z,follow=.68,clear=4.4,roll=.52*k,split=1)
    for sg in (1.,-1.):
        # Shorter locks under the ear curve backwards. The ear remains open.
        for j in range(5):
            a=sg*(1.98+.15*j)
            q=[h.point(a,1.33),h.point(a,1.73,8.),
               [sg*(66.-3*j),-111.-7*j,-23.],
               [sg*(60.-4*j),-108.-6*j,-41.-4*j],
               [sg*(56.-4*j),-99.-9*j,-68.-4*j+9*np.sin(j*4)]]
            h.stroke('Hair.EarBack',q,6.4+1.35*np.cos(j),3.48,pole=[sg,-.16,0],follow=.56,clear=1.7,
                     roll=sg*.64,split=1)

def short_part(h,part,fruit,guard):
    rng=h.rng
    wind=1. if guard else .27 if fruit else .58
    for sg in (1.,-1.):
        for j in range(16):
            f=(j+.45)/16
            k=rng.uniform(-1,1);v=rng.uniform(-1,1)
            x0=part*(1-f)+8.*f
            a=sg*(.73+1.63*f)
            root=h.seat([x0+sg*2.,8.-109.*f,66.+48.*np.sin(f*PI*.8)])
            lift=8.*wind+10.*np.sin(f*3.17)+4.*k
            first=h.seat(root+[sg*(10.+5*f),12.,11.],12.+3*k)
            high=h.seat(root+[sg*(38+11*f),6-22.*f,12.],16.+lift*.59)
            rim=h.point(a,.91+.12*v,18.+3*k)
            crest=h.point(a+sg*.22,1.23+.06*v,20.+3*v)
            out=h.point(a+sg*(.51+.11*k),1.42+.083*k,17.+4*v)
            tip=h.point(a+sg*(.81+.15*k),1.53+.16*v,16.+5*k)
            # Sweeps rotate around the head. The final third changes
            # heading loosely without the square return of a hair card.
            tail=h.point(a+sg*(1.06+.16*k),1.69+.18*v,9.+6.*k)
            if j%3==0:
                tail+=polar(a+.89*sg)*(9.+11*wind)
                tail[2]+=9+12*wind
            if guard:
                first[2]+=6;high[2]+=8
                high[0]+=9.*(1-f)
                out[2]+=8.;tip[2]+=7.;tail[2]+=5.
            if fruit:
                crest[1]+=7.;out[2]-=6.;tip[2]-=8.;tail[2]-=13.
            q=[root,first,high,rim,crest,out,tip,tail]
            w=rng.uniform(8.5,13.3)
            h.stroke('Hair.Sweep',q,w,.47*w,pole=unit(first-CENTRE),
                     follow=.68,clear=5.2,roll=[0.,.32*sg,.47*v,1.16*sg*k],
                     split=2,steps=68)
        # Compact sideburns, with a gap above the pinna and visible tips.
        for j in range(6):
            f=j/5;k=rng.uniform(-1.,1.)
            bottom=(-38. if fruit else -23. if not guard else -17.)+11.*k
            q=[[sg*(37.+7*f),-16.-34*f,55.],
               [sg*(52.+11*f),11.-24*f,58.+12*f+4*k],
               [sg*(63.+8*f),11.-29*f,29.+6*k],
               [sg*(61.+10*f),6.-31.*f,5.+7*k],
               [sg*(53.+14*f),9.-31.*f,bottom+13.],
               [sg*(41.+14*f),15.-28.*f,bottom]]
            if guard:q[4][1]-=9.;q[5][1]-=9.
            h.stroke('Hair.Temple',q,rng.uniform(4.5,7.8),3.1+.69*k,
                     pole=[sg*.64,.8,.19],roll=.72*sg,follow=.56,clear=3.1,split=1)
        # These tips lie close to the ear and overlap each other near the
        # part, never in a straight row over the eye.
        for j in range(6):
            f=j/5;v=rng.uniform(-1.,1.)
            q=[[sg*(29+17*f),-19.-23*f,75.],
               [sg*(55+13*f),19.-47*f,67.+8*v],
               [sg*(69+5*f),13.-37*f,42.+11*f],
               [sg*(79+3*f),-29.-41*f,18.+17*f],
               [sg*(83.-3*f),-77.-28*f,12.+16*f+6*v],
               [sg*(81.-8*f),-113.-12*f,15.+18*f+6*v],
               [sg*(64.-6*f),-129.-12*f,4.+20*f]]
            h.stroke('Hair.Edge',q,7.8+v,3.95+v,pole=[sg,.52,.4],follow=.72,
                     clear=3.9,roll=[0.,-.13*sg,.8*v],split=1)
        for j in range(6):
            u=rng.uniform(0,1);k=rng.uniform(-8.,8.)
            q=[[part+4*sg,-33.-42*u,91.],[part+sg*(21.+7*u),-6.-76*u,115.+8*wind+k],
               [sg*(58+6*u),-29.-109*u,108.-19*u+6*wind+k],
               [sg*(89-13*u),-47.-115*u,69.+8*u-2*k],
               [sg*(103-18*u),-66.-108*u,41.+23*u-2*k],
               [sg*(109.-16*u),-97.-84*u,55.+17*u+k]]
            loose(h,q,rng.uniform(.48,1.12),[sg,.4,.66])

def windbreak(h):
    """Asymmetric outer masses. These are the read-at-distance shapes."""
    rng=h.rng
    i=h.i
    smith=i==4;fruit=i==5;guard=i==6
    p=[-13,-6,-20][i-4]
    # The large strokes are intentionally different on each side. Start by
    # the glabella, then twist round the forehead and away from the temples.
    crests={
      4:[
        [[-12,6,68],[7,30,97],[44,35,79],[69,22,49],[91,-18,41],[107,-55,54]],
        [[-14,-12,77],[9,12,108],[41,23,102],[75,4,76],[90,-36,57],[105,-86,65]],
        [[-11,9,71],[3,32,86],[27,40,59],[48,30,34],[67,8,10],[87,-20,17]],
        [[-18,10,68],[-33,26,79],[-53,29,58],[-64,15,32],[-77,-19,5],[-84,-38,13]],
        [[-9,-55,96],[-33,-21,117],[-74,-29,93],[-87,-43,53],[-101,-77,42],[-109,-104,59]],
        [[-16,-11,71],[-27,14,94],[-53,28,84],[-78,11,56],[-96,-27,40],[-99,-66,49]]],
      5:[
        [[-8,7,69],[16,27,91],[32,43,74],[42,42,39],[59,23,20],[77,-8,21]],
        [[-12,5,71],[-34,30,87],[-46,39,53],[-36,37,29],[-18,42,7],[-12,42,-10]],
        [[-1,4,72],[19,30,79],[31,46,48],[26,46,23],[10,48,4],[-1,48,-13]],
        [[-11,-24,78],[-33,14,111],[-59,24,88],[-73,12,53],[-89,-9,30],[-109,-49,43]],
        [[-17,-35,82],[15,7,112],[57,23,92],[80,3,66],[88,-14,38],[89,-38,42]],
        [[-7,-2,72],[-29,28,88],[-54,38,68],[-69,25,37],[-82,11,6],[-75,3,-10]]],
      6:[
        [[-22,8,67],[-8,31,103],[15,35,109],[48,30,88],[72,7,68],[94,-31,66],[118,-59,82]],
        [[-17,3,70],[4,26,90],[43,36,71],[67,22,43],[87,-12,32],[114,-43,47]],
        [[-20,-17,78],[6,-1,118],[50,4,121],[79,-24,99],[98,-69,86],[114,-112,98]],
        [[-20,6,71],[-38,31,91],[-56,32,64],[-70,10,40],[-87,-20,18],[-99,-58,27]],
        [[-21,-1,65],[-28,22,82],[-50,31,85],[-72,10,67],[-90,-24,47],[-106,-47,53]],
        [[-4,2,68],[19,37,81],[46,40,47],[63,21,22],[85,-7,6],[101,-41,8]]]}
    for j,row in enumerate(crests[i]):
        s=np.sign(row[-1][0])
        for k in range(2 if guard else 3):
            q=np.asarray(row,float)
            u=np.linspace(0,1,len(q))
            if k:
                q[:,0]+=s*np.sin(u*PI)*(k*4.-7.)
                q[:,2]+=(3.5+9.1*u)*(-1 if k==1 else 1)
                q[:,1]+=np.cos(u*3.6)*k*1.9
                q[-1]+=rng.uniform(-9.,9.,3)
            if guard:
                q[-1,2]-=rng.uniform(4,16);q[-1,0]*=rng.uniform(.89,1.04)
                q[-2,2]+=rng.uniform(-6,3)
            w=[11.5,4.3,6.7][k]
            h.stroke('Hair.Leading',q,w,.43*w,pole=[0.,.87,.68],roll=[-.21*s,.55*s,.83*s,-.42*s],
                     follow=.54,clear=7.1,split=2,steps=61,
                     profile=[.045,.75,1.,.91,.74,.55,.39,.18,.011])
        for k in range(2):
            q=np.array(row,float)
            q[:,0]+=rng.uniform(-5,6,len(q));q[:,2]+=rng.uniform(-4.,11.,len(q))
            q[:,1]+=rng.uniform(4.,10.)
            q[-1]+=np.array([s*4.,3.,10.*k])
            loose(h,q,rng.uniform(.55,1.21),pole=[0.,.63,.72])
    # Expose a broken, shallow part rather than a clean straight brim.
    for sg in (1,-1):
        for j in range(9):
            t=(j+.4)/9
            x0=p+sg*(2.+24*t)
            z=6.*np.cos(t*10)
            path=[[x0,13.-11*t,60.+4*t],
                  [x0+sg*6.,24.-7*t,71.+4*t],
                  [p+sg*(18.+29*t),33.-24*t,75.+z],
                  [p+sg*(40.+23*t),28.-28*t,60+z],
                  [sg*(64+8*t),6.-26*t,22.+16*t],[sg*(76.+12*t),-30.,4.+28*t]]
            if i==6 and sg>0:
                path[2][2]+=12.;path[3][2]+=11.;path[4][2]+=13.
            h.stroke('Hair.Roots',path,4.7+1.6*np.sin(j*3.7),2.5,pole=Y,follow=.71,clear=3.1,
                     roll=sg*.71,split=1 if j%3==2 else 0)
        # The rear must read with the same amount of wind as the front.
        for j in range(8):
            f=j/7;v=rng.uniform(-1,1)
            path=[[p,-28.-65*f,94.],[sg*(21+9*f),-34.-79*f,118.+5*v],
                  [sg*(58.+11*f),-58.-71*f,97.+11*v-8*f],
                  [sg*(86-5*f),-88.-68*f,65.+7*v],
                  [sg*(94.-19*f),-134.-38*f,43.+17*v],
                  [sg*(86.-19*f),-166.-17*f,19.+16*v]]
            if guard:
                path[2][2]+=7.;path[3][0]+=sg*9;path[4][2]+=12.;path[5][2]+=24
            h.stroke('Hair.Cowlicks',path,7.2+v*3.,4.+v,pole=Z,follow=.65,clear=6.7,roll=[0,.77*sg,v*1.14],split=2)
    if fruit:
        # Uneven lower, curling bangs make a fuller and rounder profile.
        for sg in (1,-1):
            for j in range(7):
                v=rng.uniform(-1.,1.)
                k=j/6
                q=[[sg*29.,-14.,72.],[sg*54.,21.,64.+16*v],[sg*(61.+13*k),31.,36.+17*v],
                   [sg*(68.+13*k),18.,6.+22*v],[sg*(79.+15*k),-4.,-6.+23*v],[sg*(92.+12*k),-28.,9.+25*v]]
                h.stroke('Hair.Curl',q,4.7+v,2.7,pole=Y,follow=.55,clear=3.,roll=sg*.8,split=1)
    for j in range(7):
        v=rng.uniform(-1,1)
        q=[[p,1.,72.],[p+9.,7.,101.+7*v],[18.,-8,126.+7*v],
           [48.,-36.,121.+10*v],[72.+8*v,-68.,95.+7*v],[81.,-103.,98.+14*v]]
        if smith and j%2==1:q=(np.array(q)*[-1,1,1]).tolist()
        loose(h,q,rng.uniform(.41,1.31),Z)
