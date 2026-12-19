# blender -b --python render_engineers.py -- <project dir> <out png> close|one|all [index]
import bpy, sys, os, math
from mathutils import Vector, Matrix
os.environ['ENG_LIB'] = '1'
args = sys.argv[sys.argv.index('--') + 1:]
sys.argv = sys.argv[:sys.argv.index('--') + 1] + [args[0]]
src = open(args[0] + '/Art/engineers/make_crew.py', encoding='utf-8').read()
g = {'__name__': 'lib'}; exec(compile(src, 'make_crew.py', 'exec'), g)
mode = args[2]; who = [int(args[3])] if len(args) > 3 else range(5)
poses = [('Idle', 10), ('Walk', 6), ('Carry', 12), ('Idle', 30), ('Walk', 18)]
tmp = []
for i in who:
    arm, o = g['make'](i)
    a, f = poses[i]
    arm.animation_data.action = bpy.data.actions[a + '_Armature']; bpy.context.scene.frame_set(f)
    dg = bpy.context.evaluated_depsgraph_get(); me = bpy.data.meshes.new_from_object(o.evaluated_get(dg)); me.name = 'P%d' % i
    for m in me.materials: m.name = 'p%d_' % i + m.name
    me.transform(o.matrix_world)
    n = bpy.data.objects.new('P%d' % i, me); p = os.environ['TEMP'] + '/eng_%d.blend' % i
    bpy.data.libraries.write(p, {n}); tmp.append((i, p))
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
for k, (i, p) in enumerate(tmp):
    with bpy.data.libraries.load(p) as (a, b): b.objects = a.objects
    for o in b.objects:
        bpy.context.collection.objects.link(o)
        if len(tmp) > 1: o.location = ((k - 2) * .80, abs(k - 2) * .12, 0); o.rotation_euler = (0, 0, -(k - 2) * .13)
def light(loc, at, size, power, col=(1, 1, 1)):
    l = bpy.data.lights.new('L', 'AREA'); l.size = size; l.energy = power; l.color = col
    o = bpy.data.objects.new('L', l); bpy.context.collection.objects.link(o); o.location = loc
    o.rotation_euler = (Vector(at) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
light((-2.2, -3.2, 3.4), (0, 0, 1.1), 2.2, 210); light((3.2, -2.0, 1.8), (0, 0, 1.1), 2.5, 70, (.8, .9, 1)); light((0, 2.8, 3), (0, 0, 1.3), 2.5, 190)
w = bpy.data.worlds.new('W'); sc.world = w; w.use_nodes = True
w.node_tree.nodes['Background'].inputs[0].default_value = (.80, .86, .92, 1); w.node_tree.nodes['Background'].inputs[1].default_value = .55
bpy.ops.mesh.primitive_plane_add(size=40); fl = bpy.context.active_object
m = bpy.data.materials.new('floor'); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']
b.inputs['Base Color'].default_value = (.55, .60, .66, 1); b.inputs['Roughness'].default_value = .35; fl.data.materials.append(m)
cam = bpy.data.objects.new('C', bpy.data.cameras.new('C')); bpy.context.collection.objects.link(cam); sc.camera = cam
if mode == 'close': cam.location = (.42, -1.45, 1.66); at = Vector((0, 0, 1.56)); cam.data.lens = 62; res = (1000, 1000)
elif mode == 'side': cam.location = (1.45, -.25, 1.70); at = Vector((0, 0, 1.62)); cam.data.lens = 62; res = (1000, 1000)
elif mode == 'one': cam.location = (1.0, -3.4, 1.45); at = Vector((0, 0, .95)); cam.data.lens = 52; res = (800, 1200)
else: cam.location = (0, -5.4, 1.50); at = Vector((0, 0, .97)); cam.data.lens = 43; res = (1800, 1000)
sc.render.resolution_x, sc.render.resolution_y = res
cam.rotation_euler = (at - cam.location).to_track_quat('-Z', 'Y').to_euler()
bpy.ops.preferences.addon_enable(module='cycles')
sc.render.engine = 'CYCLES'; sc.cycles.samples = 40; sc.cycles.use_denoising = True
try:
    pr = bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type = 'OPTIX'; pr.get_devices()
    for d in pr.devices: d.use = True
    sc.cycles.device = 'GPU'
except Exception as e: print('cpu', e)
sc.view_settings.view_transform = 'Filmic'; sc.view_settings.look = 'Medium High Contrast'
sc.render.filepath = args[1]; bpy.ops.render.render(write_still=True); print('RENDERED')
