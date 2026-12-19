"""Imports Art/textures/pictures/T[CN]_*.png and builds M_Picture, which shows them through a mesh's UVs. Used for mesh slots called tx<Name>."""
import unreal, os
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
src = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "textures", "pictures")
tasks = []
for f in sorted(os.listdir(src)):
    if f[:3] in ("TC_", "TN_") and f.endswith(".png"):
        t = unreal.AssetImportTask()
        t.filename = os.path.join(src, f); t.destination_path = "/Game/Textures"
        t.automated = True; t.replace_existing = True; t.save = True
        tasks.append(t)
tools.import_asset_tasks(tasks)
for t in tasks:
    n = os.path.splitext(os.path.basename(t.filename))[0]
    tex = unreal.load_asset("/Game/Textures/" + n)
    nrm = n.startswith("TN_")
    tex.set_editor_property("srgb", not nrm)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if nrm else unreal.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if nrm else unreal.TextureGroup.TEXTUREGROUP_WORLD)
    tex.set_editor_property("never_stream", True)
    if n == "TC_Sky": tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    eal.save_asset("/Game/Textures/" + n)
path = "/Game/Materials/M_Picture"
m = unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset("M_Picture", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(m)
def node(cls, x, y): return mel.create_material_expression(m, cls, x, y)
def param(name, v, y):
    n = node(unreal.MaterialExpressionScalarParameter, -900, y)
    n.set_editor_property("parameter_name", name); n.set_editor_property("default_value", v); return n
def mul(a, ao, b, bo, y):
    n = node(unreal.MaterialExpressionMultiply, -250, y)
    assert mel.connect_material_expressions(a, ao, n, "A") and mel.connect_material_expressions(b, bo, n, "B"); return n
tint = node(unreal.MaterialExpressionVectorParameter, -900, -400)
tint.set_editor_property("parameter_name", "Color"); tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
tex = node(unreal.MaterialExpressionTextureSampleParameter2D, -900, -200)
tex.set_editor_property("parameter_name", "Tex"); tex.set_editor_property("texture", unreal.load_asset("/Game/Textures/TC_Wood"))
nrm = node(unreal.MaterialExpressionTextureSampleParameter2D, -900, 500)
nrm.set_editor_property("parameter_name", "Nrm"); nrm.set_editor_property("texture", unreal.load_asset("/Game/Textures/TN_Wood"))
nrm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
rough, glow, lit, bump = param("Roughness", 0.6, 100), param("Glow", 0, 200), param("Lit", 1, 300), param("Bump", 1, 800)
c = mul(tex, "RGB", tint, "", -300)
flat = node(unreal.MaterialExpressionConstant3Vector, -600, 700); flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
lerp = node(unreal.MaterialExpressionLinearInterpolate, -250, 600)
assert mel.connect_material_expressions(flat, "", lerp, "A") and mel.connect_material_expressions(nrm, "RGB", lerp, "B") and mel.connect_material_expressions(bump, "", lerp, "Alpha")
mp = unreal.MaterialProperty
mel.connect_material_property(mul(c, "", lit, "", -100), "", mp.MP_BASE_COLOR)
mel.connect_material_property(mul(c, "", glow, "", 50), "", mp.MP_EMISSIVE_COLOR)
mel.connect_material_property(rough, "", mp.MP_ROUGHNESS)
mel.connect_material_property(lerp, "", mp.MP_NORMAL)
m.set_editor_property("used_with_instanced_static_meshes", True)
mel.recompile_material(m)
eal.save_asset(path)
unreal.log("PICTURES_DONE")
