"""Blender background import test for the serialized M02 rig and every worn piece."""
from collections import Counter
import argparse
import subprocess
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
    clock=doc['animations'][0]['samplers'][0]['input']
    seconds,=doc['accessors'][clock]['max']
    assert doc['accessors'][clock]['count']==49 and seconds>0.
    assert abs(first)<1.e-5 and abs(last-seconds*scene.render.fps)<.001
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


def live(file,program,fps,frames,wind):
    # The game packet has compact indices. Refuse a stale reference before
    # reusing the GLB's part boundaries to test the live solved surfaces.
    with file.open('rb') as f:
        _,_,_,size,_=struct.unpack('<4sIIII',f.read(20))
        doc=json.loads(f.read(size))
        offset=f.tell()+8
        triangles=[]
        parts=[]
        total=0
        for m in doc['meshes']:
            prim,=m['primitives']
            indices=doc['accessors'][prim['indices']]
            f.seek(offset+doc['bufferViews'][indices['bufferView']]['byteOffset'])
            num=doc['accessors'][prim['attributes']['POSITION']]['count']
            ix=np.frombuffer(f.read(4*indices['count']),'<u4').reshape(-1,3)
            parts.append((m['name'],slice(total,total+num),ix))
            triangles.append(ix+total);total+=num
    assert parts[0][0]=='Hide'
    gear=parts[next(i for i,p in enumerate(parts) if p[0]=='Wrap'):]
    errors=Counter()
    with subprocess.Popen([str(program),'--motion',str(fps),str(frames),wind],
                          cwd=Path(__file__).resolve().parents[1],stdout=subprocess.PIPE) as child:
        try:
            all_ix=np.vstack(triangles).ravel()
            assert np.array_equal(np.frombuffer(child.stdout.read(all_ix.nbytes),'<u4'),all_ix)
            for k in range(frames):
                xyz=np.frombuffer(child.stdout.read(total*12),'<f4').reshape(total,3)
                assert np.isfinite(xyz).all()
                _,slot,ix=parts[0]
                body=tree(xyz[slot],ix)
                for tag,section,indices in gear:
                    overlap=body.overlap(tree(xyz[section],indices))
                    if overlap:
                        errors[tag]+=1
                        if errors[tag]<4:print('Live contact',wind,k,tag,len(overlap),flush=True)
        finally:
            child.stdout.close()
        assert child.wait()==0
    if errors:raise AssertionError(errors)
    print(f'PASS AFS1 {wind}, {len(gear)} pieces across {frames} live samples at {fps} Hz')


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('models',type=Path,nargs='+')
    parser.add_argument('--game',type=Path,help='Saurian test executable')
    parser.add_argument('--fps',type=int,default=30)
    parser.add_argument('--frames',type=int,default=228)
    parser.add_argument('--wind',choices=['calm','gale'],default='calm')
    args=parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    for path in args.models:
        if args.game:live(path,args.game.resolve(),args.fps,args.frames,args.wind)
        else:verify(path.resolve())
