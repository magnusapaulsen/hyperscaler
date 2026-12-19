# Brings Art/engineers/crew0-4.glb in as /Game/Characters/Crew/crew<i>/... (the old technicians stay in /Game/Characters/Tech)
# Colours of materials that already exist are kept on import: move Content/Characters/Crew away first when a colour changed.
import unreal
ts = []
for i in range(5):
    t = unreal.AssetImportTask()
    t.filename = "C:/Users/Magnus/Desktop/datacenter-tycoon/Art/engineers/crew%d.glb" % i
    t.destination_path = "/Game/Characters/Crew"
    t.replace_existing = True; t.automated = True; t.save = True
    ts.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(ts)
unreal.EditorAssetLibrary.save_directory("/Game/Characters/Crew", False, True)
for a in unreal.EditorAssetLibrary.list_assets("/Game/Characters/Crew", True): unreal.log("IMPORTED " + a)
unreal.log("IMPORT_DONE")
