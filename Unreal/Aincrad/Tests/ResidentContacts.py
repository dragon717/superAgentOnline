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


def review(binary, ticks):
    errors = []
    maxima = np.zeros((8, 2, 2))
    with subprocess.Popen([str(Path(binary).resolve()), "--contacts", str(ticks)],
                          cwd=Path(__file__).resolve().parents[1], stdout=subprocess.PIPE) as job:
        for role in range(8):
            for near in (1, 0):
                for k in range(ticks):
                    actor, level, tick, *support = struct.unpack("<5I", job.stdout.read(20))
                    assert (role, near, k) == (actor, level, tick)
                    *parts, prop = [mesh(job.stdout) for _ in range(4)]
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
    if errors:
        raise AssertionError((len(errors), errors[:10]))
    print("PASS", ticks * 16, "poses with both hands and workwear clear of prop triangles")


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:]
    review(args[0], int(args[1]) if len(args) > 1 else 96)
