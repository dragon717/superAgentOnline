"""Public controls for the resident face. Units are artistic offsets, never clinical norms."""
from types import SimpleNamespace as Namespace
from math import isfinite
from numbers import Real

# Id, name, min, max, step, neutral, unit, landmark. The field and the UI
# share these values. An absent 'detail' record preserves the historical mesh.
GROUPS={
 'jaw':('轮廓',[
 ('gonion','下颌角外展',-2,5,.1,0,'mm','angle'),
 ('jawPitch','下颌缘斜率',-7,7,.5,0,'°','border'),
 ('edge','下颌缘清晰度',0,1,.01,0,'×','border'),
 ('jawPlane','咬肌区厚度',-2,4,.1,0,'mm','masseter'),
 ('chinSpan','颏部宽度',-4,16,.2,0,'mm','chin'),
 ('chinDrop','颏底下移',-2,8,.1,0,'mm','menton'),
 ('chinProjection','颏前突度',-3,3,.1,0,'mm','pogonion'),
 ('throat','颏下内收',0,15,.1,0,'mm','throat'),
 ('neckWidth','颈部宽度',-6,9,.2,0,'mm','neck')]),
 'nose':('鼻部',[
 ('radix','鼻根深度',-2.2,2.2,.1,0,'mm','radix'),
 ('dorsum','鼻背前突',-3,3,.1,0,'mm','dorsum'),
 ('sidewall','鼻侧壁内收',0,1,.01,0,'%','sidewall'),
 ('tipRise','鼻尖抬升',-3,3,.1,0,'mm','tip'),
 ('tipOut','鼻尖前突',-2.5,3,.1,0,'mm','tip'),
 ('alarSpan','鼻翼宽度',-3.5,4,.1,0,'mm','ala'),
 ('alarBase','鼻翼基底下移',-1,4,.1,0,'mm','base'),
 ('alarRound','鼻翼饱满度',-1.6,1.6,.1,0,'mm','ala'),
 ('alarCrease','鼻翼沟深度',-1,1.7,.1,0,'mm','groove'),
 ('column','鼻小柱下移',-1.4,1.8,.1,0,'mm','column')]),
 'lips':('唇部',[
 ('stomionDrop','口裂下移',-2.5,6,.1,0,'mm','stomion'),
 ('oralSpan','口裂宽度',-5,5,.2,0,'mm','oral'),
 ('cornerLift','口角抬升',-2.5,2.5,.1,0,'mm','corners'),
 ('bow','唇峰起伏',-1.2,1.3,.1,0,'mm','bow'),
 ('upperLip','上唇红厚度',.74,1.32,.01,1,'×','upper'),
 ('lowerLip','下唇红厚度',.72,1.42,.01,1,'×','lower'),
 ('lipDepth','下唇前突',-1.7,4.2,.1,0,'mm','lower'),
 ('lowerRoll','下唇翻转',0,1,.01,0,'%','roll'),
 ('philtrum','人中沟深度',-1,1.4,.1,0,'mm','philtrum'),
 ('chinCrease','颏唇沟深度',-.9,1.7,.1,0,'mm','sulcus')]),
 'brow':('眉毛',[
 ('browRidge','眉弓前突',-2.5,2.5,.1,0,'mm','ridge'),
 ('browHead','眉头高度',-3,3,.1,0,'mm','head'),
 ('browGap','眉间距',-4,5,.2,0,'mm','glabella'),
 ('browPeak','眉峰抬升',-4,4,.1,0,'mm','peak'),
 ('peakAt','眉峰位置',.42,.81,.01,.65,'%','peak'),
 ('browTail','眉尾高度',-4,4,.1,0,'mm','tail'),
 ('tailLength','眉尾延长',-5,6,.2,0,'mm','tail'),
 ('browWidth','眉身宽度',2.6,8.4,.1,5.4,'mm','body'),
 ('browFill','毛囊密度',0,1,.01,.79,'%','follicle'),
 ('browFlow','毛流交汇',.05,1,.01,.67,'%','flow')]),
 'lash':('睫毛',[
 ('socketFit','眼睑与眼球对位',0,1,.01,0,'%','socket'),
 ('fissureSpan','外眦延长',-1,3.8,.1,0,'mm','outer'),
 ('canthalTilt','外眦抬升',-1.7,1.9,.1,0,'mm','outer'),
 ('lidOpen','睑裂高度',.8,1.2,.01,1,'×','fissure'),
 ('lashUpper','上睫毛长度',3,12,.1,7.7,'mm','upLash'),
 ('lashLower','下睫毛长度',1,6.5,.1,3.5,'mm','loLash'),
 ('lashFill','睫毛密度',0,1,.01,.7,'%','rim'),
 ('curl','上睫毛卷翘',10,95,1,57,'°','curl'),
 ('fan','眼尾外展',0,45,1,22,'°','fan'),
 ('bundle','睫毛成束',0,1,.01,.46,'%','bundle'),
 ('shaft','毛干直径',.07,.20,.005,.11,'mm','shaft')])}
FIELDS={a[0]:a for _,items in GROUPS.values() for a in items}
assert len(FIELDS)==sum(len(a) for _,a in GROUPS.values())
def validate(values=None):
    if isinstance(values,Namespace):values=vars(values)
    if values is None:values={}
    if not isinstance(values,dict) or set(values)-FIELDS.keys():raise ValueError('unknown face control')
    data={}
    for key,(name,_,lo,hi,step,default,unit,marker) in FIELDS.items():
        value=values.get(key,default)
        if isinstance(value,bool) or not isinstance(value,Real) or not isfinite(value) or not lo<=value<=hi:
            raise ValueError(key)
        data[key]=float(value)
    return Namespace(**data)
