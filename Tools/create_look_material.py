"""Imports Art/textures/T_*.png and rebuilds M_Master with object-space triplanar textures (switchable through MPC_Look.Textured)."""
import unreal, os
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
src = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "textures")
tasks = []
for f in os.listdir(src):
    if f.startswith("T_") and f.endswith(".png"):
        t = unreal.AssetImportTask()
        t.filename = os.path.join(src, f); t.destination_path = "/Game/Textures"
        t.automated = True; t.replace_existing = True; t.save = True
        tasks.append(t)
tools.import_asset_tasks(tasks)
for t in tasks:
    p = "/Game/Textures/" + os.path.splitext(os.path.basename(t.filename))[0]
    tex = unreal.load_asset(p)
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    eal.save_asset(p)

mpc_path = "/Game/Materials/MPC_Look"
if eal.does_asset_exist(mpc_path):
    mpc = unreal.load_asset(mpc_path)
else:
    mpc = tools.create_asset("MPC_Look", "/Game/Materials", unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
sp = unreal.CollectionScalarParameter()
sp.set_editor_property("parameter_name", "Textured"); sp.set_editor_property("default_value", 1.0)
mpc.set_editor_property("scalar_parameters", [sp])
eal.save_asset(mpc_path)

path = "/Game/Materials/M_Master"
m = unreal.load_asset(path)
mel.delete_all_material_expressions(m)
def node(cls, x, y): return mel.create_material_expression(m, cls, x, y)
def scalar(name, v, y):
    n = node(unreal.MaterialExpressionScalarParameter, -900, y)
    n.set_editor_property("parameter_name", name); n.set_editor_property("default_value", v); return n
col = node(unreal.MaterialExpressionVectorParameter, -900, -300)
col.set_editor_property("parameter_name", "Color"); col.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
P = {}
for i, (k, v) in enumerate([("Metallic", 0), ("Roughness", .6), ("Emissive", 0), ("MetalT", 0), ("RoughT", .8), ("TexScale", 100), ("TexAmt", 0), ("RoughAmt", 0), ("Wear", 0)]):
    P[k] = scalar(k, v, -150 + i * 90)
tex = node(unreal.MaterialExpressionTextureObjectParameter, -900, 750)
tex.set_editor_property("parameter_name", "Tex")
tex.set_editor_property("texture", unreal.load_asset("/Game/Textures/T_Plastic"))
tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
wp = node(unreal.MaterialExpressionWorldPosition, -1400, 900)
lp = node(unreal.MaterialExpressionTransformPosition, -1150, 900)
lp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
lp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
mel.connect_material_expressions(wp, "", lp, "")
vn = node(unreal.MaterialExpressionVertexNormalWS, -1400, 1050)
ln = node(unreal.MaterialExpressionTransform, -1150, 1050)
ln.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD)
ln.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
mel.connect_material_expressions(vn, "", ln, "")
mp = node(unreal.MaterialExpressionCollectionParameter, -900, 1150)
mp.set_editor_property("collection", mpc); mp.set_editor_property("parameter_name", "Textured")
def custom(code, inputs, out, x, y):
    n = node(unreal.MaterialExpressionCustom, x, y)
    arr = []
    for name, _ in inputs:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", name); arr.append(ci)
    n.set_editor_property("inputs", arr)
    n.set_editor_property("code", code); n.set_editor_property("output_type", out)
    for name, s in inputs:
        assert mel.connect_material_expressions(s, "", n, name), name
    return n
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1; F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
smp = custom("""float3 p = LP / max(Scale, 1);
float3 w = pow(abs(LN), 6); w /= (w.x + w.y + w.z + 1e-5);
float3 q = p * 0.23 + 0.37;
float2 d = Texture2DSample(Tex, TexSampler, p.yz).rg * w.x + Texture2DSample(Tex, TexSampler, p.xz).rg * w.y + Texture2DSample(Tex, TexSampler, p.xy).rg * w.z;
float b = Texture2DSample(Tex, TexSampler, q.yz).b * w.x + Texture2DSample(Tex, TexSampler, q.xz).b * w.y + Texture2DSample(Tex, TexSampler, q.xy).b * w.z;
return float3(d, b);""", [("LP", lp), ("LN", ln), ("Scale", P["TexScale"]), ("Tex", tex)], F3, -450, 800)
base = custom("""float k = (1 + (S.r - 0.5) * 2 * Amt) * (1 + (S.b - 0.5) * 2 * Wear);
return C * lerp(1, max(k, 0.2), On);""", [("C", col), ("S", smp), ("Amt", P["TexAmt"]), ("Wear", P["Wear"]), ("On", mp)], F3, -100, -300)
rough = custom("return lerp(R0, saturate(R1 + (S.g - 0.5) * RA), On);", [("R0", P["Roughness"]), ("R1", P["RoughT"]), ("S", smp), ("RA", P["RoughAmt"]), ("On", mp)], F1, -100, 0)
metal = custom("return lerp(M0, M1, On);", [("M0", P["Metallic"]), ("M1", P["MetalT"]), ("On", mp)], F1, -100, 200)
mul = node(unreal.MaterialExpressionMultiply, -100, 400)
mel.connect_material_expressions(col, "", mul, "A"); mel.connect_material_expressions(P["Emissive"], "", mul, "B")
mp_ = unreal.MaterialProperty
mel.connect_material_property(base, "", mp_.MP_BASE_COLOR)
mel.connect_material_property(rough, "", mp_.MP_ROUGHNESS)
mel.connect_material_property(metal, "", mp_.MP_METALLIC)
mel.connect_material_property(mul, "", mp_.MP_EMISSIVE_COLOR)
m.set_editor_property("used_with_instanced_static_meshes", True)
mel.recompile_material(m)
eal.save_asset(path)
unreal.log("LOOK_DONE")
