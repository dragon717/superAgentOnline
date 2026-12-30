"""Build only the vertex-coloured resident material. No source or player material is rewritten."""
from pathlib import Path
import sys
import unreal as u
here=Path(__file__).resolve().parent
sys.path[:0]=[str(here),str(here.parent/'FieldLight')]
import material_graph as g
import environment as env
from material_graph import node,custom,setout
collection=g.ed.load_asset('/Game/Runtime/FieldLight/MPC_FirstFloor')
if not collection:raise RuntimeError('First-floor collection required')
def param(key):
    return node('CollectionParameter',collection=collection,parameter_name=key)
g.folder('/Game/Runtime/People')
g.start('M_ResidentField',True)
uv=node('TextureCoordinate')
props=node('TextureCoordinate',coordinate_index=1)
kind=node('TextureCoordinate',coordinate_index=2)
fabric=node('TextureCoordinate',coordinate_index=3)
grain=custom((here/'Weave.ush').read_text(encoding='utf-8'),dict(Tr=uv,Fabric=fabric),4)
setout(custom('return normalize(float3(Grain.zw,1.));',dict(Grain=grain)),'NORMAL')
finish=param('FieldFinish')
sun=param('FieldSun')
edge=param('FieldEdge')
# UV2.x is the surface tag from People/Performance.h. UV2.y is the GM response.
# UV0 is cloth distance in metres, iris-local XY, or octahedral fibre direction.
base=custom('''
float k=Style.x;
if(k<.5)return Dye*Grain.x;
if (k<1.5) return Dye*float3(.89,.837,.81);
if (k<2.5) {
    // Analytic iris coverage remains smooth at both mesh resolutions.
    float r=length(Tr);
    float w=clamp(fwidth(r)*.57,.018,.20);
    float iris=1.-smoothstep(.96-w,1.03+w,r);
    float pupil=1.-smoothstep(.48-w,.51+w,r);
    float limb=smoothstep(.69,.97,r);
    float a=atan2(Tr.y,Tr.x+.00001);
    float detail=1.+(.115*sin(29.*a+2.*r)+.05*sin(53.*a-8.*r))*saturate(1.-w*8.);
    float3 tone=Dye*detail*(.54+.94*saturate(.5-Tr.y));
    tone=lerp(tone,float3(.017,.010,.015),.76*limb);
    tone=lerp(tone,float3(.0028,.0018,.0034),pupil);
    float3 white=float3(.64,.545,.504)*(1.-.26*saturate(.42+Tr.y));
    return lerp(white,tone,iris);
}
if (k<3.5) return Dye*.72;
if (k<4.5) return Dye*.88;
return Dye;
''',dict(Dye=node('VertexColor'),Tr=uv,Style=kind,Grain=grain))
ao=custom('return saturate(1.-(Style.x>0.5?.10:.02)*K.z);',dict(Style=kind,K=finish),1)
# Consume the shared colour transform once, after the local pigment model.
graded=env.scene_base(base,ao,1.,param,g.uv1(1))
setout(graded,'BASE_COLOR')
setout(custom('''float v=2.*K.x-1.;
float raw=saturate(Props.x+Grain.y);
return clamp(lerp(raw,v<0.?.12:.97,abs(v)),.08,1.);''',dict(K=finish,Props=props,Grain=grain),1),'ROUGHNESS')
setout(g.uv1(1),'METALLIC')
setout(custom('''float k=Style.x;
float cloth=Fabric.x<.5?.43:Fabric.x<3.5?.28:Fabric.x<4.5?.49:Fabric.x<5.5?.35:.48;
float spec=k<.5?cloth:k<1.5?.22:k<2.5?.24:k<3.5?.055:k<4.5?.11*Style.y:.29;
return saturate(spec*Knob.y);''',dict(Style=kind,Knob=finish,Fabric=fabric),1),'SPECULAR')
setout(custom('''float k=Style.x;
float3 n=normalize(N);float3 h=normalize(Sun.xyz+V+.0001);
float back=saturate(dot(n,-Sun.xyz)*.72+.28);
float incidence=saturate(dot(n,Sun.xyz));
float facing=saturate(dot(n,V));
float rim=Edge.x*pow(1.-facing,2.4)*back;
if(k<.5){
    float f=floor(Fabric.x+.5);
    float fuzz=f==3.?.135:f==1.?.071:f==2.?.054:f==7.?.081:f==4.?.108:0.;
    float grazing=pow(1.-facing,3.)*(.22+.78*incidence)*fuzz*(1.-.55*Fabric.y);
    return Dye*.026+sqrt(max(Dye,.0))*grazing*K.y+rim*float3(.085,.113,.14);
}
// Short, world-space construction strokes. Preserve the wearer response
// on all six original surface groups and avoid blowing out the gold edges.
if(k>6.5)return Dye*float3(.39,.304,.239);
if(k>5.5)return min(Dye*5.36,float3(4.6,3.76,1.86));
if(k>4.5)return Dye*.035+rim*float3(.085,.113,.14);
if(k<1.5) {
    float wrap=K.w*Style.y*.058*(1.-incidence);
    return Dye*(float3(.076,.068,.063)+float3(1.,.49,.31)*wrap)+rim*float3(.092,.055,.034);
}
if(k<2.5){
    float2 p=Tr-float2(.34,.24);
    float2 b=Tr+float2(.36,.32);
    float highlight=exp(-dot(p,p)*38.)+.35*exp(-dot(b,b)*76.);
    return Dye*.043+float3(.55,.52,.47)*highlight*K.y;
}
if(k<3.5)return Dye*.02;
float3 t=float3(Tr,1.-abs(Tr.x)-abs(Tr.y));
t.xy+=float2(t.x<0.?1.:-1.,t.y<0.?1.:-1.)*saturate(-t.z);
t=normalize(t);
float d=dot(t,h);
float primary=exp(-pow(abs(d+.085)/.158,2.));
float bounce=exp(-pow(abs(d-.19)/.28,2.));
float3 gloss=primary*float3(.065,.060,.057)+sqrt(max(Dye,.0001))*.13*bounce;
return Dye*.045+Style.y*(gloss*(.17+.83*incidence)*K.y+rim*float3(.10,.125,.16));
''',dict(Style=kind,Tr=uv,Dye=graded,Fabric=fabric,Sun=sun,Edge=edge,K=finish,N=node('PixelNormalWS'),V=node('CameraVectorWS'))),'EMISSIVE_COLOR')
g.done()
