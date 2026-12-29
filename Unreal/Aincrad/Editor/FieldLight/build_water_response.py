"""Build interactive water from existing FieldLight masters. Authoring stays isolated."""
from pathlib import Path
import sys
import unreal as u
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "People"))
import material_graph as g
from material_graph import graph, node, op, custom, setout, ed

source="/Game/Runtime/FieldLight/"
dest="/Game/Runtime/WaterResponse"
g.folder(dest)


def original(prop):
    mp=getattr(u.MaterialProperty, "MP_"+prop)
    n=graph.get_material_property_input_node(g.mat,mp)
    if not n:
        return None
    return n,graph.get_material_property_input_node_output_name(g.mat,mp)


def build(name, shallow):
    path=dest+'/'+name
    if ed.does_asset_exist(path) and not ed.delete_asset(path):
        raise RuntimeError(path)
    mat=g.mat=ed.duplicate_asset(source+name,path)
    if not mat:
        raise RuntimeError('Missing '+name)
    tex=node('TextureObjectParameter',parameter_name='FlowMap',
             texture=ed.load_asset('/Game/Runtime/T_WaterNoise'),
             sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    window=node('VectorParameter',parameter_name='FlowWindow',default_value=u.LinearColor(0.,0.,0.,0.))
    rest=node('WorldPosition', world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    signal=custom("""
        if(Window.z<=0.)return float4(0.,0.,0.,0.);
        // Field X is UE Y. Positions are local to the same origin on both eyes.
        float2 p = Rest.yx*.01-Window.xy;
        float2 uv = p*Window.z + .5;
        if(any(uv<=0.) || any(uv>=1.))return float4(0.,0.,0.,0.);
        float4 value=Texture2DSampleLevel(SurfaceMap,SurfaceMapSampler,float2(uv.x,uv.y*.5),0.);
        float2 fine = p*Window.w + .5;
        float radius=max(abs(fine.x-.5),abs(fine.y-.5));
        if(radius<.495){
            float4 closeWave=Texture2DSampleLevel(SurfaceMap,SurfaceMapSampler,float2(fine.x,.5+.5*fine.y),0.);
            value=lerp(closeWave,value,smoothstep(.34,.49,radius));
        }
        float edge=1.-smoothstep(.43,.49,max(abs(uv.x-.5),abs(uv.y-.5)));
        return float4((value.xyz*255.-128.)/64.,value.a)*edge;
    """,dict(SurfaceMap=tex,Rest=rest,Window=op('AppendVector',window,(window,'A'))),4)
    previous=original('WORLD_POSITION_OFFSET')
    rise=custom("""
        precise float dz=round(clamp(Wave.z,-.55,1.38)*10000.)*.01;
        return float3(0.,0.,dz);
    """,dict(Wave=signal))
    setout(op('Add',previous,rise) if previous else rise,'WORLD_POSITION_OFFSET')
    if not shallow:
        normal=original('NORMAL')
        if not normal:
            raise RuntimeError('Expected world space ripple normals')
        setout(custom('return normalize(N+float3(Wave.xy*1.65,0.));',dict(N=normal,Wave=signal)),'NORMAL')
        rough=original('ROUGHNESS')
        setout(custom('return lerp(R,.59,saturate(Wave.w*.8));',dict(R=rough,Wave=signal),1),'ROUGHNESS')
    glow=original('EMISSIVE_COLOR')
    if not glow:
        raise RuntimeError('Missing water emission input')
    foam_noise=node('TextureObject',texture=ed.load_asset('/Game/Runtime/T_WaterNoise'),
                    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    out=custom("""
        float2 q=Pos.xy*.01;
        float2 bend=Wave.xy*.091;
        float3 swell=Texture2DSample(Noise,NoiseSampler,q*.069+bend).rgb;
        float3 bubbles=Texture2DSample(Noise,NoiseSampler,q*.38-swell.rg*.16-bend*.55).gbb;
        float breakup=saturate(.47+(swell.g-.5)*1.72+(bubbles.x-.5)*2.07+(bubbles.z-.5)*.97);
        float froth=smoothstep(.08,.95,Wave.w*(.29+breakup*1.03)+.21*length(Wave.xy));
        float edge=saturate(length(Wave.xy)*1.35);
        float3 light=float3(.76,.94,1.)*froth*.88+float3(.028,.108,.168)*edge;
        return Original*(1.-.51*froth)+light;
    """,dict(Original=glow,Wave=signal,Pos=rest,Noise=foam_noise))
    setout(out,'EMISSIVE_COLOR')
    if shallow:
        alpha=original('OPACITY')
        setout(custom('return lerp(A,.975,saturate(Wave.w+.4*length(Wave.xy)));',dict(A=alpha,Wave=signal),1),'OPACITY')
    graph.layout_material_expressions(mat)
    g.save(mat)
    u.log("WATER_GRAPH_READY "+path)


build("M_DreamWater",False)
build("M_ShallowWater",True)


# A transparent, lit-by-sun spray sheet with soft depth intersections. All
# its positions and foam colours come from the same collision as the surface.
g.start("M_CreekSpray",True)
g.settings(g.mat, blend_mode=u.BlendMode.BLEND_TRANSLUCENT, shading_model=u.MaterialShadingModel.MSM_UNLIT)
mpc=ed.load_asset(source+"MPC_FirstFloor")
sun=node('CollectionParameter',collection=mpc,parameter_name='FieldSun')
edge=node('CollectionParameter',collection=mpc,parameter_name='FieldEdge')
v=node("VertexColor")
pos=node("WorldPosition")
shade=custom("""
    float3 n=normalize(N);
    float diffuse=abs(dot(n,Sun.xyz));
    float glint=pow(saturate(dot(reflect(-View,n),Sun.xyz)),12.);
    float rim=pow(1.-saturate(abs(dot(View,n))),2.);
    float wave=.86+.14*sin(P.x*.34+sin(P.y*.25+P.z*.29)*3.);
    return (C*(.72+.28*diffuse)*wave+float3(.08,.14,.17)*rim+glint*.24)*clamp(Key.z,.38,1.35);
""",dict(C=v,N=node("PixelNormalWS"),View=node("CameraVectorWS"),Sun=sun,Key=edge,P=pos))
alpha=custom("""
    float2 q=float2(P.x+.61*P.y, P.z+.17*P.y)*.01;
    float2 a=Texture2DSample(Noise,NoiseSampler,q*.15).rg;
    float n=Texture2DSample(Noise,NoiseSampler,q*.73+a*.19).b;
    return saturate(A*clamp(.74+(a.y-.5)*2.52+(n-.5)*1.82,.05,1.9));
""",dict(A=(v,"A"),P=pos,Noise=node('TextureObject',texture=ed.load_asset('/Game/Runtime/T_WaterNoise'),
            sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)),1)
setout(shade,'EMISSIVE_COLOR')
setout(g.wire(alpha,node('DepthFade',fade_distance_default=8.)), 'OPACITY')
g.done()
u.log('WATER_GRAPH_READY spray')
