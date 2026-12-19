# Renders the exported FBX files to PNG, 3/4 view, auto-framed, plus contact sheets.
#   blender --background --python render_previews.py -- <fbxdir> <pngdir> [name-substring ...]
import bpy, sys, os, math, glob
import numpy as np
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
src, dst, only = os.path.abspath(args[0]), os.path.abspath(args[1]), args[2:]
os.makedirs(dst, exist_ok=True)
RES = (560, 420)

# camera direction (from model towards camera), in model space (before the export Y mirror)
VIEWS = [
    ("SM_GPU", (-0.55, -1.0, 1.25)),
    ("SM_MB_MINING", (-0.3, -1.0, 1.5)),
    ("SM_MB", (-0.55, -1.0, 1.35)),
    ("SM_CPU", (-0.5, -1.0, 1.3)),
    ("SM_COOL_STOCK", (-0.5, -1.0, 1.1)),
    ("SM_COOL_AIO", (-1.0, -1.0, 1.1)),
    ("SM_COOL", (1.0, -1.25, 0.75)),
    ("SM_RAD", (-0.5, -1.0, 1.2)),
    ("SM_RAM", (-0.35, -0.55, 1.2)),
    ("SM_NVME", (-0.35, -0.8, 1.2)),
    ("SM_SATA", (1.0, -1.0, 1.2)),
    ("SM_HDD", (1.0, -1.0, 1.2)),
    ("SM_PSU_SRV", (-1.0, -1.15, 1.05)),
    ("SM_SSD", (1.0, -1.0, 1.2)),
    ("SM_PSU", (-1.0, 1.15, 1.05)),
    ("SM_CASE_PANEL", (1.0, 1.35, 0.65)),
    ("SM_CASE", (1.15, 1.25, 0.6)),
    ("SM_FRAME", (-0.8, -1.2, 0.9)),
]

def view_for(n):
    for k, v in VIEWS:
        if n.startswith(k): return Vector(v).normalized()
    return Vector((-1, -1, 1)).normalized()

def setup_materials(o):
    for mt in o.data.materials:
        p = mt.name.split(".")[0].split("_")
        if len(p) < 5: continue
        h = p[-4]; m = int(p[-3][1:]) / 100; r = int(p[-2][1:]) / 100; e = int(p[-1][1:]) / 10
        c = [(int(h[i:i + 2], 16) / 255) ** 2.2 for i in (0, 2, 4)]
        mt.use_nodes = True
        nt = mt.node_tree; nt.nodes.clear()
        b = nt.nodes.new("ShaderNodeBsdfPrincipled"); out = nt.nodes.new("ShaderNodeOutputMaterial")
        nt.links.new(b.outputs[0], out.inputs[0])
        b.inputs["Base Color"].default_value = (*c, 1)
        b.inputs["Metallic"].default_value = m * 0.75   # keep metals readable without a real environment
        b.inputs["Roughness"].default_value = max(r, 0.3)
        if e > 0:
            b.inputs["Emission"].default_value = (*c, 1)
            b.inputs["Emission Strength"].default_value = min(e, 1.2)

def render(path):
    name = os.path.splitext(os.path.basename(path))[0]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=path)
    o = [x for x in bpy.data.objects if x.type == 'MESH'][0]
    setup_materials(o)
    bpy.context.view_layer.update()
    pts = [o.matrix_world @ v.co for v in o.data.vertices]
    # undo the export Y mirror for display (mirror object; Cycles does not care about winding)
    for p in pts: p.y = -p.y
    from mathutils import Matrix
    o.matrix_world = Matrix.Scale(-1, 4, (0, 1, 0)) @ o.matrix_world
    lo = Vector([min(p[i] for p in pts) for i in range(3)])
    hi = Vector([max(p[i] for p in pts) for i in range(3)])
    print("BBOX", name, [round(x, 2) for x in lo], [round(x, 2) for x in hi], "size", [round(x, 2) for x in hi - lo])
    ctr = (lo + hi) / 2
    d = view_for(name)
    q = (-d).to_track_quat('-Z', 'Y')
    R = q.to_matrix(); right, up = R.col[0], R.col[1]
    cd = bpy.data.cameras.new("c"); cd.type = 'ORTHO'
    w = max(abs((p - ctr).dot(right)) for p in pts) * 2
    h = max(abs((p - ctr).dot(up)) for p in pts) * 2
    cd.ortho_scale = max(w, h * RES[0] / RES[1]) * 1.08
    rad = (hi - lo).length
    cd.clip_end = rad * 10
    cam = bpy.data.objects.new("c", cd); bpy.context.collection.objects.link(cam)
    cam.location = ctr + d * rad * 3; cam.rotation_euler = q.to_euler()
    sc = bpy.context.scene; sc.camera = cam
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 24; sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = RES
    sc.view_settings.view_transform = 'Standard'
    wd = bpy.data.worlds.new("w"); sc.world = wd; wd.use_nodes = True
    nt = wd.node_tree; bg = nt.nodes["Background"]
    lp = nt.nodes.new("ShaderNodeLightPath"); mix = nt.nodes.new("ShaderNodeMixRGB")
    mix.inputs[1].default_value = (0.55, 0.57, 0.6, 1)
    mix.inputs[2].default_value = (0.36, 0.39, 0.45, 1)
    nt.links.new(lp.outputs["Is Camera Ray"], mix.inputs[0]); nt.links.new(mix.outputs[0], bg.inputs[0])
    for rot, en in (((40, 0, -35), 3.2), ((60, 0, 140), 1.6), ((10, 0, 60), 1.0)):
        ld = bpy.data.lights.new("s", 'SUN'); ld.energy = en; ld.angle = 0.5
        l = bpy.data.objects.new("s", ld); bpy.context.collection.objects.link(l)
        l.rotation_euler = [math.radians(a) for a in rot]
    sc.render.filepath = os.path.join(dst, name + ".png")
    bpy.ops.render.render(write_still=True)

def sheet(files, out, cols=3):
    w, h = RES; rows = (len(files) + cols - 1) // cols
    canvas = np.ones((rows * h, cols * w, 4), dtype=np.float32)
    for i, f in enumerate(files):
        im = bpy.data.images.load(f)
        a = np.array(im.pixels[:], dtype=np.float32).reshape(h, w, 4)
        a[:2] = 1; a[-2:] = 1; a[:, :2] = 1; a[:, -2:] = 1
        r, c = divmod(i, cols)
        canvas[(rows - 1 - r) * h:(rows - r) * h, c * w:(c + 1) * w] = a
    img = bpy.data.images.new("sheet", cols * w, rows * h)
    img.pixels = canvas.ravel(); img.filepath_raw = out; img.file_format = 'PNG'; img.save()

files = sorted(glob.glob(os.path.join(src, "SM_*.fbx")))
if only: files = [f for f in files if any(s in os.path.basename(f) for s in only)]
for f in files: render(f)
pngs = [os.path.join(dst, os.path.splitext(os.path.basename(f))[0] + ".png") for f in files]
for i in range(0, len(pngs), 9):
    sheet(pngs[i:i + 9], os.path.join(dst, "_sheet_%d.png" % (i // 9)))
print("RENDER_DONE", len(files))
