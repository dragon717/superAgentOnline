"""Environment controls layered onto the original first-floor material graphs.
The original masters, masks, texture colour spaces and artist instances are retained.
"""
from pathlib import Path
import unreal as u
import material_graph as G
from material_graph import node, custom, wire, setout, graph

# C++ publishes only the parameters that changed. The clock is in FieldWind.w.
environment={
    'FieldColor':(1.,0.,1.,1.),      # cos(hue), sin(hue), diffuse, bounce
    'FieldCanopy':(1.,0.,.77,.70),   # cos(leaf hue), sin, chroma, luminance
    'FieldLeaf':(.58,1.,.62,1.),     # crown AO, variation, transmission, thickness
    'FieldBlade':(1.,.50,1.,1.),     # underside, roughness, vein relief, vertex wind fade
    'FieldWind':(.819152,.573576,3.5,-1.), # UE north, east, m/s, simulation seconds
    'FieldGust':(.38,.837758,.64,76.),     # depth, radians/sec, shelter, reach
    'FieldMotion':(1.,1.,1.,1.),          # tree, flutter, meadow, reed
    'FieldLdr':(1.,1.,1.,1.),         # saturation, value, contrast, exposure
    'FieldFilm':(.55,.88,.26,1.),     # toe, slope, shoulder, local contrast
    'FieldSky':(0.,1.,.20,1.10),      # white balance offset, indirect gain, clouds, source angle
    'FieldMist':(1.,65.,1.,1.),       # density, start, extinction, shafts
    'FieldPhase':(.64,115.,1.,1.),    # forward scatter, reach, AO radius, sky ratio
}
def pins(pair):
    src=pair[0]
    return dict(zip(graph.get_material_expression_input_names(src),graph.get_inputs_for_material_expression(G.mat,src)))

# Use luminance as the axis for hue/chroma operations. The CPU supplies the
# sin/cos terms so no per-pixel trigonometry is needed on mobile.
def rotate(rgb,cosine,sine):
    return f"""
    float yy=dot({rgb},float3(.2126,.7152,.0722));
    float3 cc={rgb}-yy;
    float3 turn=cross(float3(.57735027,.57735027,.57735027),cc);
    turn-=dot(turn,float3(.2126,.7152,.0722));
    float3 spun=max(0.,yy+cc*{cosine}+turn*{sine});
    """

def plant(name,raw,rough,transmit,source,param):
    instanced=name=='M_R8_FoliageOpaque'
    v=node('VertexColor')
    uv=node('TextureCoordinate',coordinate_index=1)
    canopy=param('FieldCanopy')
    leaf=param('FieldLeaf')
    response=param('FieldBlade')
    two=node('TwoSidedSign')
    normal=source('NORMAL')
    # The static tree library bakes canopy visibility in VertexColor.G.
    # The streamed fallback contains bark in the same material, with a
    # documented VColA identifier, and a second UV with wind weight and tier.
    if instanced:
        bound=pins(transmit)
        thick=bound['Thick']
        mode=bound['Mode']
        kind=custom('return M<7.5?1.:0.;',dict(M=mode),1)
        mask=custom('return saturate(A);',dict(A=(v,'G')),1)
        variation=(v,'R')
        # Rewire the existing calibrated map, including translucency and
        # roughness. Zero influence flattens the map at its mid-value.
        sampled=custom('return clamp(.52+(T-.52)*P.w,.10,1.);',dict(T=thick,P=leaf),1)
        for bound_output in (raw,rough,transmit,source('AMBIENT_OCCLUSION'),source('SPECULAR')):
            if bound_output and 'Thick' in pins(bound_output):wire(sampled,bound_output[0],'Thick')
        # Squaring a signed vein offset must stay defined on all backends.
        for expr in (raw[0],thick):
            if not isinstance(expr,u.MaterialExpressionCustom):continue
            text=expr.get_editor_property('code')
            for key in ['(uvX - 0.5) / 0.08','(UV.x - 0.5) / 0.10']:
                text=text.replace('pow('+key+', 2.0)','(('+key+')*('+key+'))')
            expr.set_editor_property('code',text)
    else:
        kind=custom('return step(.12,A)*step(U.y,1.9999);',dict(A=(v,'A'),U=uv),1)
        if name=='M_RealTree':kind=custom('return step(.12,A);',dict(A=(v,'A')),1)
        mask=custom('return saturate(.15+.85*U.x);',dict(U=uv),1)
        variation=custom('return frac(U.y);',dict(U=uv),1)
    out=custom(rotate('D','Color.x','Color.y')+"""
        float3 tint=lerp(yy.xxx,spun,Color.z)*Color.w;
        float top=saturate(A);
        float3 inner=lerp(float3(.53,.76,.96),float3(.97,1.,1.01),top*top*(1.3-.3*top));
        float3 canopyTint=tint*lerp(float3(1.,1.,1.),inner*(1.-.31*smoothstep(.12,.63,yy)),P.x);
        float differing=(saturate(ID)-.5)*(P.y-1.);
        canopyTint*=clamp(1.+differing*float3(.68,.29,-.36),.5,1.5);
        canopyTint*=Side<0.?B.x:1.;
        return lerp(D,clamp(canopyTint,0.,1.),IsLeaf);
    """,dict(D=raw,Color=canopy,P=leaf,B=response,IsLeaf=kind,Side=two,A=mask,ID=variation))
    coat=custom("""float shift=B.y*2.-1.;
        return lerp(R,shift<0?.075:.98,IsLeaf*abs(shift));""",dict(R=rough,B=response,IsLeaf=kind),1)
    scatter=custom(rotate('Scattered','Color.x','Color.y')+"""
        float3 light=lerp(yy.xxx,spun,Color.z)*P.z*Color.w;
        return lerp(Scattered,max(0.,light*Transmission),IsLeaf);
        """,dict(Scattered=transmit,Color=canopy,P=leaf,IsLeaf=kind,
                  Transmission=1. if instanced else custom('return clamp(1.+(P.w-1.)*(A-.65),.15,1.5);',dict(P=leaf,A=mask),1)))
    if normal:
        # R8 uses tangent-space normals, while M_RealTree emits world space.
        flat=node('VertexNormalWS') if name=='M_RealTree' else node('Constant3Vector',constant=u.LinearColor(0.,0.,1.,1.))
        setout(custom("""float3 n=lerp(Flat,N,lerp(1.,B.z,L));return n*rsqrt(max(1.e-5,dot(n,n)));""",
                      dict(Flat=flat,N=normal,B=response,L=kind)),'NORMAL')
    # Root lock, gusts and shelter use the same simulation clock on each eye.
    # Wind speed zero is an exact zero offset at every time and distance.
    wp=node('WorldPosition',world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    wind_pins=dict(Rest=wp,Eye=node('CameraPositionWS'),W=param('FieldWind'),Gust=param('FieldGust'),
                   Response=param('FieldMotion'),Clock=node('Time'),VertexN=node('VertexNormalWS'))
    if instanced:
        wind_pins.update(Weight=(v,'B'),Visible=(v,'G'),Id=(v,'R'),Mode=mode,Instance=node('PerInstanceRandom'))
        intro="""
        float weight=saturate(Weight);
        float exposure=saturate(Visible);
        float phase=frac(Id*3.71+Instance*5.13)*6.283185;
        bool tree=Mode<7.5, reed=Mode>=9.5&&Mode<10.5;
        """
    else:
        wind_pins.update(U=uv)
        intro="""
        float weight=saturate(U.x);
        float exposure=saturate(.18+.82*weight);
        float phase=frac(U.y)*6.283185;
        bool tree=U.y<2., reed=U.y>=4.&&U.y<5.;
        """
        if name=='M_RealTree':intro=intro.replace('tree=U.y<2.', 'tree=true')
    sway=custom(intro+"""
        if(weight<=.001 || W.z<=.001)return float3(0.,0.,0.);
        float dist=length(Rest-Eye)*.01;
        float fade=1.-smoothstep(.52*Gust.w,Gust.w,dist);
        if(fade<=.001)return float3(0.,0.,0.);
        float time=W.w>=0.?W.w:Clock;
        float2 dir=W.xy;
        float2 side=float2(-dir.y,dir.x);
        float along=dot(Rest.xy*.01,dir);
        float t=time*(.86+.04*min(W.z,14.));
        float gust=max(.12,1.+Gust.x*sin(time*Gust.y-along*.099));
        float lee=1.-Gust.z*(1.-exposure)*.88;
        float strength=min(2.9,W.z/3.5)*lee*fade*weight;
        float amplitude=tree?5.4*Response.x:reed?12.*Response.w:7.0*Response.z;
        float wave=t*(tree?1.38:reed?2.19:2.8)-along*(tree?.19:.36)+phase*.43;
        float bend=amplitude*(.36+.74*sin(wave))*gust;
        float lateral=.28*amplitude*sin(wave*1.46+phase);
        float pulse=tree?1.05*Response.y*gust*sin(t*4.13+phase*2.1+along*.87):0.;
        float2 delta=dir*bend+side*lateral;
        // Metal depth and base passes compile separately. Keep their
        // deformation invariant even if one pass permits fused arithmetic.
        precise float3 travel=strength*(float3(delta.x,delta.y,-abs(bend)*.14)+VertexN*pulse);
        return round(travel*100.)*.01;
    """,wind_pins)
    setout(sway,'WORLD_POSITION_OFFSET')
    return out,coat,scatter

def bank():
    texture=G.ed.load_asset('/Game/Runtime/T_StormBank')
    if not texture:raise RuntimeError('Missing first-floor weather atlas')
    return node('TextureObject',texture=texture,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)

def build_day(param):
    # Use the same direction, local metres and wind clock in the sky and in
    # the cloud projection. Older cinematic captures can still provide TimeSec.
    G.start('M_Day',True)
    G.settings(G.mat,shading_model=u.MaterialShadingModel.MSM_UNLIT,is_sky=True)
    path=Path(__file__).resolve().parents[1]/'Landscape'/'daylight.hlsl'
    text=path.read_text()
    old='float3 sun=normalize(float3(-.62,-.44,.68));'
    if old not in text:raise RuntimeError('Review changed sky radiance model')
    text=text.replace(old,'float3 sun=normalize(Sun.yxz);')
    text=text.replace('sky+=float3(1.,.848,.565)*','sky+=float3(1.,.848,.565)*Edge.z*')
    text=text.replace('float2 uv=horizon*.197+scroll;',
        'float cloudHeight=max(100.,400.-Camera.z*.01); float2 uv=(Camera.yx*.01+horizon*cloudHeight)*(.197/400.)+scroll;')
    text=text.replace('float2 scroll=float2(.00064,-.00023)*TimeSec;',
        'float2 scroll=Wind.w<0.?float2(.00064,-.00023)*TimeSec:-Wind.yx*.00019*Wind.z*Wind.w;')
    day=custom(text,dict(Eye=node('CameraVectorWS'),Camera=node('CameraPositionWS'),Bank=bank(),
        LocalEye=node('VectorParameter',parameter_name='LocalEye'),
        Weather=node('VectorParameter',parameter_name='Weather'),
        PhaseSec=node('ScalarParameter',parameter_name='PhaseSec',default_value=0),
        TimeSec=node('ScalarParameter',parameter_name='TimeSec',default_value=0),
        Sun=param('FieldSun'),Edge=param('FieldEdge'),Wind=param('FieldWind')))
    setout(day,'EMISSIVE_COLOR')
    G.save(G.mat)

def scene_base(raw,ao,contact,param,metal):
    # The camera film transform runs only on the HDR desktop path. LDR devices
    # receive this bounded, material-local transform instead of a second pass.
    code=rotate('Dye','Tone.x','Tone.y')+"""
    float cavity=lerp(.66,1.,AO);
    float3 result=spun*cavity*Contact*lerp(Tone.z,1.,saturate(Metal));
    #if FEATURE_LEVEL <= FEATURE_LEVEL_ES3_1
        float v=dot(result,float3(.2126,.7152,.0722));
        float3 graded=lerp(v.xxx,result,Ldr.x)*Ldr.y*Ldr.w;
        graded*=float3(1.+.2*Sky.x,1.,1.-.20*Sky.x);
        float local=1.+(Film.w-1.)*.42*(1.-AO);
        graded=(graded-.18)*(Ldr.z*local)+.18;
        float shade=1.-smoothstep(.04,.35,v);
        float slope=(Film.y-.88)*.50;
        graded*=1.+slope-(Film.x-.55)*shade*.76-(Film.z-.26)*.70*smoothstep(.42,.90,v);
        graded*=max(.38,1.+(Tone.w-1.)*.33*AO);
        // Forward LDR projects the sky atlas in the actual light direction.
        // No second cloud scene or camera-centred scrolling shadow.
        float3 s=Sun.yxz;
        float3 metres=Rest.yxz*.01;
        float2 uv=(metres.xy+s.xy*(max(100.,400.-metres.z)/max(.08,s.z+.056)))*(.197/400.);
        uv-=Wind.yx*.00019*Wind.z*max(Wind.w,0.);
        float3 bank0=Texture2DSampleLevel(Clouds,CloudsSampler,uv,0.).rgb;
        float3 bank1=Texture2DSampleLevel(Clouds,CloudsSampler,(uv+bank0.rg*.061)*2.6,0.).rgb;
        float coverage=smoothstep(.474,.613,bank0.r*.57+bank1.r*.27+bank0.g*.09+.035);
        graded*=1.-.65*Sky.z*coverage*smoothstep(.048,.228,s.z);
        result=saturate(graded);
    #endif
    return result;
    """
    return custom(code,dict(Dye=raw,AO=ao,Contact=contact,Tone=param('FieldColor'),
                      Ldr=param('FieldLdr'),Film=param('FieldFilm'),Sky=param('FieldSky'),
                      Metal=metal,Clouds=bank(),Sun=param('FieldSun'),Wind=param('FieldWind'),
                      Rest=node('WorldPosition',world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)))
