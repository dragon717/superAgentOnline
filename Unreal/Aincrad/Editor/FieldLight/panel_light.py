"""Curved glass in the same sun as the world. Run after the FieldLight masters."""
from pathlib import Path
import sys
import unreal as u
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'People'))
import material_graph as G

ROOT='/Game/Runtime/FieldLight/'
G.folder(ROOT.rstrip('/'))
mpc=ROOT+'MPC_Panes'
collection=G.ed.load_asset(mpc) if G.ed.does_asset_exist(mpc) else G.tools.create_asset(
    'MPC_Panes',ROOT.rstrip('/'),u.MaterialParameterCollection,u.MaterialParameterCollectionFactoryNew())
names=['PaneSun','PaneLight']+[f'Pane{j}{suffix}' for j in range(4) for suffix in ('Center','Right','Up')]
existing={str(x.get_editor_property('parameter_name')):x for x in collection.get_editor_property('vector_parameters')}
if list(existing)!=names:
    collection.set_editor_property('vector_parameters',[
        G.settings(existing.get(k,u.CollectionVectorParameter()),parameter_name=k,default_value=u.LinearColor(0,0,0,0))
        for k in names])
    G.save(collection)

def parameter(name):
    return G.node('CollectionParameter',collection=collection,parameter_name=name)

def effect(path,slot,code,inputs):
    G.mat=G.ed.load_asset(path)
    if not G.mat:
        raise RuntimeError(path)
    prop=getattr(u.MaterialProperty,'MP_'+slot)
    source=G.graph.get_material_property_input_node(G.mat,prop)
    if not source:
        return
    tag='SAO_PANES_'+slot
    if isinstance(source,u.MaterialExpressionCustom) and source.get_editor_property('desc')==tag:
        source.set_editor_property('code',code)
    else:
        socket=G.graph.get_material_property_input_node_output_name(G.mat,prop)
        layer=G.custom(code,dict(Under=(source,socket),**inputs()))
        G.settings(layer,desc=tag)
        G.setout(layer,slot)
    G.save(G.mat)
    u.log('SAO_PANE '+path+' '+slot)

def receivers():
    return dict(Pos=G.node('WorldPosition'),N=G.node('PixelNormalWS'),**{k:parameter(k) for k in names})

code=(Path(__file__).with_name('panel_shadow.hlsl')).read_text()
for name in ('M_Land','M_FieldMobile','M_Field'):
    effect(ROOT+name,'BASE_COLOR',code,receivers)
# Never rewrite the original UI atlas or its alpha. Keep the after-motion-blur
# desktop pass and use a distinct material for in-world spatial surfaces.
for name in ('M_PanelDesk','M_PanelSpatial'):
    if not G.ed.does_asset_exist(ROOT+name):
        if not G.ed.duplicate_asset('/Game/Runtime/M_Glass',ROOT+name):raise RuntimeError(name)
    effect(ROOT+name,'EMISSIVE_COLOR','''
    float facing=abs(dot(normalize(N),PaneSun.xyz));
    float rim=1.-saturate(abs(dot(N,Eye)));
    float reflection=pow(saturate(dot(reflect(-Eye,N),PaneSun.xyz)),24.);
    float coat=(.023*facing+.068*rim*rim+.11*reflection)*PaneLight.w;
    float protect=1.-smoothstep(.26,.76,max(Under.r,max(Under.g,Under.b)));
    return Under + PaneLight.rgb*coat*protect;
    ''',lambda:dict(N=G.node('PixelNormalWS'),Eye=G.node('CameraVectorWS'),
                     PaneSun=parameter('PaneSun'),PaneLight=parameter('PaneLight')))
