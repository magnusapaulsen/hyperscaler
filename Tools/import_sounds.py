import unreal, os
root = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
src = os.path.join(root, "Art/audio")
tasks = []
for f in sorted(os.listdir(src)):
    if not f.endswith(".wav"): continue
    t = unreal.AssetImportTask()
    t.filename = os.path.join(src, f).replace("\\", "/")
    t.destination_path = "/Game/Audio"
    t.destination_name = f[:-4]
    t.replace_existing = True
    t.automated = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for name in ("drill", "paste", "fan"):
    a = unreal.load_asset("/Game/Audio/" + name)
    a.set_editor_property("looping", True)
    unreal.EditorAssetLibrary.save_loaded_asset(a)
unreal.log("SOUND_IMPORT_DONE %d" % len(tasks))
