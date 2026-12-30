"""Build the first-floor AF biped from the resident light and textile model."""
from pathlib import Path
import sys
import unreal as u
here=Path(__file__).resolve().parent
sys.path[:0]=[str(here),str(here.parent/'FieldLight')]
import material_graph as g
import environment as env
from material_graph import custom,node,setout

g.folder('/Game/Runtime/People')
g.start('M_Saurian',True)
g.settings(g.mat,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.5,tangent_space_normal=False)
collection=g.ed.load_asset('/Game/Runtime/FieldLight/MPC_FirstFloor')
if not collection:raise RuntimeError('First-floor collection required')


def param(key):
    return node('CollectionParameter',collection=collection,parameter_name=key)


def vertex(value):
    return g.wire(value,node('VertexInterpolator'),'VS')


# The 3xN texture carries affine rows in metres. Integer addressing avoids
# interpolation across bones. UV channels carry four joint IDs and weights.
palette=node('TextureObjectParameter',parameter_name='PoseRows',
             texture=g.ed.load_asset('/Game/Runtime/T_WaterNoise'),
             sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
uv=[node('TextureCoordinate',coordinate_index=i) for i in range(4)]
source=node('PreSkinnedPosition')
normal=node('PreSkinnedNormal')
pins=dict(Palette=palette,B01=uv[0],B23=uv[1],W01=uv[2],W23=uv[3])
skin='''
const int4 ids=int4(round(float4(B01,B23)));
float4 amounts=float4(W01,W23);
amounts=amounts/max(dot(amounts,float4(1,1,1,1)),.00001);
float3 sum=0.;
[unroll] for(int joint=0;joint<4;++joint){
    if(amounts[joint]>0.){
        int row=ids[joint];
        float4 a=Palette.Load(int3(0,row,0));
        float4 b=Palette.Load(int3(1,row,0));
        float4 c=Palette.Load(int3(2,row,0));
        sum+=float3(dot(a,src),dot(b,src),dot(c,src))*amounts[joint];
    }
}
'''
position=custom('float4 src=float4(Rest.yxz*.01,1.);'+skin+'return sum.yxz*100.-Rest;',dict(Rest=source,**pins))
setout(position,'WORLD_POSITION_OFFSET')
n=vertex(custom('float4 src=float4(Bind.yxz,0.);'+skin+'return normalize(sum.yxz);',dict(Bind=normal,**pins)))
setout(custom('return normalize(Axis);',dict(Axis=n)),'NORMAL')
# In the actor frame the centre of a sweep is independent of the observing
# eye. Evaluate it once per vertex, before perspective interpolation.
height=node('ScalarParameter',parameter_name='Crown',default_value=1.95)
place=vertex(custom('return (Rest+Offset).yxz*.01/max(Top,.01);',dict(Rest=source,Offset=position,Top=height)))
tr=vertex(custom('return float2(Rest.y+.34*Rest.x,Rest.z)*.01;',dict(Rest=source),2))
paint=node('VertexColor')
stage=node('VectorParameter',parameter_name='AFBuild',default_value=u.LinearColor(1.,1.,1.,1.))
color=node('ScalarParameter',parameter_name='AFDye',default_value=1.)
lighting=node('ScalarParameter',parameter_name='AFLight',default_value=1.)
wet=node('ScalarParameter',parameter_name='RainOnHide',default_value=.0)
progress=custom('''
float tag=round(A*255.);
float layer=fmod(tag,4.);
float z=saturate(P.z);
float sweep=.035+.93*saturate(1.-P.z+.105*P.x-.055*P.y);
float dist=layer<.5?Front.x-(.021+.951*z):(layer<1.5?Front.y:Front.z)-sweep;
return float4(dist,Ink-sweep,saturate(Lit*(1.+.08*z)),floor(tag*.25));
''',dict(A=(paint,'A'),P=place,Front=stage,Ink=color,Lit=lighting),4)
setout(custom('return step(0.,T.x);',dict(T=progress),1),'OPACITY_MASK')
fabric=custom('''
float k=T.w;
return float2(k==2.?2.:k==3.?5.:k==4.?6.:0.,Rain);
''',dict(T=progress,Rain=wet),2)
grain=custom((here/'Weave.ush').read_text(encoding='utf-8'),dict(Tr=tr,Fabric=fabric),4)
base=custom('''
float3 rgb=pow(saturate(Dye),2.2)*Grain.x;
float3 clay=float3(.49,.556,.658);
float seam=1.-smoothstep(.001,.010,min(abs(T.x),abs(T.y)));
return lerp(lerp(clay,rgb,smoothstep(-.027,.027,T.y)),float3(1.,.584,.113),seam);
''',dict(Dye=paint,T=progress,Grain=grain))
knob=param('FieldFinish')
ao=custom('return saturate(1.-.055*K.z);',dict(K=knob),1)
metal=custom('return T.w==5.?.69*T.z:0.;',dict(T=progress),1)
setout(env.scene_base(base,ao,1.,param,metal),'BASE_COLOR')
setout(metal,'METALLIC')
setout(custom('''
float k=T.w;
float r=k==5.||k==1.?.23:k==3.?.64:k==4.?.58:k==6.?.51:.66;
float shift=2.*K.x-1.;
return clamp(lerp(.69,lerp(r+Grain.y,shift<0.?.10:.97,abs(shift)),T.z),.08,1.);
''',dict(T=progress,K=knob,Grain=grain),1),'ROUGHNESS')
setout(custom('return saturate((T.w==1.?.54:T.w==2.?.28:.39)*K.y);',dict(T=progress,K=knob),1),'SPECULAR')
setout(ao,'AMBIENT_OCCLUSION')
setout(custom('''
float seam=1.-smoothstep(.001,.009,min(abs(T.x),abs(T.y)));
float3 rim=float3(.072,.108,.132)*pow(1.-saturate(dot(Axis,ViewDir)),3.)*Edge.x;
return (1.-T.z)*Base*float3(.35,.283,.24)+T.z*(.033*Base+rim)+seam*float3(.86,.358,.056);
''',dict(Base=base,T=progress,Axis=n,ViewDir=node('CameraVectorWS'),Edge=param('FieldEdge'))),'EMISSIVE_COLOR')
g.graph.recompile_material(g.mat)
g.done()
