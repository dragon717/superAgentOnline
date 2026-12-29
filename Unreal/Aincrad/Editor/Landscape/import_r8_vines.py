"""将 R9 Round 2 全部 5 套 1:1 大世界三维螺旋缠绕藤蔓与 L2 立体桥花静态网格体
（含 SM_R8_Vine_L2Bridge_Flowers 及石材代理）通过 glTF 2.0 Interchange 无损导入 UE 5.9。

之所以采用 glTF 2.0 并严格禁用 Nanite 抽稀与法线重算：
1) 100% 保留世界对齐坐标（L2Bridge/L3Falls/L5Arch/L6Island 采用 det=+1 循环置换，导入后与 FieldCM 零误差对齐）；
2) 强制 Import Normals + Explicit Tangents，保护 3D 立体三裂叶、弧面碗瓣桥花与木质藤茎的柔和受光法线；
3) 完整保留 TEXCOORD_0 与 COLOR_0 RGBA_U8（VCol.A 恒为 255，R/G/B 精确驱动 MI_R8_IvyLeaf / MI_R8_VineStem / MI_R9_Wildflower）；
4) 逐资产校验导入后三角数 == 源 glTF 三角数（lossless=True）且 naniteEnabled=False，杜绝任何破坏性抽稀。
"""
import json
import pathlib
import runpy
runpy.run_path(str(pathlib.Path(__file__).resolve().parents[1]/'derived_assets.py'))['editor_inputs']('vines')
import unreal as u

SRC_DIR = pathlib.Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "Art/People/Vines_R8"
DEST_PATH = "/Game/Runtime/FoliageR8"
FLORA_R9_MAT_PATH = "/Game/Runtime/FloraR9"

ASSETS = [
    ("SM_R8_Vine_L1Lamp_Stem",      "SM_R8_Vine_L1Lamp_Stem.gltf",      f"{DEST_PATH}/MI_R8_VineStem",          False),
    ("SM_R8_Vine_L1Lamp_Leaves",    "SM_R8_Vine_L1Lamp_Leaves.gltf",    f"{DEST_PATH}/MI_R8_IvyLeaf",           True),
    ("SM_R8_Vine_L5Arch_Stem",      "SM_R8_Vine_L5Arch_Stem.gltf",      f"{DEST_PATH}/MI_R8_VineStem",          False),
    ("SM_R8_Vine_L5Arch_Leaves",    "SM_R8_Vine_L5Arch_Leaves.gltf",    f"{DEST_PATH}/MI_R8_IvyLeaf",           True),
    ("SM_R8_Vine_L2Bridge_Stem",    "SM_R8_Vine_L2Bridge_Stem.gltf",    f"{DEST_PATH}/MI_R8_VineStem",          False),
    ("SM_R8_Vine_L2Bridge_Leaves",  "SM_R8_Vine_L2Bridge_Leaves.gltf",  f"{DEST_PATH}/MI_R8_IvyLeaf",           True),
    # R9 Round 2 新增：L2 拱桥真 3D 立体多瓣花簇（花萼+碗瓣+花蕊+花苞），精准绑定 MI_R9_Wildflower
    ("SM_R8_Vine_L2Bridge_Flowers", "SM_R8_Vine_L2Bridge_Flowers.gltf", f"{FLORA_R9_MAT_PATH}/MI_R9_Wildflower", True),
    ("SM_R8_Vine_L3Falls_Stem",     "SM_R8_Vine_L3Falls_Stem.gltf",     f"{DEST_PATH}/MI_R8_VineStem",          False),
    ("SM_R8_Vine_L3Falls_Leaves",   "SM_R8_Vine_L3Falls_Leaves.gltf",   f"{DEST_PATH}/MI_R8_IvyLeaf",           True),
    ("SM_R8_Vine_L6Island_Stem",    "SM_R8_Vine_L6Island_Stem.gltf",    f"{DEST_PATH}/MI_R8_VineStem",          False),
    ("SM_R8_Vine_L6Island_Leaves",  "SM_R8_Vine_L6Island_Leaves.gltf",  f"{DEST_PATH}/MI_R8_IvyLeaf",           True),
    ("SM_R8_StoneProxy_L1Lamp",     "StoneProxy_L1Lamp.gltf",           f"{DEST_PATH}/M_R8_StoneMossTest",      False),
]


def safe_set(obj, prop_name, value):
    try:
        obj.set_editor_property(prop_name, value)
        return True
    except Exception as e:
        u.log_warning(f"SAO_R8_VINE_IMPORT skip prop {prop_name}: {e}")
        return False


def read_gltf_expected_counts(gltf_path: pathlib.Path):
    """读取源 glTF 的顶点数、三角面数与包围盒，用于导入后严格校验 100% 无损。"""
    data = json.loads(gltf_path.read_text(encoding="utf-8"))
    acc = data["accessors"]
    prim = data["meshes"][0]["primitives"][0]
    pos_acc = acc[prim["attributes"]["POSITION"]]
    idx_acc = acc[prim["indices"]]
    return int(pos_acc["count"]), int(idx_acc["count"]) // 3, pos_acc.get("min"), pos_acc.get("max")


def configure_static_mesh(mesh, is_leaf):
    # 强制保留导入法线与显式切线，禁用自动重算与 MikkT 重写
    try:
        sm_sub = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
        opts = sm_sub.get_lod_build_settings(mesh, 0)
        safe_set(opts, "recompute_normals", False)
        safe_set(opts, "recompute_tangents", False)
        safe_set(opts, "use_mikk_t_space", False)
        safe_set(opts, "use_full_precision_u_vs", True)
        safe_set(opts, "generate_lightmap_u_vs", False)
        for extra in ("explicit_tangents", "use_high_precision_tangent_basis"):
            if hasattr(opts, extra):
                safe_set(opts, extra, True)
        sm_sub.set_lod_build_settings(mesh, 0, opts)
    except Exception as e:
        u.log_warning(f"SAO_R8_VINE_IMPORT build_settings note on {mesh.get_name()}: {e}")

    # 强制关闭 UE 5.9 默认 Nanite 破坏性抽稀，确保 100% 无损保留全部 3D 实体叶瓣、花瓣与圆管茎！
    try:
        ns = mesh.get_editor_property("nanite_settings")
        if ns is not None:
            safe_set(ns, "enabled", False)
            safe_set(ns, "fallback_percent_triangles", 1.0)
            for nm in ("explicit_tangents", "preserve_area"):
                if hasattr(ns, nm):
                    safe_set(ns, nm, True if (nm == "explicit_tangents" or is_leaf) else False)
            safe_set(mesh, "nanite_settings", ns)
    except Exception as e:
        u.log_warning(f"SAO_R8_VINE_IMPORT nanite_settings note: {e}")

    # 显式重建 LOD0 以使 nanite_settings.enabled=False 立即反映到 get_num_triangles(0)
    try:
        sm_sub = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
        opts = sm_sub.get_lod_build_settings(mesh, 0)
        safe_set(opts, "recompute_normals", False)
        safe_set(opts, "recompute_tangents", False)
        sm_sub.set_lod_build_settings(mesh, 0, opts)
    except Exception:
        pass

    try:
        mesh.modify()
    except Exception:
        pass


def import_one(asset_name, file_name, mat_path, is_leaf):
    src_file = SRC_DIR / file_name
    if not src_file.exists():
        u.log_error(f"SAO_R8_VINE_IMPORT missing source: {src_file}")
        return None

    exp_verts, exp_tris, gltf_min, gltf_max = read_gltf_expected_counts(src_file)

    task = u.AssetImportTask()
    task.filename = str(src_file)
    task.destination_path = DEST_PATH
    task.destination_name = asset_name
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    task.save = True

    try:
        if hasattr(u, "InterchangeGenericAssetsPipeline"):
            pipe = u.InterchangeGenericAssetsPipeline()
            if hasattr(pipe, "mesh_pipeline"):
                mp = pipe.mesh_pipeline
                for k, v in (
                    ("import_static_meshes", True),
                    ("import_skeletal_meshes", False),
                    ("import_vertex_colors", True),
                    ("recompute_normals", False),
                    ("recompute_tangents", False),
                    ("use_mikk_t_space", False),
                    ("use_full_precision_u_vs", True),
                ):
                    if hasattr(mp, k):
                        safe_set(mp, k, v)
                if hasattr(mp, "vertex_color_import_option") and hasattr(u, "InterchangeVertexColorImportOption"):
                    safe_set(mp, "vertex_color_import_option", u.InterchangeVertexColorImportOption.IVCIO_REPLACE)
                elif hasattr(mp, "vertex_color_import_option") and hasattr(u, "VertexColorImportOption"):
                    safe_set(mp, "vertex_color_import_option", u.VertexColorImportOption.REPLACE)
            task.options = pipe
    except Exception as e:
        u.log_warning(f"SAO_R8_VINE_IMPORT Interchange options note: {e}")

    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    obj_path = f"{DEST_PATH}/{asset_name}"
    sub_obj_path = f"{DEST_PATH}/{asset_name}/StaticMeshes/{asset_name}"
    mesh = u.EditorAssetLibrary.load_asset(obj_path)
    if mesh is None and u.EditorAssetLibrary.does_asset_exist(sub_obj_path):
        if u.EditorAssetLibrary.does_asset_exist(obj_path):
            u.EditorAssetLibrary.delete_asset(obj_path)
        u.EditorAssetLibrary.rename_asset(sub_obj_path, obj_path)
        mesh = u.EditorAssetLibrary.load_asset(obj_path)
        u.log(f"SAO_R8_VINE_IMPORT flattened {sub_obj_path} -> {obj_path}")
    if mesh is None and len(task.imported_object_paths) > 0:
        for p in task.imported_object_paths:
            cand = u.EditorAssetLibrary.load_asset(p)
            if isinstance(cand, u.StaticMesh):
                mesh = cand
                u.log_warning(f"SAO_R8_VINE_IMPORT relocated {p} -> {cand.get_path_name()}")
                break

    if not isinstance(mesh, u.StaticMesh):
        u.log_error(f"SAO_R8_VINE_IMPORT failed for {asset_name} (imported={task.imported_object_paths})")
        return None

    configure_static_mesh(mesh, is_leaf)

    mat_bound = False
    if u.EditorAssetLibrary.does_asset_exist(mat_path):
        mat = u.EditorAssetLibrary.load_asset(mat_path)
        if mat is not None:
            mesh.set_material(0, mat)
            mat_bound = True
            u.log(f"SAO_R8_VINE_IMPORT bound {mat_path} -> {mesh.get_name()}")
    else:
        u.log_warning(f"SAO_R8_VINE_IMPORT material missing: {mat_path}")

    u.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)

    n_verts = int(mesh.get_num_vertices(0))
    n_tris = int(mesh.get_num_triangles(0))
    lossless = (n_tris == exp_tris) and (n_verts >= exp_verts)
    bounds = mesh.get_bounds()
    ext = bounds.box_extent
    orig = bounds.origin
    recomp_n, recomp_t, exp_t, ns_enabled = None, None, None, None
    try:
        sm_sub = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
        opts = sm_sub.get_lod_build_settings(mesh, 0)
        recomp_n = opts.get_editor_property("recompute_normals")
        recomp_t = opts.get_editor_property("recompute_tangents")
        ns = mesh.get_editor_property("nanite_settings")
        if hasattr(ns, "enabled"):
            ns_enabled = ns.get_editor_property("enabled")
        if hasattr(ns, "explicit_tangents"):
            exp_t = ns.get_editor_property("explicit_tangents")
    except Exception:
        pass

    u.log(
        f"SAO_R8_VINE_IMPORT_OK name={mesh.get_name()} path={mesh.get_path_name()} "
        f"verts={n_verts}(src={exp_verts}) tris={n_tris}(src={exp_tris}) lossless={lossless} "
        f"naniteEnabled={ns_enabled} materialBound={mat_bound} "
        f"originCm=({orig.x:.1f},{orig.y:.1f},{orig.z:.1f}) "
        f"sizeCm=({ext.x*2:.1f},{ext.y*2:.1f},{ext.z*2:.1f})"
    )
    return {
        "name": mesh.get_name(),
        "path": mesh.get_path_name(),
        "verts": n_verts,
        "sourceVerts": exp_verts,
        "tris": n_tris,
        "sourceTris": exp_tris,
        "lossless": bool(lossless),
        "naniteEnabled": ns_enabled,
        "originCm": [round(float(orig.x), 2), round(float(orig.y), 2), round(float(orig.z), 2)],
        "minCm": [round(float(orig.x - ext.x), 2), round(float(orig.y - ext.y), 2), round(float(orig.z - ext.z), 2)],
        "maxCm": [round(float(orig.x + ext.x), 2), round(float(orig.y + ext.y), 2), round(float(orig.z + ext.z), 2)],
        "sizeX_cm": round(float(ext.x * 2.0), 2),
        "sizeY_cm": round(float(ext.y * 2.0), 2),
        "sizeZ_cm": round(float(ext.z * 2.0), 2),
        "gltfMinM": gltf_min,
        "gltfMaxM": gltf_max,
        "recomputeNormals": recomp_n,
        "recomputeTangents": recomp_t,
        "naniteExplicitTangents": exp_t,
        "materialPath": mat_path,
        "materialBound": bool(mat_bound),
    }


def main():
    if not u.EditorAssetLibrary.does_directory_exist(DEST_PATH):
        u.EditorAssetLibrary.make_directory(DEST_PATH)
    results = {}
    all_ok = True
    for name, fname, mat_path, is_leaf in ASSETS:
        r = import_one(name, fname, mat_path, is_leaf)
        if r is not None:
            results[name] = r
            if (not r["lossless"]) or (r["naniteEnabled"] is not False) or (not r["materialBound"]):
                all_ok = False
        else:
            all_ok = False
    report_path = SRC_DIR / "ue_import_report.json"
    report_path.write_text(json.dumps(results, indent=2, ensure_ascii=False), encoding="utf-8")
    u.log(f"SAO_R8_VINE_IMPORT_DONE count={len(results)}/{len(ASSETS)} allOk={all_ok} report={report_path}")
    if not all_ok:
        raise RuntimeError(f"SAO_R8_VINE_IMPORT validation failed! Check {report_path}")


if __name__ == "__main__":
    main()
