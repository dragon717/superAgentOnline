"""Blender background check. Pass the compiled Townsfolk and optional sample count after --."""
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree


def mesh(stream):
    points, indices = struct.unpack("<II", stream.read(8))
    assert points and indices and indices % 3 == 0
    pos = np.frombuffer(stream.read(points * 12), dtype="<f4").reshape(-1, 3)
    tri = np.frombuffer(stream.read(indices * 4), dtype="<u4").reshape(-1, 3)
    assert np.isfinite(pos).all() and len(pos) == points and tri.max() < points
    tree = BVHTree.FromPolygons(pos.tolist(), tri.tolist(), all_triangles=True)
    return tree, pos, tri


def past_wrist(garment, palm, wrist, middle):
    """Return the most distal surface crossing, in mm along the hand."""
    overlap = np.asarray(palm[0].overlap(garment[0]), dtype=int)
    if not len(overlap):
        return 0.
    forward = (middle-wrist)/np.linalg.norm(middle-wrist)
    a = palm[1][palm[2][overlap[:, 0]]].astype(float)
    b = garment[1][garment[2][overlap[:, 1]]].astype(float)
    extent = (a-wrist)@forward
    reach = float(np.max(np.min(extent, axis=1)))
    mixed = np.max(extent, axis=1) > max(0., reach)
    # Each end of the intersection segment is an edge against the
    # opposing triangle. A sleeve may legitimately cover the forearm.
    for p, q in ((a[mixed], b[mixed]), (b[mixed], a[mixed])):
        if not len(p):
            break
        e, f = q[:, 1]-q[:, 0], q[:, 2]-q[:, 0]
        dot = lambda x, y: np.einsum('ij,ij->i', x, y)
        for edge in range(3):
            x = p[:, edge]
            ray = p[:, (edge+1) % 3]-x
            h = np.cross(ray, f)
            det = dot(e, h)
            valid = np.abs(det) > 1.e-10
            det = np.where(valid, det, 1.)
            z = x-q[:, 0]
            cross = np.cross(z, e)
            u, v, t = dot(z, h)/det, dot(ray, cross)/det, dot(f, cross)/det
            inside = valid & (u >= 0.) & (v >= 0.) & (u+v <= 1.) & (t >= 0.) & (t <= 1.)
            if inside.any():
                hit = x[inside]+ray[inside]*t[inside, None]
                reach = max(reach, float(np.max((hit-wrist)@forward)))
    return max(0., reach)


def review(binary, ticks, gale):
    errors = []
    wrist_peak = np.zeros((8, 2))
    maxima = np.zeros((8, 2, 2))
    with subprocess.Popen([str(Path(binary).resolve()), "--wind-contacts" if gale else "--contacts", str(ticks)],
                          cwd=Path(__file__).resolve().parents[1], stdout=subprocess.PIPE) as job:
        for role in range(8):
            for near in (1, 0):
                for k in range(ticks):
                    actor, level, tick, *support = struct.unpack("<5I", job.stdout.read(20))
                    assert (role, near, k) == (actor, level, tick)
                    *parts, prop = [mesh(job.stdout) for _ in range(4)]
                    wrist = np.frombuffer(job.stdout.read(96), dtype="<f8").reshape(2, 2, 3)
                    if parts[1][0].overlap(parts[2][0]):
                        errors.append((role, near, k, "hand-to-hand intersection"))
                    for j in (0, 1):
                        reach = past_wrist(parts[0], parts[j+1], *wrist[j])
                        wrist_peak[role, j] = max(reach, wrist_peak[role, j])
                        if reach > 0.1:
                            errors.append((role, near, k, j, "garment past wrist mm", round(reach, 3)))
                    for j, (tree, points, faces) in enumerate(parts):
                        hits = prop[0].overlap(tree)
                        if hits:
                            errors.append((role, near, k, j, "triangle overlaps", len(hits)))
                        if j and support[j-1]:
                            # Only rendered vertices can support a prop. The
                            # uncovered palm of a one-handed action is exempt.
                            dist = min(prop[0].find_nearest(Vector(p))[3] for p in points[np.unique(faces)])
                            maxima[role, near, j-1] = max(maxima[role, near, j-1], dist)
                            if dist > (4. if near else 5.):
                                errors.append((role, near, k, j, "gap mm", round(dist, 3)))
                print("Actor", role, "near" if near else "far", "support gaps mm (0 = free)",
                      maxima[role, near].round(3), flush=True)
        assert job.stdout.read(1) == b"" and job.wait() == 0
    print("Maximum distance past wrist mm", wrist_peak.round(3), flush=True)
    if errors:
        raise AssertionError((len(errors), errors[:10]))
    print("PASS", ticks * 16, "poses with both hands and workwear clear of prop triangles")


def running(binary, ticks):
    """Independent contact pass for Tests/Reconstruction.cpp. Indices follow tailoring::Cut."""
    names = ('jacket', 'bag', 'legs', 'soles', 'hips', 'letter', 'hands', 'apron', 'boots')
    pairs = ((2,0),(2,5),(0,5),(0,1),(2,1),(4,0),(4,5),(6,5),(6,1),(6,2),(6,0),
             (2,7),(7,0),(6,7),(8,7),(8,0),(3,0))
    issues = []
    tested = 0
    with subprocess.Popen([str(Path(binary).resolve()), "--run-contacts", str(ticks)],
                          cwd=Path(__file__).resolve().parents[1], stdout=subprocess.PIPE) as job:
        for role in range(8):
            for near in (1,0):
                for k in range(ticks):
                    assert struct.unpack("<3I",job.stdout.read(12)) == (role,near,k)
                    parts=[]
                    for name in names:
                        size, = struct.unpack("<I",job.stdout.read(4))
                        assert size % 9 == 0
                        if not size:
                            parts.append(None)
                            continue
                        xyz=np.frombuffer(job.stdout.read(size*4),'<f4').reshape(-1,3)
                        assert np.isfinite(xyz).all() and xyz.size==size
                        tri=np.arange(len(xyz)).reshape(-1,3)
                        parts.append(BVHTree.FromPolygons(xyz.tolist(),tri.tolist(),all_triangles=True))
                    required=[0,2,3,4,6,8]
                    if role in (0,4):required.append(7)
                    if role in (1,3,5):required.append(1)
                    if role==1:required.append(5)
                    assert all(parts[i] is not None for i in required)
                    for i,j in pairs:
                        if parts[i] is None or parts[j] is None:continue
                        tested+=1
                        contacts=parts[i].overlap(parts[j])
                        if contacts:issues.append((role,near,k,names[i],names[j],len(contacts)))
                print('Running',role,'near' if near else 'far',ticks,'poses',flush=True)
        assert not job.stdout.read(1) and job.wait()==0
    if issues:raise AssertionError((len(issues),issues[:16]))
    print('PASS',16*ticks,'running poses and',tested,'surface pairs without triangle overlaps')


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:]
    if "--run" in args[2:]:
        running(args[0],int(args[1]))
    else:
        review(args[0], int(args[1]) if len(args) > 1 else 96, "--wind" in args[2:])
