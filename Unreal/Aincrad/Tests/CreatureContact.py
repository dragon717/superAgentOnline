"""Blender background import test for the serialized M02 rig and every worn piece."""
from collections import Counter
from pathlib import Path
import json
import struct
import sys

import bpy
from mathutils.bvhtree import BVHTree
import numpy as np


def geometry(obj,graph):
    evaluated=obj.evaluated_get(graph)
    surface=evaluated.to_mesh()
    try:
        p=np.empty(len(surface.vertices)*3,dtype='f')
        surface.vertices.foreach_get('co',p)
        transform=np.asarray(evaluated.matrix_world)
        p=p.reshape(-1,3)@transform[:3,:3].T+transform[:3,3]
        assert np.isfinite(p).all()
        ix=np.empty(len(surface.loops),dtype=np.int32)
        surface.loops.foreach_get('vertex_index',ix)
        return p,ix.reshape(-1,3)
    finally:
        evaluated.to_mesh_clear()


def tree(p,tri):
    return BVHTree.FromPolygons(p.tolist(),tri.tolist(),all_triangles=True)


def verify(file):
    with file.open('rb') as stream:
        header=struct.unpack('<4sIIII',stream.read(20))
        assert header[0]==b'glTF'
        doc=json.loads(stream.read(header[3]))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.render.fps=30
    bpy.ops.import_scene.gltf(filepath=str(file),merge_vertices=False)
    arm,=[o for o in scene.objects if o.type=='ARMATURE']
    assert len(arm.data.bones)==len(doc['skins'][0]['joints'])
    first,last=arm.animation_data.action.frame_range
    assert abs(first)<1.e-5 and abs(last-37.2)<.001
    objects=[o for o in scene.objects if o.type=='MESH']
    body,=[o for o in objects if o.name=='Hide']
    names=[m['name'] for m in doc['meshes']]
    gear=names[names.index('Wrap'):]
    wearable=[o for o in objects if o.name.rsplit('.',1)[0] in gear]
    assert len(wearable)==len(gear),(len(wearable),len(gear))
    errors=Counter()
    for sample in range(49):
        at=first+(last-first)*sample/48.
        scene.frame_set(int(at),subframe=at-int(at))
        graph=bpy.context.evaluated_depsgraph_get()
        base=tree(*geometry(body,graph))
        for obj in wearable:
            overlaps=base.overlap(tree(*geometry(obj,graph)))
            if overlaps:
                errors[obj.name]+=1
                if errors[obj.name]<=2:
                    print('Contact',sample,obj.name,len(overlaps),flush=True)
    if errors:raise AssertionError(errors)
    print(f'PASS {file.name} import, {len(wearable)} worn sections across 49 samples, zero skin crossings')


if __name__=='__main__':
    for path in sys.argv[sys.argv.index('--')+1:]:
        verify(Path(path).resolve())
