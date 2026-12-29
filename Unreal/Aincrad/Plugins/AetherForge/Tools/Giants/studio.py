"""Blender 5.x. Build editable sculpture or re-render/re-export the active .blend.
The 'export' path reads current scene vertices, preserving manual revisions.
"""
import bpy, sys, os, math, numpy as np, json
from mathutils import Vector
from pathlib import Path
R=Path(os.environ['AF_GIANT_OUTPUT'])
args=sys.argv[sys.argv.index('--')+1:]
action,key=args[0:2];NAME={'A':'巡行者','B':'守滩兽'}[key]
args=args[2:]
STEM=R/'models'/(NAME+'-雕刻灰模.blend')
def aim(obj,at):
    obj.rotation_euler=(Vector(at)-obj.location).to_track_quat('-Z','Y').to_euler()
def create():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s=bpy.context.scene
    s.name='渡口 · '+NAME;s.unit_settings.system='METRIC';s.unit_settings.scale_length=1
    s.world=bpy.data.worlds.new('石膏室');s.world.use_nodes=True # Blender 5.3
    bg=s.world.node_tree.nodes.get('Background')
    bg.inputs['Color'].default_value=(.72,.78,.84,1)
    bg.inputs['Strength'].default_value=.41
    # The drawing is kept out of the geometry. The grey values only help
    # read the different sculpted materials, never the surface details.
    tones={'skin':.29,'shade':.21,'scale':.427,'plate':.53,'crest':.31,'groove':.124,'seam':.251,'tusk':.684,'rim':.557,'stone':.527,'stone2':.469,'pale':.67,'flag':.373,'vine':.294,'roof':.245,'iron':.223,'bronze':.328,'bone':.648,'hoof':.254,'eye':.375,'iris':.195,'black':.041,'shine':.95}
    mats={}
    for group,t in tones.items():
        material=bpy.data.materials.new('素模 · '+group)
        material.use_nodes=True
        if key=='B' and group not in ('tusk','eye','shine','black','iris','bone'):
            t*=.51 if group!='plate' else .64
        color=(t,t*.994,t*.972,1.)
        material.diffuse_color=color
        node=material.node_tree.nodes['Principled BSDF']
        node.inputs['Base Color'].default_value=color
        node.inputs['Roughness'].default_value=.38 if group in ('eye','iris') else .78
        mats[group]=material
    a=np.load(R/'versions'/(key+'-raw.npz'),allow_pickle=False)
    groups={}
    for i,(name,tone,bone) in enumerate(a['parts'].tolist()):
        group=name.split(' / ')[0]
        if group not in groups:
            collection=bpy.data.collections.new(group);s.collection.children.link(collection);groups[group]=collection
        v=np.ascontiguousarray(a['v'+str(i)],dtype='f')
        f=np.ascontiguousarray(a['f'+str(i)],dtype='i')
        mesh=bpy.data.meshes.new(name)
        mesh.vertices.add(len(v));mesh.vertices.foreach_set('co',v.reshape(-1))
        mesh.loops.add(f.size);mesh.loops.foreach_set('vertex_index',f.reshape(-1))
        mesh.polygons.add(len(f));mesh.polygons.foreach_set('loop_start',np.arange(0,f.size,3,dtype='i'))
        mesh.update(calc_edges=True)
        if tone not in ('stone','stone2','pale','roof'):
            mesh.polygons.foreach_set('use_smooth',np.ones(len(f),dtype=bool))
        if tone in ('plate','scale','stone','stone2','rim','crest','tusk','iron','bronze') and hasattr(mesh,'set_sharp_from_angle'):
            mesh.set_sharp_from_angle(angle=.67)
        mesh.materials.append(mats[tone])
        obj=bpy.data.objects.new(name,mesh)
        obj['tide_id']=i;obj['surface']=tone;obj['bone']=bone;obj['part']=name
        groups[group].objects.link(obj)
    setup=bpy.data.collections.new('90 观察与灯光');s.collection.children.link(setup)
    def light(code,power,pos,size,col,center):
        d=bpy.data.lights.new(code,'AREA');d.energy=power;d.shape='DISK';d.size=size;d.color=col
        o=bpy.data.objects.new(code,d);setup.objects.link(o);o.location=pos;aim(o,center)
    h=13.72 if key=='A' else 7.72
    light('西南窗',18400.,(17,-32,41),15,(1.,.933,.852),(0,0,h*.7))
    light('北侧反光',14800.,(-23,15,31),24,(.814,.885,1.),(0,0,h))
    light('冠部',11200.,(-6,-6,52),18,(1.,.986,.946),(0,0,h))
    light('前侧补光',4600.,(34,14,19),19,(.89,.93,1.),(0,0,h*.68))
    floor=bpy.data.meshes.new('底板')
    floor.from_pydata([(-2400,-2400,-.015),(2400,-2400,-.015),(2400,2400,-.015),(-2400,2400,-.015)],[],[(0,1,2,3)])
    backdrop=bpy.data.objects.new('地面 · 0 m',floor);setup.objects.link(backdrop)
    floor.materials.append(mats['pale'])
    for name in ('侧面','正面','背面','俯视','全貌','头部','关节','斜后','近看','等比'):
        d=bpy.data.cameras.new(name);o=bpy.data.objects.new(name,d);setup.objects.link(o)
        s.camera=o;place_camera(s,name)
    s.camera=bpy.data.objects.get('全貌')
    s.render.resolution_percentage=100;s.render.fps=30
    s.render.engine='CYCLES';s.cycles.device='CPU';s.cycles.samples=12;s.cycles.max_bounces=4;s.cycles.diffuse_bounces=2;s.cycles.use_denoising=True
    s.render.threads_mode='FIXED';s.render.threads=7
    s.render.image_settings.file_format='PNG';s.render.image_settings.color_mode='RGB'
    s.view_settings.view_transform='AgX';s.view_settings.exposure=-.77
    try:s.view_settings.look='AgX - Medium High Contrast'
    except:pass
    for area in bpy.context.screen.areas if bpy.context.screen else []:
        if area.type=='VIEW_3D':
            sp=area.spaces.active;sp.overlay.show_overlays=False;sp.shading.light='STUDIO';sp.shading.color_type='MATERIAL'
            sp.shading.show_cavity=True;sp.shading.cavity_type='WORLD';sp.shading.curvature_ridge_factor=1.35
            sp.region_3d.view_perspective='CAMERA';sp.region_3d.view_camera_zoom=16.
            sp.region_3d.view_location=Vector((0,0,h));sp.region_3d.view_distance=40.
    bpy.context.preferences.filepaths.save_version=0
    s['量尺']='1 Blender unit = 1 m · 四足站立 · +X 朝前 · +Z 朝上'
    s['配方']='AF / Giants / '+key
    bpy.ops.wm.save_as_mainfile(filepath=str(STEM),compress=True)
def place_camera(scene,name):
    A=key=='A';c=scene.camera
    center=Vector((-1.2 if A else -3.,0,13.7 if A else 7.95))
    side=-1 if A else 1
    dct={'全貌':(.52,side,.175),'侧面':(0,side,0),'正面':(1,0,0),'背面':(-1,0,0),'俯视':(0,0,1),'头部':(1,side*.84,.08),'关节':(.65,side,.05),'斜后':(-.97,side,.33),'近看':(.72,side,.02),'等比':(0,side,0)}
    if name=='头部':center=Vector((16,0,10) if A else (9,0,7.6))
    if name=='关节':center=Vector((10,-5,4) if A else (5.5,4.1,3.5))
    if name=='近看':center=Vector((17.1,-2.4,11.4) if A else (9.4,2.6,7.45))
    c.data.type='ORTHO';c.data.clip_end=1000
    c.location=center+Vector(dct[name]).normalized()*120
    aim(c,center)
    if name=='俯视':c.rotation_euler=(0,0,0 if A else math.pi)
    c.data.ortho_scale={'全貌':53 if A else 40,'侧面':54 if A else 41.5,'正面':32 if A else 19.5,
        '背面':32 if A else 19.5,'俯视':54 if A else 41.5,'头部':21 if A else 16.5,'斜后':51 if A else 39.,
        '近看':8.8 if A else 7.9,'关节':15.45 if A else 11.4,'等比':54}[name]
def render():
    s=bpy.context.scene
    for view in args:
        s.camera=bpy.data.objects[view]
        s.view_settings.exposure=-.77
        width=int(os.environ.get('TIDE_WIDTH','1440'))
        s.render.resolution_x=width
        s.render.resolution_y=int(width*(1. if view in ['正面','背面'] else .686 if view in ['全貌','头部','近看','斜后','关节'] else .627 if view=='侧面' else .542))
        if view=='俯视':bpy.data.objects['地面 · 0 m'].hide_render=True
        else:bpy.data.objects['地面 · 0 m'].hide_render=False
        s.cycles.samples=int(os.environ.get('TIDE_SAMPLES','8'))
        s.render.filepath=str(R/'Render'/(key+'-'+view+'.png'))
        bpy.ops.render.render(write_still=True)
def export():
    s=bpy.context.scene;dg=bpy.context.evaluated_depsgraph_get()
    full={};overview={};meta=[]
    for i,o in enumerate(sorted([q for q in s.objects if 'tide_id' in q],key=lambda q:q['tide_id'])):
        group=o['part'];material=o['surface'];bone=o['bone']
        meta.append([group,material,bone])
        def read(mesh,out):
            vs=np.empty((len(mesh.vertices),3),dtype='f')
            mesh.vertices.foreach_get('co',vs.ravel())
            tri=np.empty((len(mesh.loop_triangles),3),'i')
            mesh.loop_triangles.foreach_get('vertices',tri.ravel())
            mat=np.array(o.matrix_world,dtype='f')
            vs=vs@mat[:3,:3].T+mat[:3,3]
            out['v'+str(i)]=vs;out['f'+str(i)]=tri
        read(o.evaluated_get(dg).data,full)
        n=len(full['f'+str(i)])
        mod=o.modifiers.new('仅用于运行时','DECIMATE')
        ratio=.155
        if bone=='soft':ratio=.135
        if '颅骨' in group or '额骨' in group:ratio=.15
        if material in ('stone','stone2','pale','roof'):ratio=.465
        if material in ('eye','iris','black','shine','groove'):ratio=.39
        if material=='vine':ratio=.11
        mod.ratio=min(1.,max(ratio,62./n));mod.use_collapse_triangulate=True
        dg.update();read(o.evaluated_get(dg).data,overview);o.modifiers.remove(mod)
    for out,suffix in [(full,'full'),(overview,'lod')]:
        out['parts']=np.array(meta);print('TIDE export',suffix,len(meta),sum(len(v) for k,v in out.items() if k.startswith('f')),flush=True)
        np.savez(R/'versions'/(key+'-'+suffix+'.npz'),**out)
if action=='build':create()
if action in ('render','build') and args:render()
if action=='export':export()
