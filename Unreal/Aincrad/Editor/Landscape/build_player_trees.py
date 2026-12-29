"""Build live-player LODs in UE 5.9, leaving the authored trees intact.

Run UnrealEditor-Cmd Aincrad.uproject -ExecutePythonScript=<absolute path to this script>
-RenderOffscreen -unattended -NoSound -NoP4. The PythonScript commandlet lacks the mesh subsystem.
"""
from pathlib import Path
import json
import unreal as ue

ART = "/Game/Runtime/FoliageR8"
TARGET = "/Game/Desktop/PlayerTrees"
ROOT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
META = json.loads((ROOT / "Art/People/RealTrees_R8/R8_HeroTrees_meta.json").read_text(encoding="utf-8"))["trees"]
FLORA = json.loads((ROOT / "Art/People/Flora_R9/R9_Flora_meta.json").read_text(encoding="utf-8"))["flora"]
ASSETS = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
MESHES = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
if MESHES is None:
    raise RuntimeError("Use the full editor with -ExecutePythonScript for mesh reduction")
SCREENS = [1., .137, .066, .030]
KEEP = {"Leaves": [1., .32, .09, .022], "Trunk": [1., .45, .16, .046]}


def build(folder, name, count, ratios, screens):
    src_path = f"{folder}/{name}"
    path = f"{TARGET}/{name}"
    src = ASSETS.load_asset(src_path)
    if not isinstance(src, ue.StaticMesh) or src.get_num_triangles(0) != count:
        raise RuntimeError(f"Unexpected authored geometry in {src_path}")
    if ASSETS.does_asset_exist(path):
        mesh = ASSETS.load_asset(path)
        if not isinstance(mesh, ue.StaticMesh) or mesh.get_num_triangles(0) != count:
            raise RuntimeError(f"Incompatible player copy {path}")
    else:
        mesh = ASSETS.duplicate_asset(src_path, path)
    if not mesh or mesh == src or mesh.get_path_name() != f"{path}.{name}":
        raise RuntimeError(f"Could not create independent mesh {path}")
    options = ue.StaticMeshReductionOptions(auto_compute_lod_screen_size=False,
        reduction_settings=[ue.StaticMeshReductionSettings(percent_triangles=p, screen_size=s)
                            for p, s in zip(ratios, screens)])
    levels = MESHES.set_lods(mesh, options)
    tris = [mesh.get_num_triangles(i) for i in range(levels)]
    sizes = MESHES.get_lod_screen_sizes(mesh)
    if levels != len(screens) or len(sizes) != levels or tris[0] != count or tris[-1] <= 0:
        raise RuntimeError(f"Invalid levels for {name}: {sizes}, {tris}")
    if any(abs(a-b) > .0001 for a, b in zip(sizes, screens)) or any(a<=b for a,b in zip(tris,tris[1:])):
        raise RuntimeError(f"Invalid screen transitions for {name}: {sizes}, {tris}")
    if mesh.get_editor_property("nanite_settings").get_editor_property("enabled"):
        raise RuntimeError(f"Unexpected Nanite fallback for {name}")
    if not ASSETS.save_loaded_asset(mesh, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {path}")
    ue.log(f"PLAYER_TREE name={name} levels={levels} triangles={tris}")
    return tris


def main():
    if not ASSETS.does_directory_exist(TARGET):
        ASSETS.make_directory(TARGET)
    if len(META) != 7:
        raise RuntimeError("Expected seven R8 species")
    for info in META.values():
        for part, key in (("Leaves", "leaf"), ("Trunk", "trunk")):
            build(ART, info[key+"Mesh"], info[key+"Tris"], KEEP[part], SCREENS)
    for part in ("GrassClump", "Wildflower"):
        item = FLORA[part]
        build("/Game/Runtime/FloraR9", item["assetName"], item["tris"],
              [1., .56, .28, .13], [1., .054, .032, .017])
    ue.log(f"PLAYER_TREES_OK species={len(META)} ground=2 levels={len(SCREENS)}")


if __name__ == "__main__":
    main()
