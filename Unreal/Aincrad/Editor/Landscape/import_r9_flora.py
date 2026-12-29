"""将 R9 全新 6 套高精全不透明 3D 实体地被资产无损导入 UE 5.9 -> `/Game/Runtime/FloraR9/`。

资产清单（完全替代旧版低模三角草、五边形纸花与低模方块溪石）：
- SM_R9_GrassClump  -> MI_R9_GrassClump
- SM_R9_Wildflower  -> MI_R9_Wildflower
- SM_R9_ReedClump   -> MI_R9_ReedClump
- SM_R9_WaterLily   -> MI_R9_WaterLily
- SM_R9_GlowFlora   -> MI_R9_GlowFlora
- SM_R9_MossRock    -> MI_R9_MossRock

严守 R8/R9 无损 HISM 规范：
1) 走 glTF 2.0 Interchange 无损保留 POSITION / NORMAL / TANGENT / TEXCOORD_0 / COLOR_0(RGBA_U8, A==255)；
2) 关闭 `nanite_settings.enabled = False` + `fallback_percent_triangles = 1.0`，100% 保留源三角数防破坏性抽稀；
3) 关闭 `recompute_normals` / `recompute_tangents`，保护自定义柔化草丛法线与雕塑岩石法线；
4) 产出 `Art/People/Flora_R9/ue_import_report.json`（含精确 `boundsHeightM` 与 `recommendedScaleDivisorM`），
   供 `@r9-world-lighting` 在 `Dressing.inl` 无缝接入共享 HISM！
"""
import json
import pathlib
import runpy
runpy.run_path(str(pathlib.Path(__file__).resolve().parents[1]/'derived_assets.py'))['editor_inputs']('flora')
import unreal as u

SRC_DIR = pathlib.Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "Art/People/Flora_R9"
DEST_PATH = "/Game/Runtime/FloraR9"
KEYS = ["GrassClump", "Wildflower", "ReedClump", "WaterLily", "GlowFlora", "MossRock"]


def safe_set(obj, prop_name, value):
    try:
        obj.set_editor_property(prop_name, value)
        return True
    except Exception as e:
        u.log_warning(f"SAO_R9_IMPORT skip prop {prop_name}: {e}")
        return False


def configure_mesh_build(mesh, is_organic: bool):
    """强制保留自定义法线与显式切线，并关闭 Nanite 抽稀确保 100% 无损 HISM。"""
    try:
        sm_sub = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
        if sm_sub is not None:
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
        u.log_warning(f"SAO_R9_IMPORT build_settings note on {mesh.get_name()}: {e}")

    try:
        ns = mesh.get_editor_property("nanite_settings")
        if ns is not None:
            safe_set(ns, "enabled", False)
            if hasattr(ns, "fallback_percent_triangles"):
                safe_set(ns, "fallback_percent_triangles", 1.0)
            for nm in ("explicit_tangents", "preserve_area"):
                if hasattr(ns, nm):
                    safe_set(ns, nm, True if (nm == "explicit_tangents" or is_organic) else False)
            safe_set(mesh, "nanite_settings", ns)
    except Exception as e:
        u.log_warning(f"SAO_R9_IMPORT nanite_settings note: {e}")

    try:
        mesh.modify()
    except Exception:
        pass


def import_one(key: str, info: dict):
    asset_name = info["assetName"]
    mat_path = info["materialPath"]
    expected_tris = int(info["tris"])
    is_organic = (key != "MossRock")
    src_file = SRC_DIR / f"{asset_name}.gltf"
    if not src_file.exists():
        u.log_error(f"SAO_R9_IMPORT missing source: {src_file}")
        return None

    obj_path = f"{DEST_PATH}/{asset_name}"
    # 每次重导确保最新几何与顶点色生效（单资产仅 300~720 三角，导入耗时 < 0.2s）
    if u.EditorAssetLibrary.does_asset_exist(obj_path):
        u.EditorAssetLibrary.delete_asset(obj_path)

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
                    ("build_nanite", False),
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
        u.log_warning(f"SAO_R9_IMPORT Interchange options note: {e}")

    asset_tools = u.AssetToolsHelpers.get_asset_tools()
    asset_tools.import_asset_tasks([task])

    sub_obj_path = f"{DEST_PATH}/{asset_name}/StaticMeshes/{asset_name}"
    # 先用 does_asset_exist 避免对尚在子目录的资产直接 load_asset 触发无害的 AssetRegistry Error 日志
    mesh = u.EditorAssetLibrary.load_asset(obj_path) if u.EditorAssetLibrary.does_asset_exist(obj_path) else None
    if mesh is None and u.EditorAssetLibrary.does_asset_exist(sub_obj_path):
        if u.EditorAssetLibrary.does_asset_exist(obj_path):
            u.EditorAssetLibrary.delete_asset(obj_path)
        u.EditorAssetLibrary.rename_asset(sub_obj_path, obj_path)
        mesh = u.EditorAssetLibrary.load_asset(obj_path)
        u.log(f"SAO_R9_IMPORT flattened {sub_obj_path} -> {obj_path}")
    if mesh is None and len(task.imported_object_paths) > 0:
        for p in task.imported_object_paths:
            cand = u.EditorAssetLibrary.load_asset(p)
            if isinstance(cand, u.StaticMesh):
                mesh = cand
                break

    if not isinstance(mesh, u.StaticMesh):
        u.log_error(f"SAO_R9_IMPORT failed to load StaticMesh for {asset_name}")
        return None

    configure_mesh_build(mesh, is_organic)

    mat_bound = False
    if u.EditorAssetLibrary.does_asset_exist(mat_path):
        mat = u.EditorAssetLibrary.load_asset(mat_path)
        if mat is not None:
            mesh.set_material(0, mat)
            mat_bound = True
            u.log(f"SAO_R9_IMPORT bound material {mat_path} -> {mesh.get_name()}")
    else:
        u.log_error(f"SAO_R9_IMPORT material missing: {mat_path}")

    u.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)

    n_verts = int(mesh.get_num_vertices(0))
    n_tris = int(mesh.get_num_triangles(0))
    bounds = mesh.get_bounds()
    ext = bounds.box_extent
    orig = bounds.origin
    min_z_cm = float(orig.z - ext.z)
    max_z_cm = float(orig.z + ext.z)
    bounds_h_m = round((max_z_cm - min_z_cm) / 100.0, 4)

    nanite_on = None
    exp_t = None
    try:
        ns = mesh.get_editor_property("nanite_settings")
        if ns is not None and hasattr(ns, "enabled"):
            nanite_on = ns.get_editor_property("enabled")
        if ns is not None and hasattr(ns, "explicit_tangents"):
            exp_t = ns.get_editor_property("explicit_tangents")
    except Exception:
        pass

    lossless_ok = (n_tris == expected_tris) and (nanite_on is False) and mat_bound
    u.log(
        f"SAO_R9_IMPORT_OK name={mesh.get_name()} path={mesh.get_path_name()} "
        f"verts={n_verts} tris={n_tris}/{expected_tris} lossless={lossless_ok} "
        f"naniteEnabled={nanite_on} boundsHeightM={bounds_h_m:.4f} "
        f"minZ_cm={min_z_cm:.2f} maxZ_cm={max_z_cm:.2f} sizeXY_cm=({ext.x*2:.1f},{ext.y*2:.1f}) "
        f"materialBound={mat_bound}"
    )
    if not lossless_ok:
        u.log_error(f"SAO_R9_IMPORT_FAIL {asset_name}: tris={n_tris}/{expected_tris} nanite={nanite_on} mat={mat_bound}")

    return {
        "key": key,
        "species": info["species"],
        "name": mesh.get_name(),
        "path": mesh.get_path_name(),
        "materialPath": f"{mat_path}.{pathlib.Path(mat_path).name}",
        "verts": n_verts,
        "tris": n_tris,
        "expectedTris": expected_tris,
        "lossless": bool(lossless_ok),
        "naniteEnabled": nanite_on,
        "naniteExplicitTangents": exp_t,
        "materialBound": bool(mat_bound),
        "boundsHeightM": bounds_h_m,
        "recommendedScaleDivisorM": round(float(info["recommendedScaleDivisorM"]), 4),
        "minZ_cm": round(min_z_cm, 2),
        "maxZ_cm": round(max_z_cm, 2),
        "sizeX_cm": round(float(ext.x * 2.0), 2),
        "sizeY_cm": round(float(ext.y * 2.0), 2),
    }


def main():
    if not u.EditorAssetLibrary.does_directory_exist(DEST_PATH):
        u.EditorAssetLibrary.make_directory(DEST_PATH)

    meta_path = SRC_DIR / "R9_Flora_meta.json"
    meta = json.loads(meta_path.read_text(encoding="utf-8"))
    flora = meta["flora"]

    results = {}
    bounds_heights = {}
    rec_divisors = {}
    for key in KEYS:
        r = import_one(key, flora[key])
        if r is not None:
            results[r["name"]] = r
            bounds_heights[r["name"]] = r["boundsHeightM"]
            rec_divisors[r["name"]] = r["recommendedScaleDivisorM"]

    payload = {
        "destPath": DEST_PATH,
        "meshes": results,
        "boundsHeightM": bounds_heights,
        "recommendedScaleDivisorM": rec_divisors,
    }
    report_path = SRC_DIR / "ue_import_report.json"
    report_path.write_text(json.dumps(payload, indent=2, ensure_ascii=False), encoding="utf-8")
    u.log(f"SAO_R9_IMPORT_DONE count={len(results)}/{len(KEYS)} heights={bounds_heights} report={report_path}")


if __name__ == "__main__":
    main()
