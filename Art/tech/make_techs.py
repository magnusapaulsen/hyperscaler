# Dresses the Quaternius base character as a technician and exports it with a few animations.
# blender -b --python make_tech.py -- <character gltf> <animations glb> <out glb> <preview png>
import bpy, bmesh, sys, math
from mathutils import Vector
pack, anims, idx, outdir = sys.argv[sys.argv.index('--') + 1:]
idx = int(idx)
F, M = 'Female', 'Male'
V = [  # body, skin, hair files, hair colour, cap colour or None
    (F, (0.66, 0.45, 0.33), ['Hair_Buns'], (0.05, 0.04, 0.04), None),
    (M, (0.43, 0.27, 0.19), ['Hair_Buzzed'], (0.03, 0.03, 0.03), (0.12, 0.27, 0.62)),
    (F, (0.90, 0.69, 0.58), ['Hair_Long'], (0.48, 0.17, 0.06), None),
    (M, (0.87, 0.64, 0.51), ['Hair_SimpleParted', 'Hair_Beard'], (0.27, 0.15, 0.07), None),
    (M, (0.74, 0.52, 0.38), ['Hair_Buzzed'], (0.09, 0.06, 0.04), (0.68, 0.09, 0.07)),
][idx]
SEX, SKINC, HAIRS, HAIRC, CAPC = V
char = pack + '/Base Characters/Godot - UE/Superhero_' + SEX + '_FullBody.gltf'
out = outdir + '/tech%d.glb' % idx
preview = outdir + '/tech%d.png' % idx
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=char)
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
ms = [o for o in bpy.data.objects if o.type == 'MESH']
print('MESHES', [o.name for o in ms])
body = max(ms, key=lambda o: len(o.data.vertices))
eyes = next(o for o in ms if 'eyes' in o.name.lower() and 'brow' not in o.name.lower())
brows = next(o for o in ms if 'brow' in o.name.lower())
for o in ms:
    if o not in (body, eyes, brows): bpy.data.objects.remove(o)
hairs = []
for h in HAIRS:
    before_h = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=pack + '/Hairstyles/Rigged to Head Bone/glTF (Godot -Unreal)/' + h + '.gltf')
    new = set(bpy.data.objects) - before_h
    for o in [o for o in new if o.type == 'MESH' and any(mo.type == 'ARMATURE' for mo in o.modifiers)]:
        mw = o.matrix_world.copy(); o.parent = None; o.matrix_world = mw
        o.modifiers.clear(); new.discard(o); hairs.append(o)
    for o in new: bpy.data.objects.remove(o)
H = max((body.matrix_world @ v.co).z for v in body.data.vertices) / 1.82

def mat(name, rgb, rough=0.75):
    m = bpy.data.materials.new('M_Tech_' + name)
    m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    lin = [c ** 2.2 for c in rgb]
    b.inputs['Base Color'].default_value = (*lin, 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Specular'].default_value = 0.2
    m.diffuse_color = (*lin, 1)
    return m
mats = [mat('skin', SKINC, 0.6), mat('shirt', (0.30, 0.34, 0.40)), mat('denim', (0.17, 0.25, 0.42), 0.85),
        mat('boot', (0.42, 0.28, 0.16)), mat('belt', (0.07, 0.07, 0.08)), mat('vest', (0.97, 0.47, 0.06), 0.65),
        mat('hivis', (0.90, 0.98, 0.25), 0.35), mat('cap', CAPC or (0.12, 0.27, 0.62))]
SKIN, SHIRT, DENIM, BOOT, BELT, VEST, STRIPE, CAP = range(8)
dark = mat('eyes', (0.06, 0.04, 0.03), 0.3)
brow = mat('brow', (0.16, 0.10, 0.06), 0.9)
hairmat = mat('hair', HAIRC, 0.8)
for o, m in [(eyes, dark), (brows, brow)] + [(h, hairmat) for h in hairs]:
    o.data.materials.clear(); o.data.materials.append(m)

me = body.data
me.materials.clear()
for m in mats: me.materials.append(m)
W = body.matrix_world
bm = bmesh.new(); bm.from_mesh(me)
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0001)
inv = W.inverted()
def cut(z):
    g = list(bm.verts) + list(bm.edges) + list(bm.faces)
    bmesh.ops.bisect_plane(bm, geom=g, plane_co=inv @ Vector((0, 0, z)), plane_no=(inv.to_3x3() @ Vector((0, 0, 1))).normalized())
BELT0, BELT1, BOOTZ = 0.985 * H, 1.025 * H, 0.15
S1, S2, SW = 1.135 * H, 1.245 * H, 0.018
for z in (BOOTZ, BELT0, BELT1, S1 - SW, S1 + SW, S2 - SW, S2 + SW, 1.45 * H): cut(z)
for side in ('l', 'r'):
    a0 = arm.matrix_world @ arm.data.bones['upperarm_' + side].head_local
    a1 = arm.matrix_world @ arm.data.bones['lowerarm_' + side].head_local
    sgn = 1 if a0.x > 0 else -1
    fs = [f for f in bm.faces if (W @ f.calc_center_median()).x * sgn > 0.17 and (W @ f.calc_center_median()).z > 1.0]
    g = list({v for f in fs for v in f.verts}) + list({e for f in fs for e in f.edges}) + fs
    bmesh.ops.bisect_plane(bm, geom=g, plane_co=inv @ (a0.lerp(a1, 0.55)), plane_no=(inv.to_3x3() @ (a1 - a0)).normalized())
dl = bm.verts.layers.deform.verify()
names = [g.name for g in body.vertex_groups]
def bone_of(f):
    acc = {}
    for v in f.verts:
        for gi, w in v[dl].items(): acc[names[gi]] = acc.get(names[gi], 0) + w
    return max(acc, key=acc.get) if acc else 'spine_02'
bones = arm.data.bones
def along(p, name):
    b = bones[name]
    a, c = arm.matrix_world @ b.head_local, arm.matrix_world @ b.tail_local
    ua = bones[name.replace('upperarm', 'lowerarm')]
    c = arm.matrix_world @ ua.head_local
    return (p - a).dot(c - a) / (c - a).length_squared
bm.normal_update()
push = {}
for f in bm.faces:
    b = bone_of(f)
    p = W @ f.calc_center_median()
    z = p.z
    if b in ('Head', 'neck_01') or b.startswith(('hand', 'index', 'middle', 'pinky', 'ring', 'thumb', 'lowerarm')): k = SKIN
    elif b.startswith('upperarm'): k = SHIRT if along(p, b) < 0.55 else SKIN
    elif b.startswith(('foot', 'ball')) or z < BOOTZ: k = BOOT
    elif b.startswith(('thigh', 'calf')) or z < BELT0: k = DENIM
    elif z < BELT1: k = BELT
    elif b.startswith(('spine', 'clavicle', 'pelvis')) and z < 1.45 * H and abs(p.x) < 0.205 * H:
        k = STRIPE if abs(z - S1) < SW or abs(z - S2) < SW else VEST
    else: k = SHIRT
    f.material_index = k
    f.smooth = True
    amount = {SKIN: 0, SHIRT: 0.009, DENIM: 0.026, BOOT: 0.012, BELT: 0.020, VEST: 0.022, STRIPE: 0.024}[k]
    for v in f.verts: push[v] = max(push.get(v, 0), amount)
# soften the superhero muscles under the clothes, then give the clothes some thickness
cloth = [v for v, a in push.items() if a > 0]
for _ in range(14): bmesh.ops.smooth_vert(bm, verts=cloth, factor=0.45, use_axis_x=True, use_axis_y=True, use_axis_z=True)
bm.normal_update()
scale = inv.to_scale().x
for v, a in push.items(): v.co += v.normal * a * scale
# slim down: pull each vertex toward the axis of the bones that move it
slim = {'upperarm': 0.80, 'lowerarm': 0.88, 'thigh': 0.91, 'calf': 0.93, 'clavicle': 0.88, 'spine_03': 0.88, 'spine_02': 0.92, 'spine_01': 0.95, 'neck_01': 0.88}
if SEX == F: slim = {k: 1 - (1 - v) * 0.45 for k, v in slim.items()}
nxt = {'upperarm_l': 'lowerarm_l', 'upperarm_r': 'lowerarm_r', 'lowerarm_l': 'hand_l', 'lowerarm_r': 'hand_r', 'thigh_l': 'calf_l', 'thigh_r': 'calf_r', 'calf_l': 'foot_l', 'calf_r': 'foot_r',
       'clavicle_l': 'upperarm_l', 'clavicle_r': 'upperarm_r', 'spine_01': 'spine_02', 'spine_02': 'spine_03', 'spine_03': 'neck_01', 'neck_01': 'Head'}
AW = arm.matrix_world
for v in bm.verts:
    p = W @ v.co
    move = Vector()
    for gi, w in v[dl].items():
        n = names[gi]
        if n not in nxt: continue
        s = slim[n if n in slim else n[:-2]]
        a, c = AW @ bones[n].head_local, AW @ bones[nxt[n]].head_local
        ax = (c - a).normalized()
        d = p - a
        move += (d - ax * d.dot(ax)) * (s - 1) * w
    v.co = inv @ (p + move)
bm.to_mesh(me); bm.free()
me.use_auto_smooth = False

# cap
top = max((W @ v.co).z for v in me.vertices)
head = [W @ v.co for v in me.vertices if (W @ v.co).z > top - 0.085]
cx = sum(p.x for p in head) / len(head)
y0, y1 = min(p.y for p in head), max(p.y for p in head)
rx = max(abs(p.x - cx) for p in head) + 0.012
ry = (y1 - y0) / 2 + 0.014
cy = (y0 + y1) / 2
cb = bmesh.new()
bmesh.ops.create_uvsphere(cb, u_segments=32, v_segments=16, radius=1)
bmesh.ops.bisect_plane(cb, geom=list(cb.verts) + list(cb.edges) + list(cb.faces), plane_co=(0, 0, 0), plane_no=(0, 0, 1), clear_inner=True)
for v in cb.verts: v.co = Vector((cx + v.co.x * rx, cy + v.co.y * ry, top - 0.068 + v.co.z * 0.088))
ring = 24
up, lo = [], []
for i in range(ring + 1):
    t = math.pi + math.pi * i / ring
    for store, r, dz in ((up, 1.0, 0.0), (lo, 1.0, -0.010)):
        inner = cb.verts.new((cx + math.cos(t) * rx * 0.97, cy + math.sin(t) * ry * 0.97, top - 0.062 + dz))
        outer = cb.verts.new((cx + math.cos(t) * rx * 0.95, cy + math.sin(t) * (ry + 0.072), top - 0.078 + dz))
        store.append((inner, outer))
for i in range(ring):
    cb.faces.new((up[i][0], up[i][1], up[i + 1][1], up[i + 1][0]))
    cb.faces.new((lo[i][0], lo[i + 1][0], lo[i + 1][1], lo[i][1]))
    cb.faces.new((up[i][1], lo[i][1], lo[i + 1][1], up[i + 1][1]))
bmesh.ops.recalc_face_normals(cb, faces=cb.faces)
for f in cb.faces: f.smooth = True
cm = bpy.data.meshes.new('Cap'); cb.to_mesh(cm); cb.free()
cap = bpy.data.objects.new('Cap', cm)
bpy.context.collection.objects.link(cap)
cm.materials.append(mats[CAP])
cap.vertex_groups.new(name='Head').add(range(len(cm.vertices)), 1.0, 'REPLACE')

# boots: a hull around each foot, so no toes
boots = []
for side in ('l', 'r'):
    gi = {body.vertex_groups[n + side].index for n in ('foot_', 'ball_', 'ball_leaf_') if n + side in body.vertex_groups}
    pts = [W @ v.co for v in me.vertices if (W @ v.co).z < 0.135 and sum(g.weight for g in v.groups if g.group in gi) > 0.45]
    hb = bmesh.new()
    mid = sum(pts, Vector()) / len(pts)
    for p in pts:
        d = p - mid
        hb.verts.new((mid.x + d.x * 1.14, mid.y + d.y * 1.07, max(0.0, p.z + (0.014 if p.z > 0.03 else 0.0))))
    r = bmesh.ops.convex_hull(hb, input=hb.verts)
    bmesh.ops.delete(hb, geom=[e for e in set(r['geom_interior'] + r['geom_unused']) if isinstance(e, bmesh.types.BMVert)], context='VERTS')
    bmesh.ops.recalc_face_normals(hb, faces=hb.faces)
    bm_ = bpy.data.meshes.new('Boot_' + side); hb.to_mesh(bm_); hb.free()
    bo = bpy.data.objects.new('Boot_' + side, bm_)
    bpy.context.collection.objects.link(bo)
    bm_.materials.append(mats[BOOT])
    ys = [(v.co.y, v.index) for v in bm_.vertices]
    fg = bo.vertex_groups.new(name='foot_' + side); bg = bo.vertex_groups.new(name='ball_' + side)
    lo_, hi_ = min(ys)[0], max(ys)[0]
    for y, i in ys:
        w = min(1, max(0, ((lo_ + 0.085) - y) / 0.05 + 0.5))
        bg.add([i], w, 'REPLACE'); fg.add([i], 1 - w, 'REPLACE')
    boots.append(bo)
fb = bmesh.new(); fb.from_mesh(me)
fdl = fb.verts.layers.deform.verify()
foot_ids = {g.index for g in body.vertex_groups if g.name.startswith(('foot', 'ball'))}
kill = [v for v in fb.verts if (W @ v.co).z < 0.095 and sum(w for k, w in v[fdl].items() if k in foot_ids) > 0.6]
bmesh.ops.delete(fb, geom=kill, context='VERTS')
fb.to_mesh(me); fb.free()

# one skinned mesh
bpy.ops.object.select_all(action='DESELECT')
if not CAPC: bpy.data.objects.remove(cap)
parts = [*boots, *hairs, eyes, brows, body] + ([cap] if CAPC else [])
for o in parts: o.select_set(True)
bpy.context.view_layer.objects.active = body
bpy.ops.object.join()
body.name = 'Technician'
if not any(m.type == 'ARMATURE' for m in body.modifiers): body.modifiers.new('Armature', 'ARMATURE').object = arm
if body.parent != arm:
    mw = body.matrix_world.copy(); body.parent = arm; body.matrix_world = mw

before = set(bpy.data.objects)
bpy.ops.import_scene.gltf(filepath=anims)
for o in set(bpy.data.objects) - before: bpy.data.objects.remove(o)
want = {'Walk_Loop': 'Walk', 'Idle_Loop': 'Idle', 'PickUp_Table': 'PickUp', 'Fixing_Kneeling': 'Fix'}
for ac in list(bpy.data.actions):
    base = ac.name.replace('_Armature.001', '')
    if base in want: ac.name = want[base]; ac.use_fake_user = True
    else: bpy.data.actions.remove(ac)
if not arm.animation_data: arm.animation_data_create()
# carrying: the walk, with both arms held out in front
from mathutils import Matrix
carry = bpy.data.actions['Walk'].copy(); carry.name = 'Carry'; carry.use_fake_user = True
arm.animation_data.action = carry
Ri = arm.matrix_world.inverted().to_3x3()
def aim(name, child, d):
    pb = arm.pose.bones[name]
    cur = arm.pose.bones[child].head - pb.head
    q = cur.rotation_difference(Ri @ Vector(d).normalized())
    h = pb.head.copy()
    pb.matrix = Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h) @ pb.matrix
    bpy.context.view_layer.update()
    pb.keyframe_insert('rotation_quaternion', frame=bpy.context.scene.frame_current)
for f in range(int(carry.frame_range[0]), int(carry.frame_range[1]) + 1):
    bpy.context.scene.frame_set(f)
    for s in ('l', 'r'):
        sx = 1 if (arm.matrix_world @ bones['upperarm_' + s].head_local).x > 0 else -1
        aim('upperarm_' + s, 'lowerarm_' + s, (sx * 0.16, -0.28, -0.95))
        aim('lowerarm_' + s, 'hand_' + s, (-sx * 0.08, -0.98, -0.10))
        aim('hand_' + s, 'middle_01_' + s, (-sx * 0.15, -0.99, 0.0))
for t in list(arm.animation_data.nla_tracks): arm.animation_data.nla_tracks.remove(t)
arm.animation_data.action = None
for ac in bpy.data.actions:
    tr = arm.animation_data.nla_tracks.new(); tr.name = ac.name
    tr.strips.new(ac.name, 0, ac)
bpy.context.scene.render.fps = 30
bpy.ops.export_scene.gltf(filepath=out, export_format='GLB', export_animations=True, export_nla_strips=True, export_yup=True)
for tr in list(arm.animation_data.nla_tracks): arm.animation_data.nla_tracks.remove(tr)
arm.animation_data.action = bpy.data.actions['Carry']
print('EXPORTED', out)

# still of them mid stride, to check the outfit
sc = bpy.context.scene
sc.frame_set(8)
cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
bpy.context.collection.objects.link(cam)
cam.location = (1.7, -2.7, 1.25)
cam.rotation_euler = (Vector((0, 0, 0.92)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
cam.data.lens = 48
sc.camera = cam
sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.light = 'STUDIO'
sc.display.shading.color_type = 'MATERIAL'
sc.display.shading.show_cavity = True
sc.view_settings.view_transform = 'Standard'
sc.render.resolution_x, sc.render.resolution_y = 420, 620
sc.render.filepath = preview
bpy.ops.render.render(write_still=True)
print('RENDERED')
