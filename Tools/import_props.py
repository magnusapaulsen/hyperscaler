import unreal, os
src = "C:/Users/Magnus/Desktop/datacenter-tycoon/Art/out_props"
tasks = []
for f in sorted(os.listdir(src)):
    if not f.endswith(".fbx") or f == "SM_P_PowerStripShop.fbx": continue
    if os.environ.get("ONLY") and f[5:-4] not in os.environ["ONLY"].split(","): continue
    t = unreal.AssetImportTask()
    t.filename = src + "/" + f
    t.destination_path = "/Game/Props"
    t.destination_name = f[:-4]
    t.replace_existing = True
    t.automated = True
    t.save = True
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_materials = False
    ui.import_textures = False
    ui.import_as_skeletal = False
    ui.static_mesh_import_data.combine_meshes = True
    ui.static_mesh_import_data.generate_lightmap_u_vs = False
    ui.static_mesh_import_data.auto_generate_collision = False
    ui.static_mesh_import_data.build_nanite = False
    t.options = ui
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    for p in t.imported_object_paths:
        a = unreal.load_asset(p)
        unreal.log("IMPORTED %s ext=%s slots=%s" % (p, a.get_bounds().box_extent, [str(s.material_slot_name) for s in a.static_materials]))
unreal.log("IMPORT_DONE")
