"""One monotone section map from AetherForge's connected T-pose to a design card.
All adjustments are in mm. The same field moves the skin, eyelid, brow and ears.
Neither this module nor its generator loads an authored character file.
"""
from runtime import *
from types import SimpleNamespace as N
from functools import lru_cache
from cards import SOURCE as RECIPES, cards as read_recipes
def read_cards(p=RECIPES):
    return json.loads(json.dumps(read_recipes(p)),object_hook=lambda x:N(**x))
def curve(x,keys,values):
    return PchipInterpolator(keys,values)(np.clip(x,keys[0],keys[-1]))
def blend(x,y,t):return x+(y-x)*t

EYE0=1519.357;CHIN0=1425.896
class Shape:
    def __init__(self,card):
        from features import validate
        self.c=card;self.m=m=card.face;self.b=b=card.fit
        self.detail=validate(card.detail) if hasattr(card,'detail') else None
        self.eye=b.height-m.upper+3.3*m.ridge
        self.chin=b.height-m.length
        self.socket=(71.83-5)*m.depth/188.+5+6.45+1.75*m.ridge-1.15
        self.source=[0.,74.07,449.96,858.49,1031.,1198.,1305.68,1367.,CHIN0,EYE0,1623.]
        self.target=[0.,74.07*b.hand/164.77,b.kneeHeight,b.pelvisHeight,
                     blend(b.pelvisHeight,b.armZ,.383),blend(b.pelvisHeight,b.armZ,.762),
                     b.armZ, self.chin-b.neck*.76,self.chin,self.eye,b.height]
        if np.min(np.diff(self.target))<5:raise ValueError('nonmonotone landmarks')
        self.height=PchipInterpolator(self.source,self.target)
        self.contour=None
    def solve_profile(self,base):
        # Solve against the uncorrected head even when the same instance
        # has already built a portrait for the full-body evaluation.
        self.contour=None
        # Compute the short section corrections from this procedural skull.
        # The right-hand mesh never participates in this solve.
        p=base['p'].astype(float)
        p=p[(base['rgba'][:,3]==0)&(p[:,2]>1364)&(abs(p[:,0])<115)]
        q=self.project(p)
        m=self.m;table=np.asarray(m.profile)
        frac=table[:,0]
        z=self.eye+np.where(frac<0,frac*(self.eye-self.chin),frac*(self.b.height-self.eye))
        centre=q[:,1]-self.socket
        polar=np.array([[np.max(centre[abs(q[:,2]-h)<1.55]),np.min(centre[abs(q[:,2]-h)<1.55])] for h in z])
        delta=table[:,1:]-polar
        front=np.clip(delta[:,0],-14,10)
        back=np.clip(delta[:,1],-15,12)
        from scipy.ndimage import gaussian_filter1d
        front=gaussian_filter1d(front,1.24)
        back=gaussian_filter1d(back,1.72)
        self.contour=(z,front,back)
        # Fit the exposed part of the lower face in a second pass. Exclude
        # the pinnae, the back of the neck and the lower throat from the
        # width measurement. These are points on the evaluated AF surface.
        self.release=None
        q=self.profile(q)
        x,y,h=q.T
        length=self.eye-self.chin
        depth=y-self.socket
        levels=np.array([0.,.20,.45,.59,.71,.81,.9,.966])
        samples=[]
        for t in levels:
            valid=(abs(h-(self.eye-t*length))<1.55)&(depth>-41.+max(t-.74,0.)*175.)
            if not valid.any():raise ValueError(('Missing jaw station',self.c.id,t))
            samples.append(np.max(abs(x[valid])))
        error=np.asarray(m.mandible)-samples
        correction=gaussian_filter1d(np.clip(error,-4.8,6.4),.76)
        # A small local profile freedom retains the philtrum and the
        # labiomental crease. Only a central support affects the silhouette.
        gap=[]
        for t,h0 in enumerate(z[:10]):
            high=depth[np.abs(h-h0)<1.55].max()
            gap.append(table[t,1]-high)
        relief=gaussian_filter1d(np.clip(gap,-6.5,5.5),.83)
        self.release=(PchipInterpolator(levels,correction),PchipInterpolator(z[:10],relief))
    def profile(self,q):
        if self.contour is None:return q
        cuts,front,back=self.contour
        x,y,z=q.T;dx=abs(x)
        # A regularised polynomial for the vault. An isolated change of
        # direction near the nose must never form a band across both cheeks.
        a=np.polynomial.Polynomial.fit(cuts,front,4)(np.clip(z,cuts[0],cuts[-1]))
        b=np.polynomial.Polynomial.fit(cuts,back,4)(np.clip(z,cuts[0],cuts[-1]))
        # Spread the two sagittal corrections smoothly into the vault. The
        # eye rims keep their own local depth and the ears stay on the skull.
        weight=ramp(self.eye-159,self.eye-96,z)
        frontal=ramp(-41.,69.,y)
        eye=bell(dx,30,20)*bell(z,self.eye,22)*ramp(35.,70.,y)
        lateral=ramp(6.,31.,dx)*ramp(self.eye+32.,self.eye-24.,z)
        q[:,1]+=weight*(.82*a*frontal*(1.-.92*eye)*(1.-.74*lateral)+.81*b*(1.-frontal))
        q[:,1]-=1.38*bell(dx,0,19.)*bell(z,self.eye-self.m.bridge,10.3)
        if self.release is not None:
            lateral,projection=self.release
            t=(self.eye-z)/(self.eye-self.chin)
            face=y-self.socket
            side=ramp(-71.,-24.,face)*ramp(6.,36.,dx)
            w=ramp(-.28,.16,t)*ramp(1.108,.96,t)
            q[:,0]+=np.sign(x)*side*lateral(np.clip(t,0.,.966))*w*.89
            center=bell(dx,0.,23.+11.*ramp(.52,.87,t))*ramp(-14.,9.,face)
            c=projection(np.clip(z,cuts[0],self.eye))
            q[:,1]+=center*c*ramp(-.13,.28,t)*ramp(1.15,.985,t)*.77
        return q
    def face(self,p):
        m=self.m;ridge=m.ridge
        x,y,h=p.T;w=np.abs(x);side=np.sign(x);z=h-EYE0
        # Uniform crown, cheek and angle widths. Do not allow the pinna
        # to dictate the cheek width. The chin plane blends into the neck.
        ratio=-z/(EYE0-CHIN0)
        station=[-.93,-.36,0,.20,.45,.59,.71,.81,.90,.966,1.17]
        profile=np.array(m.mandible)/[66.,62.36,57.35,53.26,47.34,37.32,26.4,16.39]
        gains=curve(ratio,station,[m.breadth/140.2]*2+list(.72*profile+.28*m.breadth/140.2)+[m.neck/40.])
        rear=ramp(33,-14,y);neck=ramp(.658,1.15,ratio)*ramp(70,28,y)
        gains=blend(gains,m.breadth/140.2,rear*ramp(.052,.37,-ratio))
        gains=blend(gains,m.neck/40.,neck)
        u=w*gains
        # Lateral mandibular plane. Narrow in front of the masseter and
        # retain width under the ear, instead of bloating the whole jaw.
        square=bell(ratio,.709,.174)*ramp(16.,45.,w)*ramp(71.,22.,y)
        u+=(m.square-.08)*4.11*square
        u+=(.67-2.9*m.square)*bell(ratio,.64,.217)*ramp(9.,66.,y)*ramp(19.,44.,w)
        u+=1.36*bell(z,-8.,24.)*ramp(36.,61.,w)*ramp(3.,31.,y)
        u-=ridge*1.36*bell(z,-7.,33.)*ramp(41.,71.,w)
        # The jaw is a plane between the cheekbone and mandibular angle,
        # not an extra bump on the surface. Spread pressure along the ramus.
        u+=bell(ratio,.74,.157)*ramp(19.,45.,w)*(1.13+1.07*m.square)*ramp(72.,12.,y)
        u-=bell(ratio,.946,.153)*ramp(1.,32.,w)*(1.99+4.25*m.square)*ramp(14.,64.,y)
        u-=bell(ratio,.923,.151)*ramp(20.,42.,w)*(.74+2.63*ridge)*ramp(61.,24.,y)
        pinna=ramp(48,67,w)*ramp(38,9,y)*bell(z,-17,46)
        u+=(m.ear-78.5)*pinna*.51
        v=blend((y-5)*m.depth/188.+5,(y+1.)*m.neck/40.-1,neck)
        # The cartoon has a deeper orbital seat than the deployed residents.
        # Carry the globe and both margins forward together and fair into
        # the cheek, without shifting the nose tip by the same amount.
        v+=(6.45+1.75*ridge)*bell(z,-1.,66.)*ramp(-36.,61.,y)
        v-=3.46*bell(z,24.,43.)*ramp(36.,87.,y)*ramp(49.,11.,w)
        v+=2.18*bell(z,-74.,14.)*bell(w,29.,12.)*ramp(41.,73.,y)
        anterior=ramp(27,74,y)
        plane=bell(w,34,18)*bell(z,-19,18)*anterior
        v+=(m.cheek-4.9)*plane
        v+=(m.rim-.08)*.54*bell(w,31,24)*bell(z,16.,13.)*anterior
        v+=(m.chin-.3)*bell(z,-79,12.8)*bell(w,0,33)*anterior
        # The mid-face, stomion and menton have independent heights.
        l=self.eye-self.chin
        rel=curve(z,[-129,-93.461,-77.,-58.72,-40.1,-30.12,0.,27.,72.,103.643],
              [-l-36,-l,-l*.831,-m.mouthZ,-m.bridge-.355*(m.mouthZ-m.bridge),-m.bridge,0.,(self.b.height-self.eye)*.261,(self.b.height-self.eye)*.694,self.b.height-self.eye])
        # A separate section through the nose. Width at alae is measured
        # independently from tip projection. The bridge continues onto the brow.
        nose=anterior*bell(z,-32,14.)*bell(w,0.,19.8)
        u+=w*(m.alar/30.-.768+.041*ridge)*nose
        v+=((m.tip-34.9)*.82-(m.depth-188.)*.32)*nose
        # Build the nasal planes from radix to supratip. The nasal sidewall
        # and the anterior cheek meet on a subtle nasofacial groove.
        sidewall=bell(w,10.1-.091*z,5.4)
        v-=(4.45-1.63*ridge)*bell(z,-18.,38.6)*bell(w,0.,23.)*anterior
        v+=ridge*1.94*bell(z,-19.,21.)*bell(w,0.,8.)*anterior
        v-=1.77*sidewall*bell(z,-14.,23.4)*anterior
        v+=1.49*bell(w,0.,8.)*bell(z,-23,12.)*anterior
        v+=1.18*bell(w,10.6,7.4)*bell(z,-36.,6.35)*anterior
        # Round the alar edge about the septum instead of pulling the
        # columella and both alae onto one horizontal ledge.
        rel-=1.46*bell(w,0.,5.6)*bell(z,-38.2,6.7)*anterior
        rel+=.52*bell(w,12.,6.6)*bell(z,-35.,6.5)*anterior
        v+=.7*bell(w,2.,7.3)*bell(z,-37.8,4.6)*anterior
        v-=.95*bell(w,0.,10.4)*bell(z,-29.5,4.76)*anterior
        rel+=(m.tipLift-.88)*nose
        v+=.82*bell(w,9.,6.6)*bell(z,-36.,5.91)*anterior
        v-=1.19*bell(w,15.8,4.79)*bell(z,-36.2,5.82)*anterior
        v+=1.58*bell(w,0.,6.78)*bell(z,-15.,17.4)*anterior
        # Keep eye spacing distinct from temple width. Area outside the
        # eye corner eases into the cheek, preserving tear ducts and rim.
        orbit=ramp(5.,15.,w)*ramp(60.,44.,w)*ramp(-29.,-12.,z)*ramp(35.,20.,z)*ramp(39.,56.,y)
        e=w-29.
        # Origin is the optical centre rather than the outer scleral extent.
        ex=m.eyeSpacing-1.71+1.96*ridge
        u=blend(u,.5*ex+e*m.eyeWidth/29.25,orbit)
        lid=orbit*ramp(17.,6.,np.abs(z))
        bias=(m.tilt-.66)*1.075*np.clip(e/14.83,-1.25,1.25)
        delta=(m.eyeHeight/10.29-.99-.014*ridge)*(z+1.52)+bias+.18*ridge
        rel+=lid*(delta+z-rel)
        # A relaxed forehead translates the glabella as a unit, then
        # feathers to the frontal eminence. No crease at the medial tip.
        brow0=curve(w,[7.,15.,37.,54.],[13.,16.3,19.24,14.9])
        brow=curve(w,[7.,15.,37.,54.],[m.brow[0]-2,m.brow[0],m.brow[1],m.brow[2]])
        field=ramp(3.,17.2,z)*ramp(47.,20.,z)*ramp(0.,14.,w)*ramp(69.,51.,w)*ramp(36.,68.,y)
        rel+=field*(.32*(brow-brow0)-.37-2.39*ridge+1.62*bell(w,13,9.8))
        rel-=.91*bell(w,42,9.)*field
        v-=field*(.71+.89*ridge)*bell(w,18.,24.)
        v-=.8*bell(z,-5.,13.)*bell(w,29.,14.)*anterior
        v+=1.41*bell(z,-10.,5.)*bell(w,28.,13.)*anterior
        # Muzzle: change breadth, neutral corner tangent and lip volume.
        r=np.minimum(1.15,w/24.014)
        # A shared curve must move the actual contact edge and both sides
        # of the vermilion. Removing the reference quartic before applying
        # the target corner rise avoids a hook at the oral commissure.
        sourceLine=-58.73+2.584*np.minimum(1.,r)**4-.53*bell(r,0,.115)
        lip=ramp(19.,6.1,abs(z-sourceLine))*ramp(37.,25.,w)*ramp(53.,84.,y)
        width=m.mouth/47.8*(.993+.034*ridge)
        u+=lip*(w*width-u)
        crease=.34*bell(r,.31,.266)-.21*bell(r,0.,.17)
        edge=-m.mouthZ+(.79*m.corner-.23)*ramp(.164,1.,r)+crease
        mapped=edge+(z-sourceLine)*m.lipVolume*(1.026-.041*ridge)
        rel=blend(rel,mapped,lip)
        v+=anterior*(1.17*bell(z,-58.1,10.3)*bell(w,0.,17.)-2.28*bell(z,-70,4.4)*bell(w,0.,16.))
        v+=lip*((m.lipVolume-1.)*2.67-.90*ridge)
        # Soften the philtral columns, distribute lip projection across
        # the lateral pads and restore the commissure lost in the smile.
        v+=anterior*(.79*bell(w,0.,2.45)*bell(z,-48.,6.24)
            -.67*bell(w,4.45,2.53)*bell(z,-48.,5.86)
            +1.05*bell(w,13.,7.14)*bell(z,-59.,6.32)
            -.86*bell(w,0.,7.27)*bell(z,-56.,5.93)
            +1.36*bell(w,23.8,4.83)*bell(z,-55.9,4.25))
        v-=ridge*bell(z,38.,34.)*anterior*3.65
        v-=2.26*bell(z,-51.,18.)*bell(w,0.,21.)*anterior
        v+=2.18*bell(z,-64.,4.2)*bell(w,0.,15.)*anterior
        v+=1.36*bell(z,-82.,8.1)*bell(w,0.,17.)*anterior
        # A continuous mandibular underside pulls up towards the ear.
        rel+=(3.6+ridge*2.6)*bell(z,-76.,18.)*bell(y,23.,34.)*ramp(19.,43.,w)
        # Rear cranium and ear height follow a monotone sagittal section.
        hz=blend(rel+self.eye,self.height(h),neck)
        # The jaw plane rises towards the mandibular ramus.
        hz+=(3.25+1.82*m.square)*bell(z,-89.,18.3)*bell(y,45.,24.5)
        t=(self.eye-hz)/(self.eye-self.chin)
        chinWidth=.93*m.neck-1.3-3.45*ridge*ramp(39.6,41.,m.tip)
        # Attenuate excessive flare of the high-angle jaw without cutting
        # the ear or the neckline. The bound is in the new head's frame.
        corner=m.jaw+1.32*m.square+1.7*ridge
        limit=curve(t,[.41,.56,.70,.765,.881,1.,1.189],
                     [m.breadth*.482,corner+3.24,corner,corner-1.53,chinWidth+3.56,m.neck,m.neck+4.3])
        pressure=np.logaddexp(0.,(u-limit)/1.8)*1.8
        u-=pressure*.89*ramp(.39,.56,t)*ramp(1.17,.937,t)
        # Keep the gonial width through the turn into the mandibular body.
        u+=m.square*bell(t,.749,.146)*ramp(21.,47.,w)*ramp(63.,27.,y)*1.37
        v+=ramp(63.,27.,y)*ramp(19.,38.,w)*bell(t,.65,.236)*4.2
        v-=bell(t,.874,.139)*ramp(44.,13.,y)*ramp(21.,44.,w)*2.56
        return self.profile(np.c_[side*u,v,hz])
    def project(self,p):
        b=self.b;m=self.m
        x,y,z=p.T;u=np.abs(x);sgn=np.sign(x)
        hip=b.hip[0]/300.; arm=b.shoulders/235.14
        hz=self.height(z)
        chest=b.ribs[0]/261.;waist=b.waist[0]/227.
        Xgain=curve(z,[0,360,620,855,1050,1205,1305,1360,1415,1623],
          [b.ankle/88.,b.knee/88.,b.thigh/86,hip,waist,chest,arm,
           .48*arm+.52*m.neck/40.,m.neck/40.,1.])
        Dgain=curve(z,[0,260,450,670,855,1050,1205,1305,1385,1623],
          [b.hand/164.77,b.calf[1]/98.,b.calf[1]/98.,b.hip[1]/220.,b.hip[1]/220.,
           b.waist[1]/171.,b.ribs[1]/184.,.84+.16*arm,m.neck/40.,1.])
        centre=curve(z,[0,320,450,855,1060,1200,1305,1410,1623],[0,-7,14,15,26,13,-10,0,0])
        q=np.c_[x*Xgain,centre+(y-centre)*Dgain,hz]
        # Avoid a sudden step in the front of the neck at the larynx.
        q[:,1]+=4.5*ramp(1320.,1385.,z)*ramp(1430.,1404.,z)*ramp(0.,27.,y)*ramp(103.,52.,u)
        # Reduce breast projection over a broad sternum using the same
        # axial volume field for both the tunic and the anatomical surface.
        q[:,1]-=m.ridge*24.*ramp(31,93,y)*bell(z,1195,58)*bell(u,53,49)
        reach=curve(u,[0.,117.57,392.7,646.25,811.],
            [0.,b.shoulders*.5,b.elbow,b.span*.5-b.hand,b.span*.5])
        radius=curve(u,[115,240,339,407,497,605,646,811],
            [arm,b.upperArm[0]/67.,b.upperArm[0]/67.,b.forearm[0]/56.,b.forearm[0]/56.,b.hand/164.77,b.hand/164.77,b.hand/164.77])
        mask=ramp(109,202,u)*ramp(1203,1248,z)*ramp(1408,1364,z)
        q[:,0]=blend(q[:,0],sgn*reach,mask)
        q[:,1]=blend(q[:,1],-16+(y+16)*radius,mask)
        q[:,2]=blend(q[:,2],b.armZ+(z-1305.68)*radius,mask)
        # Move knees and ankles independently from thigh circumference.
        taper=ramp(806.,613.,z)
        widths=curve(z,[0,80,300,460,710,862],[b.hand/164.77,b.calf[1]/98.,b.calf[1]/98.,b.calf[1]/98.,b.hip[0]/313.,hip])
        q[:,0]=blend(q[:,0],sgn*(88.0*Xgain+(u-88.)*widths),taper)
        busy=(z>1356.)&(u<117.)
        a=p[busy];weight=ramp(1356,1413,a[:,2])
        q[busy]=blend(q[busy],self.face(a),weight[:,None])
        # Continue the vertical neck above the clavicles. Smooth at both
        # ends so the change affects neither crown nor shoulder width.
        n=ramp(1339.,1377.,z)*ramp(1434.,1401.,z)*ramp(119.,79.,u)
        q[:,0]*=1.-n*(.195+.037*m.ridge)
        q[:,1]+=n*(.167*(-12-q[:,1])-1.4)
        q[:,1]+=ramp(1319.,1374.,z)*ramp(1443.,1416.,z)*ramp(-20.,25.,y)*ramp(91.,53.,u)*10.15
        # Use the lower neck tangent as the continuation of the throat.
        # Limit to the cervical band, avoiding the separate chin surface.
        slope=(z-1387.)/72.
        throat=ramp(1354.,1373.,z)*ramp(1432.,1419.,z)*ramp(80.,53.,y)*ramp(87.,59.,u)
        infront=ramp(-7.,24.,y)
        axis=(m.neck*.922+1.2+3.6*slope)*np.sqrt(np.maximum(.025,1.-(x/54.)**2))
        q[:,1]=blend(q[:,1],axis,throat*infront*ramp(47.,21.,u)*.72)
        return q
    def refine(self,p,f,src):
        # Fair the nasal wing and the outer masseter through the underlying
        # connected skin only. Preserve actual lid and lip boundary points.
        from atelier import adjacent
        x,y,z=src['p'].T;z=z-EYE0;w=np.abs(x)
        alar=ramp(29.,15.,w)*bell(z,-33.,13.)*ramp(83.,99.,y)
        cheek=ramp(12.,27.,w)*ramp(63.,52.,w)*bell(z,-44.,29.)*ramp(14.,55.,y)
        jaw=bell(z,-81,24)*ramp(6.,23.,w)*ramp(15.,41.,y)
        # A continuous transition across the cheek and masseter. Earlier
        # the front filter stopped in front of the mandibular angle.
        angle=bell(z,-61.,18.)*ramp(27.,51.,w)*ramp(1.,19.,y)
        jaw=np.maximum(jaw,angle)
        influence=np.maximum.reduce([alar,cheek,jaw*.81])
        use=(influence>.004)&(src['rgba'][:,3]==0)
        mask=use[f].all(1)
        ids,edges=np.unique(f[mask],return_inverse=True)
        at=p[ids].copy();a=adjacent(at,edges.reshape(-1,3))
        # The falloff reaches zero before the boundary. Neighbours are
        # never collected from an eyelash, globe, nostril rim or lip strip.
        weight=np.clip((influence[ids]-.006)*.63,0.,.68)[:,None]
        for _ in range(24):at+=weight*(a@at-at)
        # A nostril sill and the edge of the closed lip sit on the skin.
        # Carry those attached strokes with the same local displacements.
        marks=np.where((src['rgba'][:,3]==14)&(y>65.)&(z>-46.))[0]
        if len(marks):
            delta=at-p[ids]
            dist,near=cKDTree(src['p'][ids]).query(src['p'][marks],k=6)
            w=1./(.22+dist**2)
            p[marks]+=np.sum(delta[near]*w[:,:,None],axis=1)/np.sum(w,axis=1)[:,None]
        p[ids]=at
        from planes import refine_face
        return refine_face(p,src,self)
    def finish(self,src,q):
        m=self.m;c=self.c;palette=c.swatch
        x,y,z=src['p'].T;z=z-EYE0;w=abs(x)
        kind=src['rgba'][:,3]
        colors=src['rgba'][:,:3].astype(float)
        skin=(kind==0)|(kind==43)
        tint=rgb(palette.skin)
        colors[skin]=colors[skin]*tint/np.array([240.,174.,142.])
        def ink(value,weight):
            colors[:]=blend(colors,rgb(value),np.clip(weight,0.,1.)[:,None])
        front=ramp(51,81,y)
        ink(tint,skin*(.31+.39*m.ridge)*ramp(7.,14.,-z)*ramp(-34.,-22.,z)*ramp(9.,21.,w)*front)
        ink(tint,skin*bell(z,-37.,3.4)*bell(w,8.,6.1)*front*.26)
        ink(tint,skin*bell(z,-59.,9.)*ramp(28,21,w)*front*(.083+.27*m.ridge))
        lipHue=rgb(palette.lip)
        tintFactor=np.clip(.24+.39*m.ridge+.83*(1.-m.lipVolume),.18,.73)
        ink(.68*lipHue+.32*tint,(kind==13)*.62)
        ink(.77*tint+.23*rgb('965541'),((kind==13)|skin)*front*bell(z,-58.5,8.)*ramp(29.,16.,w)*tintFactor)
        ink('985847',skin*bell(z,-18.,17.)*bell(w,10.-z*.101,4.06)*front*(.06+.034*m.ridge))
        ink('b26560',skin*bell(z,-58.,7.)*ramp(24,13,w)*front*.112)
        ink(.88*lipHue+.12*tint,(kind==13)*.53)
        ink('a46b58',((kind==14)&(z>-49))*front*.54)
        ink('ae7868',((kind==14)&(z<-49))*front*.125)
        ink('874e49',skin*bell(z,5.,5.)*bell(w,29.,15.)*front*(.028+.078*m.ridge))
        line=1.-((w-29.)/14.8)**2
        ink('3e2125',skin*bell(z,-2.13+.17*(w-29)+7.10*np.clip(line,0.,1.),.91)*ramp(.04,.42,line)*front*.62)
        # Base pigment follows the moving brow ridge; root strokes are separate solids.
        u=np.clip((w-9.)/44.,0,1)
        path=15.99+2.19*u+3.16*bell(u,.619,.415)-3.08*ramp(.682,1.067,u)
        density=(2.0+.29*m.ridge+.19*(m.density-7.))*ramp(.996,.53,u)+.33
        browMask=ramp(9.,15.,w)*ramp(54.,45.,w)*bell(z,path,density)*front
        ink(rgb('352533')*.66+.21*rgb(palette.hair),skin*browMask*.52)
        ink('341f1f',skin*bell(z,-34.,5.5)*bell(w,15.5,1.1)*front*.114)
        arch=(kind==21)&(z>9.15)
        ink(np.array([54.,32.,27.])+.14*rgb(palette.hair),arch*.864)
        optic=(kind>=4)&(kind<=6)
        dx=np.abs(q[:,0])-.5*(m.eyeSpacing-1.71+1.96*m.ridge);dz=q[:,2]-getattr(self,'optical',self.eye)
        r=np.hypot(dx,dz)/(m.iris*1.045)
        theta=np.arctan2(dz,dx)
        pigment=rgb(palette.iris)
        stria=.069*np.sin(42*theta+1.4*r)+.036*np.sin(77*theta-3*r)
        light=np.clip(.98-.48*dz/m.iris+stria,.42,1.73)
        iris=pigment[None,:]*light[:,None]*1.12
        iris=blend(iris,np.array([32.,21.,22.]),(.81*ramp(.731,1.,r))[:,None])
        iris=blend(iris,np.array([28.,20.,22.]),ramp(.536,.434,r)[:,None])
        white=blend(np.array([224.,209.,192.]),np.array([173.,125.,111.]),ramp(8.,16.,abs(dx))[:,None]*.6)
        eye=blend(iris,white,ramp(.961,1.055,r)[:,None])
        # The key reflection sits on the same spherical pupil, never on skin.
        shine=bell(dx,-2.15,1.01)*bell(dz,1.56,.916)+.76*bell(dx,2.13,.435)*bell(dz,-1.32,.49)
        eye=blend(eye,np.array([255,250,242]),np.clip(shine*1.6,0.,1.)[:,None])
        colors[optic]=eye[optic]
        flush=bell(w,40.,20.)*bell(z,-21.,13.)*front*skin
        ink('c86658',flush*(.068+.045*(1.-m.ridge)))
        grit=.55*np.sin(3.73*x+.89*z+2*y)+.29*np.cos(5.83*x+z*2.48)+.16*np.sin(z*7.-x*1.47)
        dots=ramp(.57,.925,grit)*flush*ramp(9.,26.,w)
        ink('875546',dots*(.17+.24*(1.-m.ridge)))
        if m.mark:
            xx,zz=m.mark
            ink('512c2e',bell(q[:,0],xx,1.47)*bell(dz,zz,1.39)*skin*front)
        if m.scar:
            d=abs(q[:,0]-(28.+.19*(dz-17)))
            scar=ramp(1.99,.77,d)*ramp(3.,11.,dz)*ramp(37.,23.,dz)*front
            thin=bell(d,.02,.83)*ramp(3.,9.,dz)*ramp(39.,28.,dz)*front
            ink('8a4e45',scar*.53)
            ink('e7b69b',thin*.62)
        if self.c.pattern=='leatherBib':
            ash=bell(x,44.,12.3)*bell(z,-26.,6.2)*front*skin
            ink('4c3838',ash*(.29+.13*grit))
        if self.detail and self.detail.sidewall:
            # Avoid a second black line across an increasingly inset sill.
            ink(.63*tint+.37*rgb('805342'),((kind==14)&(z>-49))*front*.62*self.detail.sidewall)
        return colors
    def finish_geometry(self,src,q,f,colors,tag,flags=0):
        if self.detail is None:
            core=view(q,f,colors,tag,flags)
        else:
            from periocular import prepare
            if getattr(self,'publish',False):self.export_tags=[]
            keep,groom=prepare(self,src,f,q,colors)
            v,t=view(q,f,colors,tag,flags)
            core=join([select(v,t,keep),*groom])
            if getattr(self,'publish',False):
                # Preserve the procedural material islands and exact UV order
                # before compacting native vertices into a display packet.
                index=np.unique(f[keep[f].all(1)])
                self.surfaceTags=np.concatenate([src['rgba'][index,3],*[
                    np.full(n,tag,'u1') for tag,n in self.export_tags]])
                self.nativeIndex=index
                assert len(self.surfaceTags)==len(core[0])
        skin_visibility(core[0],self.b.height)
        return core
    def surface(self,src,f):
        self.solve_profile(src)
        q=self.refine(self.project(src['p'].astype(float)),f,src)
        colors=self.finish(src,q);k=src['rgba'][:,3]
        tag=np.ones(len(k),'u1')
        tag[(k>=4)&(k<=6)]=2
        tag[(k==3)|(k==21)]=6
        return self.finish_geometry(src,q,f,colors,tag)
