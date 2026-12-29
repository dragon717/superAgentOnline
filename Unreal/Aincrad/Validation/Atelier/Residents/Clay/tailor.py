"""Individually fitted, detachable garments for the First Floor clay stage.
Skirts, sleeves, collars and armour use physical pattern thickness, in mm."""
from groom import *
from scipy.ndimage import distance_transform_edt
from functools import cached_property

def clip_pattern(mesh,name,outer,inner,faces,values):
    """Clip on the actual body edge graph. Pair cut edges with their inside
    hem stitches. No face or vertex of the underlying mannequin is removed."""
    edge={};out=[];lining=[]
    full=(values[faces]>=0)
    inside=np.all(full,axis=1);partial=(~inside)&np.any(full,axis=1)
    remaining=faces[inside]
    partials=[]
    for tri in faces[partial]:
        poly=[]
        for a,b in zip(tri,(tri[1],tri[2],tri[0])):
            if values[a]>=0:poly.append(a)
            if (values[a]>=0)==(values[b]>=0):continue
            key=(min(a,b),max(a,b))
            if key not in edge:
                value=values[a]/(values[a]-values[b])
                edge[key]=len(outer)+len(out)
                out.append(mix(outer[a],outer[b],value))
                lining.append(mix(inner[a],inner[b],value))
            poly.append(edge[key])
        partials.append(poly[:3])
        if len(poly)==4:partials.append([poly[0],poly[2],poly[3]])
    v=np.vstack((outer,out));inv=np.vstack((inner,lining))
    f=np.vstack((remaining,partials))
    pairs=np.stack([f,f[:,[1,2,0]]],2).reshape(-1,2)
    code=np.minimum(pairs[:,0],pairs[:,1])*np.int64(len(v))+np.maximum(pairs[:,0],pairs[:,1])
    _,first,n=np.unique(code,return_index=True,return_counts=True)
    a,b=pairs[first[n==1]].T
    # Every boundary belongs to a pattern cut, never to the original body.
    assert np.min(a)>=len(outer),(name,'unexpected open border')
    k=len(v)
    wall=np.stack((b,a,a+k,b,a+k,b+k),axis=1).reshape(-1,3)
    mesh.add(name,np.vstack((v,inv)),np.vstack((f,f[:,::-1]+k,wall)))
    return clean(v,f)[:2]

def lerp_key(x,stops):
    return PchipInterpolator([v[0] for v in stops],[v[1] for v in stops])(np.clip(x,stops[0][0],stops[-1][0]))
def stitch(m,name,path,r=1.4):tube(m,name,path,r,cols=8)
def ring(m,name,rows,t=2.3):
    front=rows-np.mean(rows,axis=1,keepdims=True);front[:,:,2]=0
    shell(m,name,rows,t,wrap=True,front=front)
def lathe(m,name,c,axis,levels,steps=48,cols=None):
    """Closed surface of revolution. levels hold axial distance and radii."""
    x,y,z=basis(axis);a=np.arange(steps)*2*PI/steps
    v=np.array([c+z*h+np.cos(a)[:,None]*x*r+np.sin(a)[:,None]*y*(ry[0] if ry else r) for h,r,*ry in levels])
    sweep(m,name,v)
def reflect(theta):
    return (theta+PI)%(2*PI)-PI
def fill(data,minimum=-220):
    use=data<=minimum
    if use.any():
        ids=distance_transform_edt(use,return_distances=False,return_indices=True)
        data=data[tuple(ids)]
    return data
class Cloth:
    def __init__(self,p,m):
        self.i=i=p.i;self.p=p;self.m=m;self.j=p.joints
        self.female=i<4;self.height=p.height
        self.s=self.j['upperarm_r'][2];self.h=self.j['pelvis'][2]
        self.scale=self.height/1700.
        self.belt=self.h+[183,178,194,179,115,141,141,163][i]
        self.half=self.j['upperarm_r'][0]
        self.elbow=self.j['lowerarm_r'][2];self.wrist=self.j['hand_r'][2]
        self.cuff=self.elbow+[-51,-28,-169,-62,8,-48,-188,-166][i]
        self.ankle=self.j['foot_r'][2]
        self.hem=self.belt-45
        self.bheight=[41,37,50,42,60,47,58,55][i]
        self.heel=[170,265,155,328,277,217,360,228][i]
        # Work on a welded *copy*. Parts in the delivered model remain independent.
        v,f,n=m.combined(['Body','Head'])
        ident,back,remap=np.unique(np.round(v,4),axis=0,return_index=True,return_inverse=True)
        self.v=v[back];self.f=remap.ravel()[f];self.n=unit(n[back])
        self.armtag=np.r_[(np.abs(p.body.v[:,0])>self.half+95)&(p.body.v[:,2]>self.s-145.),np.zeros(len(v)-len(p.body.v),dtype=bool)][back]
        self.lin=np.linspace(0,1,120,endpoint=False)*2*PI
        self.yd=20.
    def arm_at(self,side,z):
        tag='_r' if side>0 else '_l'
        s,e,w=(self.j[j+tag] for j in ['upperarm','lowerarm','hand'])
        x=np.interp(z,[w[2],e[2],s[2]],[w[0],e[0],s[0]])
        y=np.interp(z,[w[2],e[2],s[2]],[w[1],e[1],s[1]])
        return np.stack((x,y,z),axis=-1)
    def leg_at(self,side,z):
        tag='_r' if side>0 else '_l'
        s,e,w=(self.j[j+tag] for j in ['thigh','calf','foot'])
        x=np.interp(z,[w[2],e[2],s[2]],[w[0],e[0],s[0]])
        y=np.interp(z,[w[2],e[2],s[2]],[w[1],e[1],s[1]])
        return np.stack((x,y,z),axis=-1)
    def split(self,v):
        x,y,z=v.T
        center=np.where(x[:,None]>0,self.arm_at(1,z),self.arm_at(-1,z))
        return norm(center-v),center
    def proportion(self,v):
        # Oriented Voronoi around the arm axis, tightened at the wrist.
        dist,c=self.split(v)
        x,y,z=v.T
        r=lerp_key(z,[(self.wrist-170,56.),(self.wrist,45.),(self.wrist+115,62.),
                       (self.elbow,58.),(self.s-130,67.),(self.s,80.)])
        r*=1.+[.0,-.03,-.08,.07,.28,.04,.13,.01][self.i]
        return np.minimum(r-dist,np.abs(x)-.48*self.half)
    def base(self):
        v=self.v;f=self.f;m=self.m;i=self.i
        x,y,z=v.T;absx=abs(x)
        delta=self.proportion(v)
        arm=ramp(-10,11,delta)
        dist,axis=self.split(v)
        radial=unit(v-axis)
        main=unit(np.c_[x,y-15.,z*0.])
        # Shoulder and side-seam roll are sampled on the bare figure, not on
        # a faceted tube proxy. The normal field is unbroken below the collar.
        a=np.arctan2(x,y-15.)
        u=(z-self.belt)/(self.s-self.belt)
        fade=ramp(self.s+48,self.s-68,z)*ramp(self.hem,self.belt+12,z)
        neck=self.s+[51.,62.,71.,64.,56.,50.,67.,53.][i]
        # Remove forearms from lower clothing patterns by pose-space region,
        # not a height-only cut. The close arm/waist sections are separated.
        armzone=np.where(z>self.s-194,ramp(.62*self.half,1.19*self.half,absx),arm)
        neararm=(dist<76.)&(z>self.wrist-163)&(absx>self.half)
        armzone=np.where(neararm&(z<self.elbow+45.),1.,armzone)
        shirt_edge=np.where(delta>0.,self.cuff,self.hem)
        boundary=np.minimum(neck-z-18.*ramp(0,54,y),z-shirt_edge)
        thickness=2.45
        fold=3.5*np.sin(14*a+1.1*u+.8*np.sin(8*u+4*a))+.9*np.cos(26*a-3*u)
        offset=[12,14,13.,12.,11.,15.,10.,17.][i]+fold*fade
        off=offset+6.*bell(u,.24,.13)*(.74+.26*np.sin(7.*a))
        # Shaped yoke and sleeves. Gathers converge at the actual cuff plane.
        angle=np.arctan2((x-axis[:,0])*np.sign(x),y-axis[:,1])
        fr=(z-self.cuff)/(self.s-self.cuff)
        fluted=np.sin(7.0*angle+3.1*fr+1.2*np.cos(4.8*fr+2*angle))
        bunch=(5.8*bell(z,self.cuff+29.,15)+4.6*bell(z,self.cuff+62.,17))*np.sin(((z-self.cuff)/10.)+2.7*np.cos(angle))
        sleeve=12.+[9.,12.,23.,11.,7.,18.,8.,20.][i]*bell(fr,.24,.248)+fluted*(3.+2.*bell(fr,.16,.4))+bunch
        sleeve+=8.*bell(fr,.85,.16)
        innerarm=ramp(.95,.43,np.sign(x)*radial[:,0]+.97)
        sleeve*=1.-.67*innerarm*ramp(.06,.34,fr)
        if self.female:off=mix(off,7.8+fold*.14,ramp(106.,19.,abs(z-self.belt)))
        off=mix(off,sleeve,armzone)
        off+=(1. if self.female else 5.)*ramp(0,1,fade)*bell(u,.08,.11)
        direct=unit(mix(self.n,main,(.27*(1-armzone)*fade)[:,None]))
        direct=unit(mix(direct,radial,(armzone*ramp(self.s,self.s-156,z)*.64)[:,None]))
        axillary=bell(z,self.s-99.,60.)*bell(absx,self.half-8,49.)*bell(y,-21,76)
        off=mix(off,6.8,axillary)
        direct=unit(mix(direct,self.n,axillary[:,None]))
        v0=v+direct*off[:,None]
        # Ease the cloth over the sternum and over the back-waist hollow.
        v0[:,1]+=ramp(42.,81.,y)*bell(x,0,54.)*bell(z,self.s-124.,85.)*(20. if self.female else 6.)
        v0[:,1]-=ramp(-22,-53,y)*bell(x,0,52.)*6.
        v0=smooth(v0,f,6,.36,ramp(self.hem-85.,self.belt+14,z)[:,None])
        v0=smooth(v0,f,10,.39,axillary[:,None])
        normal=vnorm(v0,f)
        ref,idx=clip_pattern(m,'Clothes.Shirt',v0,v0-normal*thickness,f,boundary)
        self.shirt=(ref,idx)
        self.shirt_mask=self.proportion(ref)
        # Pants below the waist. Retain the original crotch connectivity.
        h=self.belt+13.
        hem=self.ankle+25.
        # Follow the arm chain to the tip of the fingers.
        hand=np.where(x[:,None]>0,self.arm_at(1,z),self.arm_at(-1,z))
        region=self.proportion(v)
        tag=absx-np.where(x>=0,hand[:,0],-hand[:,0])
        no_hand=np.minimum(absx-self.half*.96,tag+56.)
        no_hand=np.where(z<self.wrist-204.,-99.,np.maximum(no_hand,region))
        boundary=np.minimum.reduce([h-z,z-hem,-no_hand])
        foot=np.where(x[:,None]>0,self.leg_at(1,z),self.leg_at(-1,z))
        leg=unit(v-foot)
        ang=np.arctan2(x-foot[:,0],y-foot[:,1])
        knee=self.j['calf_r'][2]
        base=(10.1-(1.8*ramp(self.h+64,self.belt-18,z) if self.female else 0.))+[1.,4.,1.,4.,7.,5.,2.,7.][i]*ramp(self.h+26,self.h-80,z)
        # Alternating compression and tension folds near the knee and top of boot.
        boot=self.heel
        fold=3.5*np.sin(ang*6.+z*.014)+1.6*np.cos(ang*12.-z*.023)
        folds=bell(z,knee+25,68.)*4.*np.cos(z*.085+3.*np.sin(ang))
        folds+=bell(z,boot+31.,41)*(7.+5.2*np.cos(ang*2.2+z*.126))
        base+=ramp(self.h-31,self.h-125,z)*(fold+folds)
        base*=1.-ramp(52,14,absx)*ramp(knee+75,self.h-69,z)*.69
        d=unit(mix(self.n,leg,(.47*ramp(self.h-50,self.h-160,z))[:,None]))
        v1=smooth(v+d*base[:,None],f,4,.36)
        v1[:,1]+=ramp(80.,115.,v[:,1])*bell(x,0,38.)*ramp(self.h-140.,self.h, z)*7.8
        # Keep the inner seams apart where both cloth layers return.
        inner=ramp(42.,3.,absx)*ramp(self.h-35.,self.h-149.,z)
        ease=ramp(76.,9.,absx)*bell(z,self.h-109.,115.)
        v1[:,2]-=ease*29.
        v1[:,1]+=np.tanh((y-21.)/32.)*ease*12.
        v1[:,0]=mix(v1[:,0],x*.62,ramp(48.,8.,absx)*ramp(self.h-39.,self.h-123.,z))
        v1=smooth(v1,f,12,.40,ease[:,None])
        d=vnorm(v1,f)
        self.pants=clip_pattern(m,'Clothes.Breeches',v1,v1-d*2.4,f,boundary)
        # Capture only garment outer faces when locating seams.
        self.coverage()
    def coverage(self):
        v,f=self.shirt
        # Front and back for attached plackets, straps, panel edges.
        # Separate the two hanging cuffs from the torso by connectivity before
        # measuring a waist. In a long sleeve the forearm crosses the belt height.
        from scipy.sparse.csgraph import connected_components
        active=(v[:,2]<self.s-135.)
        edges=f[active[f].all(1)]
        _,group=connected_components(adjacent(v,edges),directed=False)
        mid=np.argmin(abs(v[:,0])+abs(v[:,2]-self.belt)+.02*abs(v[:,1]))
        near=np.where(active,group==group[mid],(self.proportion(v)<-2)|(abs(v[:,0])<self.half*.8)|(v[:,2]>self.s-93))
        self.armcloth=~near
        mask=near[f].all(1)
        self.chest=[]
        for side in [1,-1]:
            data=surface_depth((v-Z*self.belt)*[1,side,1],f,2,290,240,630)
            base=surface_depth((self.v-Z*self.belt)*[1,side,1],self.f,2,290,240,630)
            data=np.maximum(data,np.where(base>-290.,base+6.2,-300.))
            self.chest.append(gaussian_filter(fill(data),(3.1,3.0))*side)
        # A cylindrical section in azimuth / height for belts, skirts and lapels.
        self.rbody=self.polar_surface(v,f[mask],self.belt,95,541)
        v,f=self.pants
        self.rleg=self.polar_surface(v,f,self.belt,450,100)
    def polar_surface(self,v,f,h,bot,top):
        x,y,z=v.T
        angle=np.arctan2(x,y-self.yd)
        q=np.c_[angle*100,np.hypot(x,y-self.yd),z-h]
        skip=np.ptp(angle[f],axis=1)>PI
        extra=q[f[skip]].copy()
        extra[:,:,0]%=2*PI*100;start=len(q)
        q=np.vstack((q,extra.reshape(-1,3),extra.reshape(-1,3)-X*(200*PI)))
        faces=np.vstack((f[~skip],start+np.arange(6*len(extra)).reshape(-1,3)))
        r=surface_depth(q,faces,1,325,bot,top)
        return gaussian_filter(fill(r),[4.2,3.3])
    def radius(self,a,z):
        a,z=np.broadcast_arrays(a,z)
        h=z-self.belt
        def get(field,index):
            return map_coordinates(field,[(h+index).ravel(),(reflect(a)*100+325).ravel()],order=1,mode='nearest').reshape(h.shape)
        return mix(get(self.rleg,450),get(self.rbody,95),ramp(-41.,1.,h))
    def at(self,a,z,ease=0.):
        a,z=np.broadcast_arrays(a,z)
        return polar(a)*(self.radius(a,z)+ease)[...,None]+z[...,None]*Z+self.yd*Y
    def at_x(self,x,z,ease=0.,back=False):
        x,z=np.broadcast_arrays(x,z)
        depth=map_coordinates(self.chest[int(back)],[((z-self.belt+240)*2).ravel(),((x+290)*2).ravel()],order=1,mode='nearest').reshape(x.shape)
        return np.stack((x,depth+(-ease if back else ease),z),axis=-1)
    def band(self,key,zc,halfwidth,offset,t=3.,ridge=True):
        a=self.lin
        height=np.linspace(-1,1,9)[:,None]
        z=zc+height*halfwidth
        v=self.at(a,z,offset+1.85*(1-height**2))
        ring(self.m,key,v,t)
        if ridge:
            for row in v[[0,-1]]:path_ring(self.m,key,row,1.65)
        return v
    def sample_limb(self,key,side,height,radius=5.,which='arm',angle=None):
        v,f=(self.v,self.f) if which=='skin' else self.shirt if which=='arm' else self.pants
        at=self.arm_at if which in ('arm','skin') else self.leg_at
        q=v-at(side,v[:,2])
        theta=np.arctan2(q[:,0],q[:,1]);r=norm(q)
        rad=96. if which in ('arm','skin') else 124.
        valid=(r<rad)&(v[:,0]*side>0.)
        if which=="skin":valid&=self.armtag
        if which=="arm":valid&=(self.armcloth|(v[:,2]>self.s-135.))
        tri=f[valid[f].all(1)]
        start=int(np.floor(np.min(height)))
        levels=int(np.ceil(np.max(height)-start))+90
        plane=np.c_[theta*100,r,v[:,2]-start]
        jump=np.ptp(theta[tri],axis=1)>PI
        sep=plane[tri[jump]].copy()
        sep[:,:,0]%=2*PI*100
        points=np.vstack((plane,sep.reshape(-1,3),sep.reshape(-1,3)-X*(200*PI)))
        t=np.vstack((tri[~jump],len(plane)+np.arange(len(sep)*6).reshape(-1,3)))
        field=gaussian_filter(fill(surface_depth(points,t,1,325,55,levels)),(4.,5.))
        a,z=np.broadcast_arrays(self.lin if angle is None else angle,height)
        rings=map_coordinates(field,[(z-start+55).ravel(),(reflect(a)*100+325).ravel()],order=1,mode='nearest').reshape(a.shape)
        return at(side,z)+polar(a)*(rings+radius)[...,None]

    def boots(self):
        m=self.m;i=self.i
        # A last is fitted independently to the projected sole of each foot.
        angle=np.linspace(0,2*PI,80,endpoint=False)
        for side in [-1,1]:
            suffix='_r' if side>0 else '_l'
            pivot=self.j['foot'+suffix]*[1,1,0]
            ahead=unit((self.j['ball'+suffix]-pivot)*[1,1,0])
            outer=np.cross(ahead,Z);foot=self.v[(self.v[:,2]<110.)&(self.v[:,0]*side>0)]-pivot
            dx=foot@outer;dy=foot@ahead
            width=max(abs(dx.min()),dx.max())+14.5+(3 if i in (4,6) else 0.)
            rear=-dy.min()+12;toe=dy.max()+18.
            x=np.sign(np.sin(angle))*np.abs(np.sin(angle))**.743
            y=np.sign(np.cos(angle))*np.abs(np.cos(angle))**.743
            def loop(height,front,back,r,bulge=0.,slope=0.):
                scale=width*r
                v=(y+1)*.5
                d=-rear*back*(1-v)+toe*front*v
                lateral=x*scale*(.828+.171*v+bulge*np.sin(PI*v*1.4)**2)
                z=height+slope*(v**2)
                return pivot+outer*lateral[:,None]+ahead*d[:,None]+Z*z[:,None]
            key='Boots.Last'
            sole=[loop(-19,1.001,1.,.985,.035,3),loop(-16,1.02,1.035,1.029,.035,3),
                  loop(-7,1.02,1.035,1.029,.035,3),loop(-4.7,1.,1.,1.,.035,3)]
            sweep(m,'Boots.Sole',sole,flip=True)
            path_ring(m,'Boots.Welt',sole[-2],2.25)
            # Seamless quarters and instep rise into the boot shaft.
            top=self.heel
            tall=np.linspace(126.,top,24)[:,None]
            shaft=self.sample_limb(key,side,tall,10.,'leg',angle)
            shoe=[loop(-5.7,1.,.996,1.,.053,3.),loop(10,1.,1.,1.,.049,2.),
                  loop(28,.99,1.,1.,.056,7.),loop(48,.951,.992,.979,.056,5.),
                  loop(64,.623,.99,.936,.058,-3.),loop(78,.474,1.,.898,.07,-3.),
                  loop(94,.348,.999,.869,.079,0.),loop(109,.310,.989,.835,.06,0.)]
            # Match the heel-to-toe basis to the limb section without twisting the throat.
            yaw=math.atan2(ahead[0],ahead[1])
            shaft=self.sample_limb(key,side,tall,10.,'leg',angle+yaw)
            ankle=np.concatenate((np.asarray(shoe),shaft),axis=0)
            ankle[7:12]=gaussian_filter1d(ankle,1.1,axis=0)[7:12]
            ring(m,key,ankle,3.7)
            path_ring(m,'Boots.Welt',shoe[2],1.32)
            for a in [-.84,.84]:
                j=round((a/(2*PI))*len(angle))
                stitch(m,'Boots.Piping',ankle[3:,j],1.3)
            bandt=np.linspace(0,1,11)[:,None]
            rim=top-34+bandt*39+6*np.cos(angle)[None,:]
            border=self.sample_limb(key,side,rim,16.+3*np.sin(PI*bandt),'leg',angle+yaw)
            ring(m,'Boots.Top',border,5.)
            for row in border[[0,-1]]:path_ring(m,'Boots.Piping',row,2.08)
            # Front cord crosses the throat. Eyelets are located on the boot surface.
            for j in range(5,len(ankle)-2,4 if top>235 else 6):
                length=3 if j+3<len(ankle) else 2
                for sign in [-1,1]:
                    knot=ankle[j,sign*5]+ahead*3
                    ellipsoid(m,'Boots.Fasten',knot,[3.,3.,3.],steps=12,stacks=8)
                    end=ankle[j+length,-sign*5]+ahead*3
                    middle=ankle[j+length//2,0]+ahead*(3.+1.1*sign)
                    tube(m,'Boots.Fasten',[knot,middle,end],1.72,steps=11,cols=7)
    def neckband(self):
        m=self.m;i=self.i
        # Stand collar with shaped front opening and a real inside return.
        a=np.linspace(0,2*PI,88,endpoint=False)[None,:]
        u=np.linspace(0,1,17)[:,None]
        elev=[68.,73.,88.,81.,78.,71.,115.,84.][i]
        front=bell(reflect(a),0.,.48)
        higher=1.-.73*front
        z=self.s+6.+u*elev*higher-31.*front*(1.-u)
        w=[96.,92.,88.,107.,122.,102.,118.,105.][i]
        radius=[52.,49.,49.,54.,67.,56.,61.,56.][i]
        rx=mix(w,radius,ramp(-.07,.89,u))+3.*ramp(.86,1.,u)
        ry=mix(99. if self.female else 114.,radius+11,ramp(0.,.75,u))+4.*np.sin(u*PI)
        q=-11.+8.*u
        if i in (2,3,6):ry=ry+5.
        pts=np.stack(np.broadcast_arrays(rx*np.sin(a),q+ry*np.cos(a),z),axis=2)
        # Softly fitted lower edge settles onto the shoulder slope.
        # Start at the actual contour cut into the shirt. Lines near the
        # shoulder return to the same neckline around the entire circumference.
        v,f=self.shirt
        edges=np.stack((f,f[:,[1,2,0]]),axis=2).reshape(-1,2)
        _,first,counts=np.unique(np.sort(edges,axis=1),axis=0,return_index=True,return_counts=True)
        seam=v[edges[first[counts==1],0]]
        seam=seam[seam[:,2]>self.s-34.]
        alpha=np.arctan2(seam[:,0],seam[:,1])
        origin=np.stack([np.interp(a.ravel(),alpha,component,period=2*PI) for component in seam.T],axis=1)
        origin=gaussian_filter1d(origin,1.,axis=0,mode='wrap')
        if i==6:
            origin[:,2]+=1.35
        cloth_height=[19.,21.,38.,44.,35.,32.,48.,34.][i]
        flare=[2.,3.,1.,7.,6.,6.,2.,5.][i]
        inward=unit(origin*[1.,1.,0.])
        g=front.ravel()[:,None]
        delta=cloth_height*(1.-.59*g)+ramp(.11,.48,g)*(1.-ramp(.54,.89,g))*(21. if i in (4,5,7) else 5.)
        pts=origin[None,:,:]+Z*(delta[None]*u[...,None]-3.8)
        pts+=inward[None]*(1.3+u[...,None]**1.8*(flare+5.*g[None]))
        if i==6:pts[:,:,0]*=(1.-.25*u)
        pts+=inward[None]*np.exp(-(u[...,None]/.23)**2)*4.2
        if i in (0,2,4,5,7):pts[:,:,2]-=u*7.*np.sin(a)**2
        ring(m,'Clothes.Neck',pts,3.1)
        path_ring(m,'Clothes.Neck',pts[-1],2.2)
        if i in (2,6,7):path_ring(m,'Clothes.Neck',pts[-3],1.38)
    def cuffs(self):
        m=self.m;i=self.i
        for side in [-1,1]:
            a=self.lin
            level=self.cuff
            for j in range(2 if i in (0,1,3,4,5) else 1):
                # Softly bulged section flows into a doubled rolled hem.
                v=np.linspace(0,1,13)[:,None]
                rim=level-7+29.*j if i in (0,1,3,4,5) else level-10
                spread=33. if i in (0,1,3,4,5) else 47.
                z=rim+spread*v+4.5*np.sin(a*3.+.7*j)+2.*np.cos(a)+2.25*np.sin(a*5+2.*v+i)+5.*np.sin(a-side*i)*j
                offset=4.9+(4.8 if i in (0,1,3,4,5) else 3.1)*np.sin(v*PI)**.86
                rows=self.sample_limb('Cuff',side,z,offset,'arm')
                ring(m,'Clothes.Cuff',rows,4.6)
                for row in rows[[0,-1]]:path_ring(m,'Clothes.Cuff',row,1.5)
    def under(self):
        self.boots();self.neckband();self.cuffs()
        self.belt_ease=12.0 if self.female else (16. if self.i!=4 else 20.)
        self.band('Clothes.Sash',self.belt,self.bheight*.5,self.belt_ease,3.8)

    def lower(self,a,u,shift=0.,end=None):
        """Fit a lower panel from a waist arc to a hem, maintaining clearance
        near the hands while releasing the cloth below them."""
        i=self.i;m=self.m
        a,u=np.broadcast_arrays(a,u)
        front=np.cos(a);side=np.sin(a)
        fall=[231,649,154,576,857,753,691,242][i]
        extent=(self.belt-(fall if end is None else end))*u
        z=self.belt+6.-extent
        z+=u**2*(9.*np.cos(5*a+i)+6.*np.cos(3*a+.4*i))
        # Eight different cuts including the high riding front and split robe.
        if i==1:z+=u**3*(67*front+28*np.sin(a))
        if i==2:z+=u**3*29*np.cos(2*a+.55)
        if i==3:z+=u**2*(143*front-53*np.sin(a))
        if i==4:z+=u**2*15*front
        if i==5:z+=u**3*(5*np.cos(3*a)-33.*abs(front)**2)
        if i==6:z+=u**2*46*front
        if i==7:z+=u**2*(71*front+20*np.sin(a))
        anchor=self.radius(a,self.belt-11.)
        hips=self.radius(a,self.belt+np.clip(-extent,-212 if self.female else -167,-1))
        h=gaussian_filter1d(hips,1.1,axis=1,mode='nearest') if hips.ndim==2 else hips
        # Distinct transverse and front profiles over the hips and knees.
        release=ramp(48.,227.,extent)
        apex=np.maximum(h,anchor+.156*np.minimum(extent,180.))
        width=[192,179,193,196,206,194,212,192][i]*self.scale
        depth=[151,152,157,145,172,147,177,157][i]*self.scale
        # Maintain a broad rear sweep while the apron front is flatter.
        base=1./np.sqrt((side/width)**2+(front/depth)**2)
        bottom=mix(np.maximum(apex,anchor),np.maximum(apex,base),release)
        broad=[97,24,123,47,0,0,28,117][i]*ramp(276.,max(365.,self.belt-fall),extent)**1.12
        fold=(np.sin([16,18,22,15,12,14,14,18][i]*a+.94*u+.77*np.sin(5*a+i))+
              .38*np.sin(27*a-1.4*u+i)+.32*np.sin(8*a+2*u))
        fold*=ramp(41,316,extent)*[7.2,8.7,9.7,6.3,4.1,5.4,5.1,9.7][i]*(.42+.8*u)
        r=bottom+broad*(.76+.32*side**2)+fold+shift+8.5
        if self.female:r-=(4.+shift*.37)*ramp(110.,0.,extent)
        r+=4.7*bell(extent,47.,46.)*ramp(-.51,-.84,front)
        r+=np.maximum(0.,front)*ramp(65,223,extent)*12.
        # Relieve the side seam next to each open palm.
        r-=ramp(42,151,extent)*ramp(455,332,extent)*bell(abs(front),0,.38)*[6.,4.,6.,7.,4.,3.,11.,4.][i]
        if i==1:
            r+=ramp(160.,242.,extent)*bell(abs(front),0,.62)*12.
        if i==5:r+=bell(extent,273.,121.)*8.8
        r+=ramp(49,182,extent)*bell(abs(front),0,.53)*[1.,3.,1.,2.,6.,4.,3.,3.][i]
        r+=ramp(16,161,extent)*ramp(404,301,extent)*[11.,7.,10.,14.,1.,8.,1.,8.][i]
        if i in (4,5):
            r-=ramp(35,195,extent)*bell(abs(front),0,.65)*4.5
        if i==5:r-=ramp(171.,312.,extent)*(2.+2.*side*side)
        if self.female:
            # Hold the waist, then let the skirt follow each hip before it
            # flares. Avoid a cylinder or the repeated hard bulge of a bell.
            q=self.belt-z
            waist=self.radius(a,self.belt-5)+6.2
            span=[204.,197.,201.,210.][i]
            hipslope=np.sqrt((span*np.sin(a))**2+([150.,145.,152.,156.][i]*np.cos(a))**2)
            progress=lerp_key(q,[(0,0.),(58.,.255),(121.,.575),(209.,.862),(291.,1.),(420.,1.105)])
            early=mix(waist,hipslope,progress)
            actual=self.radius(a,np.maximum(self.belt-312,z))+10.1
            ease=np.maximum(early,actual)
            if ease.ndim==2:ease=gaussian_filter(ease,[1.46,1.25],mode='nearest')
            ease+=np.maximum(-front,0)*bell(q,41.,35.)*5.8
            ease+=shift*(.7+.3*ramp(-3,62,q))+fold*.62*ramp(50.,220.,q)
            r=mix(r,ease,ramp(520.,296.,q)*ramp(.2,.76,abs(side)))
        if i in (1,5):
            r+=bell(self.belt-z,302.,65.)*bell(abs(front),.28,.32)*5.
            r+=bell(self.belt-z,0.,19.)*bell(front,1.,.21)*3.
        return polar(a)*r[...,None]+self.yd*Y+z[...,None]*Z
    def skirt(self):
        m=self.m;i=self.i
        name='Clothes.Hem'
        a=np.linspace(-PI,PI,168,endpoint=False)[None,:]
        v=np.linspace(0.,1.,61)[:,None]
        robe=self.lower(a,v)
        if i==7:
            # Continuous under-tunic behind the parted robe, distinct from
            # the complete trousers beneath.
            inner=self.lower(a,v*.39,-3.)
            inner[:,:,2]-=26.*v**2
            ring(m,'Clothes.Tunic',inner,2.7)
            path_ring(m,'Clothes.Tunic',inner[-1],1.8)
            # Deep front split: expose the breeches between the two weighted panels.
            w=(.003+.29*v**2.42)*PI
            b=w+(2*PI-2*w)*np.linspace(0,1,159)[None,:]
            robe=self.lower(b,v)
            shell(m,name,robe,3.2,front=polar(b))
            for row in [robe[:,0],robe[:,-1],robe[-1]]:stitch(m,'Clothes.Edge',row,2.8)
            for q in [2,-3]:stitch(m,'Clothes.Edge',robe[:,q],1.6)
        else:
            ring(m,name,robe,2.7)
            for line in [robe[-1],robe[-3]]:path_ring(m,'Clothes.Edge',line,2.05 if i!=6 else 2.7)
        if i in (0,4):
            u=np.linspace(0,1,32)[None,:]
            angle=(u*2.-1)*(.79+.18*v)*getattr(self,'apron_width',1.)
            reach=([.69,0,0,0,.98,0,0,0][i])*(1.-.042*np.cos((u-.5)*PI*2))
            panel=self.lower(angle,v*reach,9.,end=340 if i==0 else 503)
            panel[:,:,2]+=v**3*(17.*np.abs(u-.5)**3)
            shell(m,'Clothes.Apron',panel,4.4,front=Y)
            for side in [0,-1]:stitch(m,'Clothes.Apron',panel[:,side],2.4)
            stitch(m,'Clothes.Apron',panel[-1],2.2)
            stitch(m,'Clothes.Apron',panel[-3],1.3)
        if i in (1,2,3):
            # A shorter overlapping outer skirt / riding panel.
            cut=[0,.79,.87,.81,0,.94,0,0][i]
            offset=getattr(self,'apron_turn',{1:-.27,2:.64,3:.13,5:.0}[i])
            extent={1:.21,2:.39,3:.45,5:.18}[i]
            edge=extent+v**1.45*(.25 if i!=3 else .43)
            angle=offset+edge+(2*PI-edge*2)*np.linspace(0,1,147)[None,:]
            panel=self.lower(angle,v*cut,5.7)
            shell(m,'Clothes.Overlap',panel,2.65,front=polar(angle))
            for row in [panel[:,0],panel[:,-1],panel[-1]]:stitch(m,'Clothes.Edge',row,2.05)
        if i==6:
            for j in range(10):
                # Curved faulds. Each plate overlaps its upper neighbour at the waist.
                angle=2*PI*j/10
                for step in range(2):
                    t=np.linspace(0.,1.,12)[:,None];u=np.linspace(-1,1,14)[None,:]
                    a=angle+u*(.288+.022*t)
                    g=self.lower(a,.074+.208*step+t*(.251-.023*u*u),21.-step*7.)
                    shell(m,'Clothes.Faulds',g,5.2,front=polar(a))
                    for row in [g[-1],g[:,0],g[:,-1]]:stitch(m,'Clothes.Faulds',row,2.1)
    def bib(self):
        m=self.m;i=self.i
        name='Clothes.Bib'
        H=self.s-self.belt
        # Leather, wrap and cloth patterns terminate on the same fitted waist.
        v=np.linspace(0,1,43)[:,None];u=np.linspace(-1,1,44)[None,:]
        width=[90,98,86,107,133,113,138,115][i]
        drop=[107.,120.,90.,73.,113.,27.,54.,44.][i]
        top=self.s-drop+u**2*15.
        z=mix(self.belt+11.,top,v)
        x=u*(width*((.83+.32*v if self.female else 1.15-.23*np.sin(v*PI*.84))))+3.*np.sin(2.*v)*u
        val=9.+np.cos(4.3*u+v*2.1)*1.1+1.8*v**2
        p=self.at_x(x,z,val)
        p=gaussian_filter(p,[.71,1.3,0])
        if i in (0,2,4):
            shell(m,name,p,4.1,front=Y)
            for line in [p[-1],p[-3],p[:,0],p[:,-1]]:stitch(m,name,line,2.2)
            # Symmetric strap starts above the bib, crosses the shoulder and
            # finishes in an X on the back. Both faces have an edge.
            for s in [-1,1]:
                w=[17,16,21,16,25,19,19,17][i]
                begin=p[-1,2 if s<0 else -3]
                strip=self.shoulder_path(s,begin,w,i!=2 and not getattr(self,'tied_apron',False))
                deep=np.array([0.,0.,1.])+np.zeros_like(strip)
                deep[:,:,1]=np.cos(np.linspace(0.,PI,len(strip)))[:,None]
                deep[:,:,2]=np.sin(np.linspace(0.,PI,len(strip)))[:,None]
                shell(m,'Clothes.Strap',strip,3.3,front=deep)
                for line in [strip[:,0],strip[:,-1]]:stitch(m,'Clothes.Strap',line,1.36)
                if i in (0,4):
                    c=strip[2,len(strip[0])//2]+Y*2.
                    self.buckle(c,w*.68,16.,2.3)
                    self.stud(begin+Z*6.+Y*3.,Y,4.3)
        if i in (1,3,5,7):self.vest()
    def shoulder_path(self,side,begin,width,crossback):
        # A pattern follows the front tangent plane, over the shoulder and
        # down the back, keeping both shoulder seams joined.
        top=self.s+39.
        w=np.linspace(-.5,.5,8)[None,:]*width
        f=np.linspace(0.,1.,31)[:,None]
        x0=begin[0];x1=side*self.half*.64
        end=-x1*.86 if crossback else x1*.835
        front=self.at_x(mix(x0,x1,f)+w,mix(begin[2]-12.,self.s+23.,f),10.8)
        back=self.at_x(mix(x1,end,f)+w,mix(self.s+23.,self.belt+16.,f),5.4+(3.6*bell(f,.57,.19) if crossback and side>0 else 0.),True)
        # A vertical ray against the shirt finds the true shoulder roof.
        v,t=self.shirt
        mask=(v[:,2]>self.s-15)[t].all(1)
        zmap=fill(surface_depth(np.c_[v[:,0],v[:,2]-self.s+100.,v[:,1]],t[mask],2,290,215,215))
        q=np.linspace(0,1,34)[1:-1,None]
        cap=mix(front[-1],back[0],q[...,None])
        data=map_coordinates(zmap,[(cap[:,:,1]+215.)*2,(cap[:,:,0]+290.)*2],order=1,mode='nearest')
        cap[:,:,2]=np.maximum(cap[:,:,2],self.s-100.+data+(13.1 if self.i==4 else 7.6))
        return gaussian_filter1d(np.concatenate((front,cap,back)),1.07,axis=0)
    def stud(self,at,normal,r=4.5,key='Equip.Fixings'):
        ellipsoid(self.m,key,at,[r,r,r*.71],basis(normal),steps=17,stacks=9)
    def buckle(self,c,w,h,wire=3.,axis=(X,Z,Y)):
        r,u,n=axis
        key='Equip.Buckles'
        a=np.arange(44)*2*PI/44
        def flat(f):return np.sign(f)*abs(f)**.33
        points=c+flat(np.sin(a))[:,None]*r*w+flat(np.cos(a))[:,None]*u*h
        path_ring(self.m,key,points,wire,cols=10)
        rod(self.m,key,c+u*h+n*wire*.4,c-u*h*.35+n*wire,wire*.74)
    def vest(self):
        m=self.m;i=self.i
        # Two front pieces with a curved scye and turned lapel. Unlike the
        # shirt these have a deliberate opening along the centre line.
        zt=np.linspace(0,1,53)[:,None];v=np.linspace(0.,1.,32)[None,:]
        for s in [-1.,1.]:
            span=self.half
            curve=lerp_key(zt,[(0.,.575 if self.female else .75),(.38,.68),(.64,.698),(.78,.695),(1.,.812)])*span
            mid=lerp_key(zt,[(0.,6.),(.36,10.),(.64,38. if i in (5,7) else 20.),(.82,51.),(1.,67.)])
            x=s*mix(mid,curve,v)
            z=self.belt+12.+zt*(self.s-self.belt+14.-21*v**2)
            vtx=self.at_x(x,z,9.+2.*np.sin(v*PI))
            shell(m,'Clothes.Vest',vtx,3.35,front=Y)
            for line in [vtx[:,0],vtx[:,-1]]:stitch(m,'Clothes.Vest',line,2.2)
            if i in (5,7):
                for k in range(7,31,5):self.stud(vtx[k,4]+Y*2.,Y,4.15)
            left=mix(mid,curve,v*.28)
            p=self.at_x(s*left,z,12.+3.6*np.sin(PI*v)+2.4*v)
            shell(m,'Clothes.Facing',p,2.15,front=Y)
            for line in [p[:,0],p[:,-1]]:stitch(m,'Clothes.Facing',line,1.5)
        v=np.linspace(0,1,44)[None,:];u=np.linspace(0,1,47)[:,None]
        w=((.57 if self.female else .68)+.062*np.sin(PI*u))*self.half
        x=(2*v-1)*w;z=self.belt+15.+u*(self.s-self.belt+15.)
        back=self.at_x(x,z,8.4,True)
        shell(m,'Clothes.VestBack',back,3.35,front=-Y)
        for line in [back[:,0],back[:,-1],back[:,22]]:stitch(m,'Clothes.VestBack',line,1.68)
        for s in [-1.,1.]:
            v=np.linspace(0,1,11)[None,:]
            start=self.at_x(s*self.half*.68,self.s-39.,13.)
            yoke=self.shoulder_path(s,start,.28*self.half,False)
            front=Y*np.cos(np.linspace(0.,PI,len(yoke)))[:,None,None]+Z*np.sin(np.linspace(0.,PI,len(yoke)))[:,None,None]
            shell(m,'Clothes.Yoke',yoke,3.4,front=front)
            for line in [yoke[:,0],yoke[:,-1]]:stitch(m,'Clothes.Yoke',line,1.7)

    def coats(self):
        self.skirt();self.bib();self.binding()
        if self.i in (1,3,6):self.mantle()
    def binding(self):
        # Asymmetric wrap, a split linen facing, or an open robe lapel.
        m=self.m;i=self.i;key='Clothes.Lapels'
        if i==6:return
        if i in (0,2,7):
            for side in [-1,1]:
                u=np.linspace(0.,1.,56)[:,None]
                t=np.linspace(-1.,1.,14)[None,:]
                start=[48.,0,51.,0.,0.,0.,0.,63.][i]
                end=[76,0,65.,0,0,0,0,16][i]
                span=[28,0,23.,0,0,0,0,25.][i]
                mid=self.s-self.belt
                stop=[self.s-(116. if side<0 else 68.),0,self.s-(105. if side<0 else 64.),0,0,0,0,self.belt+10.][i]
                a=side*start
                b=(-side*end if side<0 else -6.) if i!=7 else side*end
                x=mix(a,b,u**(1.23 if i==0 else 1.05))+t*(span if i==7 else (span*(1.10 if side<0 else .84)))*(1. if i==7 else 1.-.76*ramp(.73,.99,u))
                if i==7:x+=side*12.*np.sin(PI*u)
                z=mix(self.s+51.,stop,u)-t*side*6.
                if i!=7:z+=t*side*11.
                offset=10.+(5 if side<0 else 0)+np.sin(u*PI)*3.+1.8*np.sin(t*PI)
                if i==7:offset+=9.-ramp(.76,1.,u)*12.
                if i in (0,2):offset-=ramp(.68,.99,u)*(11. if side<0 else 6.)
                pts=self.at_x(x,z,offset)
                pts=gaussian_filter1d(pts,1.6,axis=0)
                pts[:,:,1]=np.maximum(pts[:,:,1],self.at_x(x,z,3.7)[:,:,1])
                shell(m,key,pts,3.1,front=Y)
                for j in [0,3,-1]:stitch(m,key,pts[:,j],1.56)
                if i==7:self.branch(pts[8:50],1.2)
        elif i in (1,3,4,5):
            for side in (-1,1):
                u=np.linspace(0,1,24)[:,None]
                t=np.linspace(-1,1,16)[None,:]
                # Folded points of individual linen collars.
                width=lerp_key(u,[(0.,18.),(.28,29.),(.62,23.),(1.,1.6)])
                x=side*(lerp_key(u,[(0.,59.),(.32,67.),(.74,48.),(1.,44.)])+width*t)
                z=self.s+55.-u*(165. if i==4 else 145.)+11.*t*(1-u)
                collar=self.at_x(x,z,15.+6.*np.sin(PI*u)+4.*np.cos(t*PI*.69))
                collar[:,:,2]+=np.maximum(0,.25-u)*49.
                collar=gaussian_filter1d(collar,1.12,axis=0)
                collar[:,:,1]=np.maximum(collar[:,:,1],self.at_x(x,z,10.5)[:,:,1])
                shell(m,key,collar,3.4,front=Y)
                for line in [collar[:,0],collar[:,-1],collar[-1]]:stitch(m,key,line,1.54)
                if i in (4,5):
                    v=np.linspace(0.,1.,30)[:,None]
                    x=side*mix(39.,7.,v)+t*8.5;z=self.s+20.-v*128.
                    fold=self.at_x(x,z,9.+np.sin(PI*v)*4.)
                    shell(m,key,fold,2.8,front=Y);stitch(m,key,fold[:,0],1.3)
        if i in (4,5,7):
            depth=7.5 if i!=7 else 13.
            low=87 if i==4 else 174
            for j in range(4):
                dz=self.s-low+23.*j
                half=(.42+j*.126)*(29. if i==4 else 33.)
                for side in [-1.,1.]:
                    track=np.linspace(-half*side,half*side,18)
                    p=self.at_x(track,np.linspace(dz,dz+19.,len(track)),depth+side*1.3)
                    stitch(m,'Clothes.Lacing',p,2.08)
                    self.stud(p[0],Y,3.8)
    def branch(self,strip,size=1.,key='Clothes.Brocade'):
        # Raised, shallow piping on the sewn panels. Leaves are solids,
        # constructed in the local frame of the actual fitted facing.
        m=self.m;length,width,_=strip.shape
        u=np.linspace(.025,.975,64)
        f=np.column_stack((np.linspace(.02,.98,len(u)),.5+.092*np.sin(u*PI*3.8)))
        def point(u,v):
            a=np.broadcast_arrays(np.asarray(u)*(length-1),np.asarray(v)*(width-1))
            return np.stack([map_coordinates(strip[:,:,k],a,order=1,mode='nearest') for k in range(3)],axis=-1)
        path=point(f[:,0],f[:,1])
        N=unit(np.cross(np.gradient(path,axis=0),point(f[:,0],.9)-point(f[:,0],.1)))
        N*=np.where(N[:,1:]@np.array([1.,0])>=0.,1.,-1.)[:,None]
        stitch(m,key,path+N*1.55,.96*size)
        for j in range(2,56,6):
            sign=1 if (j//6)%2==0 else -1
            a,b=f[j]
            t=np.linspace(0.,1.,11);p=point(a+t*.083,b+sign*.33*t**1.22)
            tube(m,key,p+N[j]*1.7,[.32,2.9*size,.17],[.19,1.5*size,.21],pole=N[j],cols=9)
    def mantle(self):
        i=self.i;m=self.m
        key='Cover.Mantle'
        # Collar to shoulder, then hanging outside the sleeves. Angle opens
        # in front at the clasp. The rear depth varies by character.
        a=np.linspace(.0,2*PI,157)
        t=np.linspace(0,1,37)[:,None]
        spread={1:46.,3:43.,6:30.}[i]
        height={1:93.,3:105.,6:89.}[i]
        depth={1:165.,3:184.,6:151.}[i]
        width=self.half+(122. if i!=6 else 146.)
        begin={1:66.,3:77.,6:94.}[i]
        opening=lerp_key(t,[(0.,.1),(.27,.11),(.54,.028),(1.,.56 if i!=6 else .92)])
        angle=opening+(2*PI-2*opening)*a/(2*PI)
        front=np.cos(angle);sides=np.sin(angle)
        z0=lerp_key(t,[(0.,height),(.19,height+5.),(.37,height-13.),(.54,59.),(.73,19.),(.9,-47.),(1.,-105.)])
        rx=lerp_key(t,[(0.,begin),(.22,begin+23.),(.39,self.half*.97),(.57,self.half+47.),(.72,width-35),(.88,width-14),(1.,width)])
        ry=lerp_key(t,[(0.,begin+8.),(.25,begin+41.),(.46,138.),(.67,168.),(1.,197.)])
        folds=4.*np.sin(angle*8.+t*1.83)+2.2*np.cos(12*angle-t*4.)
        rr=1.+(np.cos(PI*t*8.+1.5*np.sin(angle*3.))*.051)*(1-t)**.64
        x=(rx+folds)*rr*sides
        y=(ry+folds)*rr*front-5.+13.*t
        z=self.s+z0-(27.+t*65.)*ramp(.48,1.,front)
        z-=t**4*(40*bell(front,-1.,.65)+16.*np.sin(angle*5.+i))
        if i==3:z+=t*t*sides*73.
        if i==1:
            z+=t**3*(49.*sides+15.);x+=t*12.*np.square(front)
        if i==6:z+=t**2*26.*sides
        # Generous cusp at the acromion; taper into the open front.
        z+=ramp(.11,.66,t)*ramp(1.,.58,t)*31.5*abs(sides)
        z+=16.*(1.-t)*ramp(.4,1.,sides**2)
        if i in (1,3,6):x+={1:14.,3:29.,6:19.}[i]*sides*ramp(.5,.94,t)
        if i==6:
            # The gorget terminates medial to the shoulder plates.
            wn=lerp_key(t,[(0.,86.),(.23,94.),(.59,147.),(1.,157.)])
            dn=lerp_key(t,[(0.,99.),(.36,130.),(.76,171.),(1.,186.)])
            x=wn*sides
            y=-7.+dn*front+7.*t
            z=self.s+134.-t**1.47*(71.+88.*np.maximum(0,front))-22.*ramp(.46,1.,front)
            z+=8.*np.sin(t*PI*3.+angle*2.)*t
            lo=bell(front,0.,.32)
            z+=lo*(18.*t-28.*t**2)
        rows=np.stack((x,y,z),axis=2)
        guide=polar(angle)+Z*ramp(.87,.38,t)[...,None]
        shell(m,key,rows,5.,front=guide)
        for edge in [rows[:,0],rows[:,-1],rows[0],rows[-1],rows[-3]]:stitch(m,'Cover.Braid',edge,2.45)
        for k in (1,-1):
            xedge=rows[-1,14 if k==1 else -15]
            self.stud(xedge,unit(xedge-Z*xedge[2]),6.5,'Cover.Braid')
        # A separate back cloak follows gravity. Both columns join the mantle
        # at the shoulder seam. Offset remains available for the hanging hair.
        u=np.linspace(-1.,1.,95)[None,:]
        v=np.linspace(0.,1.,55)[:,None]
        w=lerp_key(v,[(0.,self.half-.2),(.15,self.half+34.),(.49,self.half+39.),(1.,width+44.)])
        fall={1:567.,3:842.,6:1113.}[i]
        z=self.s+37.-v*(fall+45.*np.cos(PI*u*.72)+38.*np.sin(u*4.+i)+14*np.cos(13.*u))
        ripple=15.*np.sin(u*PI*5+1.9*v)+5.*np.sin(u*PI*11-2*v)
        curve=lerp_key(v,[(0.,112.),(.14,151.),(.45,160.),(.7,186.),(1.,239.)])
        x=u*w+11*np.sin(PI*v)*v
        y=-curve+u*u*(21.+22*v)+ripple*(.38+.69*v)-ramp(.23,0.,v)*(28 if i==6 else 18)
        # Fold the cloak over its own waist layers instead of intersecting
        # the back plates. Preserve the shoulder and hem attachment widths.
        clearance=39. if i==6 else 18. if i==3 else 16.
        y-=ramp(.166,.37,v)*ramp(.96,.67,v)*clearance
        if i==6:y-=ramp(.29,.49,v)*ramp(.874,.7,v)*18.
        if i==3:z+=u*78.*v**2
        cloth=np.stack(np.broadcast_arrays(x,y,z),2)
        if hasattr(self,'cut_cape'):cloth=self.cut_cape(cloth,u,v)
        shell(m,'Cover.Cape',cloth,4.6,front=-Y)
        for row in [cloth[:,0],cloth[:,-1],cloth[-1],cloth[-3]]:stitch(m,'Cover.Braid',row,2.65)
        # Attach the pin to both sides of the front opening.
        t=23 if i!=6 else 29
        c=(rows[t,0]+rows[t,-1])*.5+Y*5.
        if i==6:
            c=self.at_x(0.,self.s-28.,51.0)
            for side in (-1,1):tube(m,'Cover.Braid',[c,c+[26*side,-11.,36.],c+[55*side,-38.,65.]],4.,steps=16)
        self.brooch(c,Y,26. if i==1 else 30. if i==6 else 23.,i==6)
        if i!=6:
            for s in (-1.,1.):
                tube(m,'Cover.Cord',[c,c+[32*s,14,-18.],c+[25*s,16,-34],c+[0,11,-9]],
                     3.15,steps=21,cols=11)
                tube(m,'Cover.Cord',[c,c+[8*s,7,-44.],c+[19*s,11,-106.+s*14]],3.,steps=18)
    def brooch(self,c,normal,r,star=False,key='Equip.Clasp'):
        m=self.m;u,v,n=basis(normal)
        ellipsoid(m,key,c,[r,r,r*.28],(u,v,n),steps=32)
        torus(m,key,c+n*(r*.215),n,r*.89,r*.098)
        torus(m,key,c+n*(r*.285),n,r*.56,r*.049)
        ellipsoid(m,key,c+n*r*.31,[r*.33,r*.33,r*.19],(u,v,n),steps=20)
        order=8 if star else 6
        for j in range(order):
            a=2*PI*j/order
            q=u*np.sin(a)+v*np.cos(a);b=u*np.cos(a)-v*np.sin(a)
            tip=(1.28 if j%2 else 1.8) if star else .81
            tube(m,key,[c+n*r*.33+q*r*.25,c+n*r*.38+q*r*.53,c+n*r*.27+q*r*tip],
              [.5,r*.153,.29],[.33,r*.095,.23],pole=n,steps=10,cols=8)

    def armwear(self):
        m=self.m;i=self.i
        for side in (-1.,1.):
            # Side contour is measured over the actual forearm, independent of shirt size.
            key='Equip.Bracer'
            if i in (3,4,6) or (i==1 and side==-1):
                t=np.linspace(0.,1.,23)[:,None];a=self.lin[None,:]
                top=self.cuff-25 if i!=6 else self.elbow-53
                if i==1:top=self.wrist+82.
                height=self.wrist+4.+t*(top-self.wrist-3.)
                z=height+5.5*np.sin(2*a+side*.4)*t
                arm=self.arm_at(side,z)
                radius=lerp_key(t,[(0,40.),(.23,42.),(.72,54.),(1.,58.)])
                if i==4:radius*=1.19
                if i==1:radius*=.96
                if i==6:radius*=1.35
                rows=arm+polar(a)*(radius+3.4*np.sin(a*3.+.3))[...,None]
                measured=self.sample_limb(key,side,z,11.7,'skin')
                direct=unit(rows-arm)
                base=np.maximum(norm(measured-arm),radius)
                rows=arm+direct*(base+1.27*np.sin(3.*a))[...,None]
                if i==6:
                    gauntlet=self.sample_limb(key,side,z,9.+9.*bell(z,self.cuff+19.,46.),'arm')
                    rows=arm+direct*np.maximum(norm(gauntlet-arm),norm(rows-arm))[...,None]
                ring(m,key,rows,4.9)
                for j in [0,2,-1,-3]:
                    path_ring(m,key,rows[j],2.17)
                mid=rows[len(rows)//2,0]
                for q in [.32,.76]:
                    ridge=(q+.044*np.sin(a+side*2))*22
                    t1=ridge.ravel();j=np.arange(len(t1))
                    line=np.stack([map_coordinates(rows[:,:,k],[t1,j],order=1,mode='nearest') for k in range(3)],axis=1)+polar(a.ravel())*3.
                    path_ring(m,key,line,4.45)
                    self.buckle(line[0]+Y*3.,12.,7.,1.5)
                if i==6:
                    for j in range(3):
                        pp=rows[3+5*j:11+5*j]
                        axis=unit(pp-self.arm_at(side,pp[:,:,2]))
                        theta=np.linspace(0,1,len(pp))[:,None,None]
                        hard=pp+axis*(10+7*theta)
                        ring(m,'Equip.Gauntlet',hard,4.2)
                        path_ring(m,'Equip.Gauntlet',hard[0],2.35)
            if i in (2,7):
                # Extra outer silk sleeve hangs from the arm. Top fitted,
                # release towards the underside of the cuff.
                n=28;t=np.linspace(0,1,n)[:,None];a=self.lin
                z=self.cuff+(self.s-self.cuff-157.)*(1-t)
                z=z+np.sin(a*2.+.74)*t*12.
                outer=7.+(6. if i==2 else 12.)*t+4.3*np.cos(7*a+3*t)*np.sin(PI*t)**2
                if i==7:outer+=t*t*24.
                row=self.sample_limb('Over',side,z,outer,'arm')
                row[:,:,2]-=(t**2.3)*(1-np.cos(a))*(28. if i==2 else 69.)
                row[:,:,1]-=t**2*(13 if i==2 else 37.)
                row[:,:,0]+=side*(14 if i==2 else 33)*t*t+side*3.*(1-t)
                key='Clothes.OverSleeve'
                ring(m,key,row,3.55)
                for line in [row[-1],row[-3],row[-4]]:path_ring(m,key,line,2.2)
                for j in [0,8,-10]:stitch(m,key,row[2:,j],1.75)
                self.branch(row[-20:-4,-18:-4],1.18,key)
    def armour(self):
        if self.i!=6:return
        m=self.m;key='Equip.Plate'
        # Articulated cuirass swept across the two rib arcs, independent of the cloak.
        t=np.linspace(0.,1.,27)[:,None];x=np.linspace(-1,1,54)[None,:]
        half=(.79+.08*np.sin(PI*t))*self.half
        z=mix(self.belt+25.+26*x*x,self.s-42.-66*x*x,t)
        arc=self.at_x(half*x,z,20.+13.*np.cos(x*PI/2.)+13.*np.sin(t*PI))
        arc[:,:,1]+=7.*bell(x,0,.115)
        shell(m,key,arc,7.4,front=Y)
        for line in [arc[:,0],arc[:,-1],arc[0],arc[-1],arc[:,27]]:stitch(m,key,line,2.95)
        for s in [-1.,1.]:
            for level in [0,1,2]:
                half=0.74-.22*level
                a=np.linspace(0,1,29)
                idx=(26*(half-.098*np.cos(a*PI))).astype(int)
                cols=(26+np.rint(25*s*a)).astype(int)
                q=arc[idx,cols]+Y*2.
                stitch(m,key,gaussian_filter1d(q,1.5,axis=0),2.2)
            # Open inboard edges return toward the chest and scapula. An
            # overhead saddle spans each shoulder without sealing through it.
            a=np.linspace(-.47,PI+.47,82)[None,:]
            for j in range(3):
                t=np.linspace(0,1,24)[:,None]
                rx=lerp_key(t,[(0.,84.),(.72,108.),(1.,116.)])-13*j
                ry=lerp_key(t,[(0.,121.),(.72,157.),(1.,159.)])-9*j
                center=self.half+30.+j*13.
                z=self.s+73.-j*61.-t*(125.-21.*j)-13.*np.cos(2*a)-t*18.*np.sin(a)**2
                if j==0:z-=np.sin(a)*18.
                pauldron=np.stack((s*(center+rx*np.sin(a)),-8+ry*np.cos(a),z),axis=2)
                if j==0:
                    cap=np.linspace(0,1,19,endpoint=False)[:,None]
                    k=np.sin(cap*PI/2)
                    top=np.stack(np.broadcast_arrays(s*(self.half-49.+(79.+84.*np.sin(a))*k),
                        -8+(67.+54*k)*np.cos(a),
                        self.s+116.-cap**1.65*(43.+13*np.cos(a*2)+np.sin(a)*18.)
                              +17.*np.sin(PI*cap)-11.*np.cos(a)**2*(1.-cap)),axis=2)
                    pauldron=np.concatenate([top,pauldron])
                pauldron=gaussian_filter1d(pauldron,1.28,axis=0)
                guide=pauldron-np.array([s*center,-8,self.s-75.-j*61])
                shell(m,'Equip.Pauldron',pauldron,5.85,front=guide)
                for row in [pauldron[-1],pauldron[-3],pauldron[:,0],pauldron[:,-1]]:
                    stitch(m,'Equip.Pauldron',row,2.65)
                for tag in [5,18,-6,-19]:
                    self.stud(pauldron[-2,tag],unit(guide[-2,tag]),4.4)
            a=self.lin[None,:]
            for h in [0.,1.]:
                q=np.linspace(0,1,48)
                p0=np.array([s*(self.half+59),113.,self.s+8.-11*h])
                p1=np.array([s*46.,177.,self.s-61.-18*h])
                path=mix(p0,p1,q[:,None])-Z*(np.sin(q*PI)*(51.+15*h))[:,None]
                stitch(m,'Equip.Chain',path,1.62)
                for j,k in enumerate(path[::2]):
                    axis=unit(Y+Z*(1 if j%2 else -.5))
                    torus(m,'Equip.Chain',k,axis,5.65,1.17,.86,steps=16,cols=6)
                self.stud(p1,Y,6.)
            for j in range(3):
                z=(self.heel-80+23*j)+np.linspace(0,26,8)[:,None]+3*np.cos(a)
                guard=self.sample_limb('Calf',s,z,18.-j*2.,'leg')
                ring(m,'Equip.Greaves',guard,4.2);path_ring(m,'Equip.Greaves',guard[-1],2.5)
    def accessories(self):
        # The sash holds a narrower working belt. Buckles, loops and drop
        # straps are solids and can be unloaded apart from the clothing.
        m=self.m;i=self.i
        height=self.bheight
        belt=self.band('Equip.Belt',self.belt-2.,height*.26,self.belt_ease+4.6,3.6,True)
        mid=belt[len(belt)//2,0]
        if i in (0,2,7):
            self.brooch(mid+Y*2.,Y,[16,0,22,0,0,0,0,21][i],i==7)
            for sign in [-1.,1.]:
                # Crossed tie with a freely hanging end.
                q=mid+sign*14*X
                path=[q,q+[45*sign,13,22],q+[57*sign,17,2],q+[27*sign,16,-9],q+[1*sign,2,-4]]
                tube(m,'Equip.Tie',path,[4.,11.,8.,7.,3.],2.8,pole=Y,roll=sign*.78,steps=30)
                path=[q,q+[19*sign,20,-29],q+[37*sign,19,-97],q+[29*sign,27,-170.+32*sign]]
                tube(m,'Equip.Tie',path,[4.,12.,11.,9.],2.1,pole=Y,roll=-.86*sign,steps=28)
        else:self.buckle(mid+Y*4.,32.,height*.345,3.65)
        for a in np.array([.54,1.31,2.12,2.92,-2.13,-1.41,-.58]):
            u=np.linspace(-.05,.05,7)[None,:]+a
            t=np.linspace(-1.,1.,11)[:,None]
            q=self.at(u,self.belt+t*height*.39,self.belt_ease+6.+3.*(1.-t*t))
            shell(m,'Equip.Loops',q,4.7,front=polar(u))
            for row in [q[0],q[-1]]:self.stud(row[3],polar(a),2.9)
    def finish(self):
        self.armwear();self.armour();self.accessories()
