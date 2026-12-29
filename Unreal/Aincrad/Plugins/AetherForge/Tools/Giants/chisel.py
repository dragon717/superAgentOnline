"""Sculpt selected hard planes by registering reference landmarks in metres.
The two axes of each profile are taken from the supplied side elevation.
Depth is measured on the three-dimensional skin of the creature, not a card.
"""
from armour import *
from scipy.ndimage import maximum_filter, gaussian_filter,map_coordinates,distance_transform_edt
class Flank:
    def __init__(self,m):
        self.actor=m;self.heavy=m.name=='A'
        self.centroid=1000 if self.heavy else 875
        self.scale=17.75 if self.heavy else -29.27
        self.zero=505 if self.heavy else 484
        self.maps={}
    def surface(self,side,part,coords):
        key=(side,part)
        if key not in self.maps:
            vs=[]
            for (name,material,bone),parts in self.actor.parts.items():
                if part=='head':
                    wanted=(name.startswith('02 ') and ('额骨' in name or '颅骨' in name)) or (name.startswith('02 下颌') and '颌骨' in name)
                elif part=='thigh':wanted=bone=='soft'
                elif part=='tail':wanted=bone=='tail' and ('长肌' in name or '柔性' in name)
                else:wanted=bone=='soft' or name.startswith('07 肋部') or name.startswith('07 肩背')
                if wanted:
                    for v,f in parts:vs.append(v)
            points=np.vstack(vs);depth=points[:,1]*side
            u=np.round((points[:,0]+28.)*12).astype(int);v=np.round((points[:,2]+1)*12).astype(int)
            r=np.full((690,340),-60.,dtype=np.float32)
            np.maximum.at(r,(u,v),depth)
            r=maximum_filter(r,3)
            idx=distance_transform_edt(r<0,return_distances=False,return_indices=True)
            r=gaussian_filter(r[tuple(idx)],sigma=4.12 if part!='head' else 2.25)
            self.maps[key]=r
        return map_coordinates(self.maps[key],[(coords[:,0]+28.)*12,(coords[:,1]+1)*12],order=1,mode='nearest')
    def panel(self,edges,side,part,j,name,bone='body',material='scale',height=.67,shift=(0.,0.),lift=0.,lean=(-.24,-.63),detail=True):
        # The anchoring base disappears beneath the next plate, the lip is
        # free-standing with a broken edge. Thin bevels surround broad facets.
        seed=np.random.default_rng(7731+j)
        p=np.array(edges,dtype=float);p[:,0]=(p[:,0]-self.centroid)/self.scale+shift[0]
        p[:,1]=(self.zero-p[:,1])/abs(self.scale)+shift[1]
        mid=p.mean(0);width=np.ptp(p[:,0]);high=np.ptp(p[:,1])
        if width<.051 or high<.04:raise ValueError(name)
        # Keep the corners at the traced landmarks. Chips interrupt every
        # second exposed edge. The inner planes stay large enough to read.
        row=[]
        for i,point in enumerate(p):
            nxt=p[(i+1)%len(p)]
            row.append(point)
            if math.dist(point,nxt)>.69 and (j+i)%3==0:
                fc=seed.uniform(.24,.65);s=blend(point,nxt,fc)
                row.extend([blend(point,nxt,fc-.06),blend(s,mid,seed.uniform(.04,.167)),blend(point,nxt,fc+.074)])
            else:
                row.append(blend(point,nxt,.48)+seed.uniform(-.015,.015,2)*width)
        row=np.array(row);off=seed.uniform(-.12,.12)
        def shell(q,extrusion=0.):
            u,v=((q-mid)/[width,high]).T
            ridge=.314*np.exp(-((u-.21*v+off)*6.7)**2)
            breakage=.064*np.sin(9.52*u+13.28*v+off*25.)*np.sin(13.91*u-4.5*v+1.12)
            h=height*(.636+lean[0]*u+lean[1]*v+ridge+breakage+extrusion)+lift
            return np.column_stack([q[:,0],(self.surface(side,part,q)+h)*side,q[:,1]])
        levels=[]
        for k,v in ((.69,-1.62),(.92,-1.22),(.99,-.56),(1.,-.202),(.978,-.071),(.952,.018),(.812,.019),(.632,.051),(.424,.06),(.196,.083),(.042,.11)):
            q=mid+(row-mid)*k
            levels.append(shell(q,v))
        self.actor.lathe(name,levels,material,bone)
        if not detail:return
        # Fine incised lines diverge from a chip or a stress point.
        for t in range(1+int(width>3.1)):
            start=row[np.argmin(row[:,1]) if t==0 else np.argmin(row[:,0])]
            stop=blend(mid,row[seed.integers(0,len(row))],.15)
            sample=blend(start,stop,np.linspace(.065,.67,12)[:,None])
            sample[:,0]+=np.sin(np.linspace(0.,6.,12))*.025*width
            sample[5:8,0]+=.018*width
            self.actor.path(name+' · 裂隙',shell(sample,.026),[.019,.026,.007],'seam',bone,n=5)
    def build(self):
        s=self.actor
        if self.heavy:
            back=[[(680,276),(729,253),(793,226),(784,253),(755,275),(721,289),(698,294),(673,285)],
                  [(641,315),(668,288),(707,282),(735,293),(709,307),(684,330),(662,328),(633,334)],
                  [(616,337),(651,324),(694,318),(680,344),(666,358),(642,365),(625,361),(605,362)],
                  [(603,365),(637,351),(665,354),(646,381),(620,393),(598,391),(588,396)],
                  [(589,396),(616,384),(639,392),(619,405),(596,422),(585,417),(580,417)]]
            course1=[[(761,256),(813,220),(852,215),(845,255),(830,279),(795,284),(777,281)],
                     [(822,247),(867,217),(956,215),(939,255),(914,271),(883,274),(852,281),(833,271)],
                     [(928,226),(972,219),(1055,215),(1041,260),(1016,276),(981,277),(961,286),(931,271)],
                     [(1041,216),(1108,217),(1160,232),(1144,268),(1120,273),(1074,268),(1058,278),(1039,251)],
                     [(1140,226),(1190,219),(1240,244),(1229,279),(1182,283),(1150,276),(1126,273)]]
            course2=[[(666,323),(736,279),(782,273),(800,300),(777,334),(738,350),(724,364),(702,357),(675,374),(660,359)],
                     [(747,272),(796,241),(859,238),(859,284),(842,299),(799,313),(768,295)],
                     [(826,306),(865,253),(936,252),(937,303),(919,344),(895,332),(868,328),(844,320)],
                     [(919,310),(941,254),(988,246),(1040,259),(1024,308),(970,321),(945,303)],
                     [(1030,270),(1106,246),(1161,245),(1167,286),(1136,305),(1127,322),(1086,314),(1047,330)],
                     [(1164,285),(1187,235),(1223,242),(1250,255),(1213,291),(1191,300)]]
            frontleg=[[(1062,321),(1102,293),(1154,292),(1175,314),(1168,336),(1120,341),(1093,350),(1056,362)],
                      [(1064,366),(1106,342),(1155,334),(1174,360),(1180,373),(1150,372),(1122,383),(1106,382),(1067,397)],
                      [(1111,421),(1141,406),(1174,400),(1193,410),(1207,424),(1180,431),(1152,446),(1133,452)],
                      [(1123,458),(1159,439),(1196,430),(1216,446),(1227,461),(1206,455),(1168,472),(1140,476)]]
            hindleg=[[(754,321),(776,300),(815,298),(842,309),(882,329),(874,363),(868,385),(845,365),(809,358),(781,361),(748,375)],
                     [(820,346),(854,322),(882,355),(881,378),(863,403),(850,388),(835,374)],
                     [(724,436),(736,421),(757,414),(790,417),(817,430),(807,451),(787,467),(764,457),(739,461),(719,456)]]
            for sign in [-1,1]:
                for i,pp in enumerate(back):self.panel(pp,sign,'tail',20+i,'08 尾 / 剥离岩层','tail','plate',.61-i*.058,lift=.08,lean=(-.79,-.57))
                for j,pp in enumerate(course2):self.panel(pp,sign,'mantle',60+j,'07 岩铠 / 下履','body','plate',.75,lift=-.32,lean=(-.27,-.88))
                for j,pp in enumerate(course1):self.panel(pp,sign,'mantle',87+j,'07 岩铠 / 上盖','body','stone',.86,lift=-.05,lean=(-.36,-.85))
                for i,pp in enumerate(frontleg):
                    self.panel(pp,sign,'thigh',137+i,'05 腿甲 / 前足覆岩','leg%d'%(sign<0),'plate',.97 if i<2 else .613,lift=.14)
                for i,pp in enumerate(hindleg):
                    self.panel(pp,sign,'thigh',131+i,'05 腿甲 / 后足覆岩','leg%d'%(2+(sign<0)),'plate',.87,lift=.064)
            return
        # Hero guardian. These are the shoulder, elbow, metacarpus, femur and
        # hock breakpoints of the actual left elevation, in source image pixels.
        front=[[(723,298),(739,250),(779,224),(815,223),(855,238),(866,268),(821,255),(797,270),(775,264),(748,284)],
            [(750,306),(775,263),(813,250),(835,262),(856,292),(825,285),(803,294),(784,288),(760,307)],
            [(768,322),(791,287),(820,281),(847,295),(856,322),(831,307),(808,325),(785,313)],
            [(759,356),(772,322),(797,307),(821,316),(841,333),(835,352),(817,335),(797,332),(779,343)],
            [(741,393),(765,351),(796,331),(825,328),(817,355),(795,371),(771,362)],
            [(729,424),(743,386),(769,371),(794,364),(812,381),(800,402),(771,390),(748,402)],
            [(718,439),(737,411),(757,398),(786,387),(797,410),(774,426),(754,417)],
            [(703,450),(719,430),(748,416),(782,419),(793,438),(769,434),(751,444),(735,438)]]
        rear=[[(961,305),(974,278),(1004,252),(1041,254),(1061,267),(1083,302),(1056,287),(1036,300),(1012,285)],
            [(971,331),(972,303),(1005,281),(1032,294),(1056,281),(1076,307),(1085,329),(1052,314),(1023,326),(1001,308)],
            [(985,356),(991,319),(1014,311),(1031,324),(1054,311),(1077,330),(1073,354),(1051,341),(1032,356),(1012,342)],
            [(997,368),(1014,344),(1033,353),(1054,333),(1074,358),(1072,376),(1056,366),(1039,384),(1021,370)],
            [(1037,392),(1054,367),(1082,356),(1101,372),(1097,386),(1078,385),(1057,401)],
            [(1071,407),(1080,385),(1102,379),(1122,391),(1114,415),(1099,399),(1087,413)],
            [(1071,429),(1087,403),(1102,407),(1113,400),(1128,423),(1121,437),(1101,424),(1086,440)]]
        face=[[(490,290),(530,258),(588,229),(614,233),(567,262),(534,272),(496,308)],
              [(513,293),(548,268),(572,260),(558,273),(537,287),(526,286)],
              [(579,275),(612,249),(657,225),(700,217),(677,253),(638,269),(622,283)],
              [(578,303),(607,277),(640,270),(674,252),(644,284),(619,293),(601,310)],
              [(580,317),(604,297),(638,290),(626,305),(651,323),(607,315),(595,327)],
              [(557,337),(596,317),(608,319),(622,345),(594,333),(568,342)],
              [(523,346),(555,332),(583,323),(561,341),(540,346)]]
        for sign in [-1,1]:
            for i,pp in enumerate(front):
                self.panel(pp,sign,'thigh',141+i,'05 前肢 / 盾片','leg%d'%(sign<0),'plate' if i%3 else 'scale',.752 if i<3 else .582,shift=(0. if sign>0 else 1.62*smooth(2.,6.,i),.0),lift=.06,lean=(-.45,-.75))
            for i,pp in enumerate(rear):
                self.panel(pp,sign,'thigh',188+i,'05 后肢 / 腿鳞','leg%d'%(2+(sign<0)),'plate' if i%2 else 'scale',.716 if i<3 else .544,shift=(0. if sign>0 else 1.54*smooth(2.,6.,i),.0),lift=.021)
            for i,pp in enumerate(face):
                if i in (0,1,2):continue
                self.panel(pp,sign,'head',274+i,'03 面甲 / 咬合','head' if i<4 else 'jaw','plate' if i%2 else 'scale',.437,lean=(-.38,-.51))
def chisel(m):
    Flank(m).build()
