import unreal
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Materials/M_Master"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
m = tools.create_asset("M_Master", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
col = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -600, 0)
col.set_editor_property("parameter_name", "Color")
col.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
met = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -600, 200)
met.set_editor_property("parameter_name", "Metallic"); met.set_editor_property("default_value", 0.0)
rou = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -600, 320)
rou.set_editor_property("parameter_name", "Roughness"); rou.set_editor_property("default_value", 0.6)
emi = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -600, 440)
emi.set_editor_property("parameter_name", "Emissive"); emi.set_editor_property("default_value", 0.0)
mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 440)
mel.connect_material_expressions(col, "", mul, "A")
mel.connect_material_expressions(emi, "", mul, "B")
mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)
mel.connect_material_property(rou, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
m.set_editor_property("used_with_instanced_static_meshes", True)
mel.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(path)
mp = "/Game/Maps/Garage"
if not unreal.EditorAssetLibrary.does_asset_exist(mp):
    unreal.EditorLevelLibrary.new_level(mp)
    unreal.EditorLevelLibrary.save_current_level()
unreal.log("ASSETS_DONE")
