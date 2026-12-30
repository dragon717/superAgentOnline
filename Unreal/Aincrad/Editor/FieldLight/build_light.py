"""UE 5.9 PythonScript commandlet. Build light-aware derivatives without
rewriting the artist's materials, textures or instance overrides. Regenerate
after changing the source masters. Only this script owns Runtime/FieldLight.
"""
from pathlib import Path
import sys
import os
import unreal as u

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'People'))
import material_graph as G
sys.path.insert(0,str(Path(__file__).resolve().parent))
import environment as env
from material_graph import node, custom, setout, wire, settings, save, ed, graph, tools
dest='/Game/Runtime/FieldLight'
G.folder(dest)

vectors={
    'FieldFinish':(.5,.72,1.12,1.),     # roughness, Fresnel, AO, scatter
    'FieldSun':(-.5,.4,.77,1.),      # direction to the sun, direct shadow
    'FieldEdge':(.73,.94,1.,0.),      # rim, contact, weather, reserved
    'FieldAir':(.52,.68,.84,1.46)      # aerial colour, density
}
vectors.update(env.environment)
vectors.update({'FieldContact%d'%i:(0.,0.,-900.,0.) for i in range(10)})
mpc=dest+'/MPC_FirstFloor'
collection=ed.load_asset(mpc) if ed.does_asset_exist(mpc) else tools.create_asset(
    'MPC_FirstFloor',dest,u.MaterialParameterCollection,u.MaterialParameterCollectionFactoryNew())
if not collection:raise RuntimeError('MPC_FirstFloor')
only_return=os.environ.get('SAO_TIDE_RETURN_ONLY')=='1'
params={str(v.get_editor_property('parameter_name')):v for v in collection.get_editor_property('vector_parameters')}
if not only_return:
    collection.set_editor_property('vector_parameters',[
        settings(params.get(k,u.CollectionVectorParameter()),parameter_name=k,default_value=u.LinearColor(*v))
        for k,v in vectors.items()])
    save(collection)
def param(name):
    return node('CollectionParameter',collection=collection,parameter_name=name)
def source(slot,dflt=None):
    prop=getattr(u.MaterialProperty,'MP_'+slot)
    src=graph.get_material_property_input_node(G.mat,prop)
    return (src,graph.get_material_property_input_node_output_name(G.mat,prop)) if src else dflt
def duplicate(path):
    out=dest+'/'+path.split('/')[-1]
    if ed.does_asset_exist(out):
        if not ed.delete_asset(out):raise RuntimeError('replace '+out)
    copy=ed.duplicate_asset(path,out)
    if not copy:raise RuntimeError('copy '+path)
    return copy

def contact():
    # The ten compact footprint spheres are supplied by live feet, never
    # texture projections fixed to a tile. UE world position is in cm.
    inputs=dict(WS=node('WorldPosition'),Edge=param('FieldEdge'),Phase=param('FieldPhase'),K=param('FieldFinish'))
    code=['float3 posM=WS*.01; float occlusion=0., ambient=0.;']
    # Skip all eight giant footprints outside their local rectangle.
    # posM is in UE axes relative to the first-floor anchor.

    for i in range(10):
        inputs['Q%d'%i]=param('FieldContact%d'%i)
        if i==2:code.append('[branch] if(abs(posM.x-1507.)<78. && abs(posM.y-310.)<104.){')
        code.append('''{ float4 q=Q%d;
        float3 d=posM-q.xyz;
        float invR=rcp(max(.01,q.w));
        float s=saturate(1.-dot(d.xy,d.xy)*invR*invR*.48);
        occlusion=max(occlusion, s*s*saturate(1.-abs(d.z)*invR*1.75)*step(.001,q.w));
        #if FEATURE_LEVEL <= FEATURE_LEVEL_ES3_1
          float radius=max(.015,q.w*.86+Phase.z*.58);
          float falloff=saturate(1.-dot(d,d)/(radius*radius));
          ambient=max(ambient,falloff*step(.01,q.w));
        #endif
        }'''%i)
    code.append('}')
    code.append('return (1.-.76*saturate(Edge.y*occlusion))*(1.-.23*saturate(K.z*ambient));')
    return custom('\n'.join(code),inputs,1)

def master(name):
    rebuilding = name=='M_TideReturn'
    tide = name=='M_Tide' or rebuilding
    shallow = name=='M_ShallowWater'
    land = name.split('/')[-1] in ('M_Land','M_FieldMobile','M_ShallowWater','M_DreamWater')
    human = name == 'People/M_Ada'
    if tide:
        G.start(name,True)
        dye=node('VertexColor')
        uv=node('TextureCoordinate')
        props=node('TextureCoordinate',coordinate_index=1)
        glow=G.mul(dye,G.mul((dye,'A'),2.4))
        if rebuilding:
            # The temporary masked pass shares the regular Tide BRDF and
            # baked cavity channels. UV2 belongs to the authored triangle
            # and remains stable on both rigid and deforming sections.
            settings(G.mat,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.5)
            at=node('TextureCoordinate',coordinate_index=2)
            amount=node('VectorParameter',parameter_name='AFBuild',default_value=u.LinearColor(1.,1.,1.,1.))
            paint=node('ScalarParameter',parameter_name='AFDye',default_value=1.)
            light=node('ScalarParameter',parameter_name='AFLight',default_value=1.)
            delta=custom('return (UV.x<.5?T.x:UV.x<1.5?T.y:T.z)-UV.y;',dict(UV=at,T=amount),1)
            setout(custom('return step(0.,Edge);',dict(Edge=delta),1),'OPACITY_MASK')
            color=custom('return smoothstep(-.02,.02,Dye-(1.-UV.y));',dict(Dye=paint,UV=at),1)
            dye=custom('return lerp(float3(.50,.55,.63),Base,Mask);',dict(Base=dye,Mask=color))
            glow=custom('''float edgeGap=min(abs(Edge),abs(Dye+UV.y-1.));
                float trace=1.-smoothstep(.001,.009,edgeGap);
                return lerp(float3(.083,.087,.091),Emit,Finish)+trace*float3(3.2,1.6,.36);''',
                dict(Edge=delta,Dye=paint,UV=at,Emit=glow,Finish=light))
        setout(dye,'BASE_COLOR')
        setout(glow,'EMISSIVE_COLOR')
        if rebuilding:
            setout(custom('return lerp(.71,D.y,T);',dict(D=uv,T=light),1),'ROUGHNESS')
            setout(custom('return P.y*T;',dict(P=props,T=light),1),'METALLIC')
        else:
            setout(custom('return D.y;',dict(D=uv),1),'ROUGHNESS')
            setout(custom('return P.y;',dict(P=props),1),'METALLIC')
        setout(custom('return D.x;',dict(D=uv),1),'AMBIENT_OCCLUSION')
    else:
        G.mat=duplicate('/Game/Runtime/'+name)
        name=name.split('/')[-1]
    raw=source('BASE_COLOR')
    rough=source('ROUGHNESS',.6)
    spec=source('SPECULAR',.5)
    ambient=source('AMBIENT_OCCLUSION',1.)
    glow=source('EMISSIVE_COLOR',0.)
    transmit=source('SUBSURFACE_COLOR')
    if name in ('M_R8_FoliageOpaque','M_RealTree','M_Grove'):
        raw,rough,transmit=env.plant(name,raw,rough,transmit,source,param)
    if not raw and not shallow:raise RuntimeError(name+' has no base surface')
    knobs=param('FieldFinish')
    sun=param('FieldSun')
    edge=param('FieldEdge')
    air=param('FieldAir')
    N=node('PixelNormalWS')
    V=node('CameraVectorWS')
    hit=contact() if land else 1.
    tissue=0.
    if tide or human:
        # UE Subsurface uses opacity as the extinction control. The unlit
        # pigment and backlight mask are exactly zero on hard scales.
        settings(G.mat,shading_model=u.MaterialShadingModel.MSM_SUBSURFACE)
        tissue=custom('return saturate(P.x);',dict(P=props),1) if tide else .34
        setout(custom('return Tint*float3(1.,.46,.28)*saturate(T*K.w*1.75);',
                      dict(Tint=raw,K=knobs,T=tissue)),'SUBSURFACE_COLOR')
        setout(custom('return 1.-saturate(T*K.w*.85);',dict(T=tissue,K=knobs),1),'OPACITY')
    elif transmit:
        setout(custom('return D*max(0.,K.w);',dict(D=transmit,K=knobs)),'SUBSURFACE_COLOR')
    if not shallow:
        setout(custom('''float shift=2.*K.x-1.;
            return clamp(lerp(R,shift<0?.038:.99,abs(shift)),.016,1.);''',
                      dict(R=rough,K=knobs),1),'ROUGHNESS')
        # Preserve the native microfacet BRDF. Modulate F0, with a
        # Schlick-shaped angular response on top of the material value.
        setout(custom('''float f=pow(saturate(1.-abs(dot(N,V))),5.);
            return saturate(S*max(0.,K.y)*(1.+(K.y-1.)*f));''',
                      dict(S=spec,K=knobs,N=N,V=V),1),'SPECULAR')
        occl=custom('return saturate(1.-(1.-A)*K.z);',dict(A=ambient,K=knobs),1)
        setout(occl,'AMBIENT_OCCLUSION')
        setout(env.scene_base(raw,occl,hit,param,source('METALLIC',0.)),'BASE_COLOR')
    # Weak sky response around the reflected horizon and a separate,
    # directional back light. Existing emission remains independent.
    args=dict(Emit=glow,Dye=glow if shallow else raw,N=N,V=V,K=knobs,Sun=sun,
              Edge=edge,Air=air,D=node('PixelDepth'),T=tissue,Contact=hit,R=rough,
              Mist=param('FieldMist'),Phase=param('FieldPhase'))
    code='''
    float3 original=Emit;
    float3 base=Dye;
    float NoV=saturate(abs(dot(N,V)));
    float glancing=pow(1.-NoV,5.);
    float back=saturate(dot(N,-Sun.xyz)*.72+.28);
    float3 sky=lerp(float3(.25,.32,.39),float3(.68,.85,1.),saturate(.5+reflect(-V,N).z*.5));
    float3 grazing=K.y*glancing*sky*(.035+.09*(1.-saturate(R)));
    float rim=Edge.x*pow(1.-NoV,2.4)*back*.22;
    float3 accent=grazing+rim*float3(.64,.84,1.);
    #if FEATURE_LEVEL <= FEATURE_LEVEL_ES3_1
        // Forward mobile fallback for thickness-dependent backscatter.
        float through=pow(saturate(dot(V,-Sun.xyz)),2.)*back;
        accent+=base*float3(1.,.44,.27)*T*K.w*(.16+.84*through);
        float distM=max(D*.01-Mist.y,0.);
        float optical=distM*.00135*Air.w*Mist.x;
        float airFalloff=1.-exp2(-optical);
        float g=clamp(Phase.x,0.,.9);
        float angle=dot(-V,Sun.xyz);
        float denom=max(.025,1.+g*g-2.*g*angle);
        float halo=(1.-g*g)*rsqrt(denom)/denom;
        float haze=1.-exp2(-.002*min(distM,Phase.y)*Mist.x*Mist.z);
        float beam=haze*Mist.w*min(halo,8.)*.11;
        original=lerp(original,Air.rgb*Edge.z,airFalloff*.58);
        original+=(Air.rgb*haze*.12+float3(1.,.92,.80)*beam)*Edge.z;
    #endif
    return original+accent*Edge.z*Contact;
    '''
    if shallow:
        code=code.replace('float3 original=Emit;','float3 original=Emit*Contact;').replace(
            'K.y*glancing*sky','K.y*glancing*sky*lerp(2.,.1,K.x)')
    setout(custom(code,args),'EMISSIVE_COLOR')
    save(G.mat)
    u.log('FIELD_MASTER '+G.mat.get_path_name())

masters=['M_Field','M_FieldMobile','Landscape/M_Land','Landscape/M_Grove','Landscape/M_RealTree',
         'M_ShallowWater','Water/M_DreamWater','Water/M_Waterfall',
         'FoliageR8/M_R8_FoliageOpaque','FoliageR8/M_R8_BarkStem',
         'FloraR9/M_R9_MossRock','People/M_Ada','People/M_Cloth',
         'People/M_Cornea','People/M_Groom','M_Tide','M_TideReturn']
if only_return:
    master('M_TideReturn')
else:
    for name in masters:master(name)
    env.build_day(param)
    # Desktop menu text must be composed after temporal accumulation. The XR
    # compositor retains the original glass and depth behaviour.
    panel=dest+'/M_PanelDesk'
    if ed.does_asset_exist(panel):
        desk=ed.load_asset(panel)
    else:
        desk=ed.duplicate_asset('/Game/Runtime/M_Glass',panel)
    settings(desk,translucency_pass=u.MaterialTranslucencyPass.MTP_AFTER_MOTION_BLUR)
    save(desk)
    instances=0
    for folder in ('FoliageR8','FloraR9'):
        for path in ed.list_assets('/Game/Runtime/'+folder,recursive=False,include_folder=False):
            if not path.split('/')[-1].startswith('MI_'):continue
            mi=duplicate(path.split('.')[0])
            parent=ed.load_asset(dest+'/'+mi.get_editor_property('parent').get_name())
            if not parent:raise RuntimeError('parent '+str(path))
            graph.set_material_instance_parent(mi,parent)
            graph.update_material_instance(mi)
            save(mi)
            instances+=1
    u.log('FIELD_FINISH masters=%d instances=%d'%(len(masters)+1,instances))

    # Add pane light only after the receiver materials have their original finish.
    import panel_light
