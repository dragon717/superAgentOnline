"""UE 5.9 -run=pythonscript. Feather only desktop player grass and flowers."""
from pathlib import Path
import sys
import unreal as ue
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "People"))
import material_graph as G
from material_graph import graph, node, save

source = "/Game/Runtime/FieldLight/"
dest = "/Game/Desktop/PlayerTrees/"
G.folder(dest.rstrip("/"))


def copy(name, out):
    path = dest + out
    if G.ed.does_asset_exist(path) and not G.ed.delete_asset(path):
        raise RuntimeError("Cannot replace generated " + path)
    asset = G.ed.duplicate_asset(source + name, path)
    if not asset:
        raise RuntimeError("Cannot copy " + name)
    return asset


def main():
    mat = G.mat = copy("M_R8_FoliageOpaque", "M_GrassEdge")
    old = graph.get_material_property_input_node(mat, ue.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    if not old:
        raise RuntimeError("Expected the wind deformation from FieldLight")
    space = ue.MaterialPositionTransformSource
    pivot = node("TransformPosition",
        transform_source_type=space.TRANSFORMPOSSOURCE_INSTANCE,
        transform_type=space.TRANSFORMPOSSOURCE_WORLD)
    G.wire(node("Constant3Vector", constant=ue.LinearColor(0., 0., 0., 1.)), pivot)
    rest = node("WorldPosition", world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    # Every vertex of the same clump uses the same factor. Avoid alpha testing,
    # pixel noise and frame-dependent variation. The pivot stays at planted depth.
    fade = G.custom("""
        float offset=.04+.54*Seed;
        float keep=smoothstep(offset,offset+.34,saturate(Coverage));
        precise float3 delta=Motion*keep+(Pivot-Rest)*(1.-keep);
        return round(delta*100.)*.01;
    """, dict(Motion=old, Rest=rest, Pivot=pivot, Seed=node('PerInstanceRandom'),
              Coverage=node('PerInstanceFadeAmount')))
    G.setout(fade, "WORLD_POSITION_OFFSET")
    graph.layout_material_expressions(mat)
    save(mat)
    for name in ("MI_R9_GrassClump", "MI_R9_Wildflower"):
        mi = copy(name, name)
        graph.set_material_instance_parent(mi, mat)
        graph.update_material_instance(mi)
        save(mi)
    ue.log("GRASS_EDGE_OK clumps=2")


if __name__ == "__main__":
    main()
