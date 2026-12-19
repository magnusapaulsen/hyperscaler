# blender -b --python portrait.py -- <dir with tech glbs> <out dir>
import bpy, sys, math
from mathutils import Vector, Matrix
src, outdir = sys.argv[sys.argv.index('--') + 1:]
#         glb  eye x, eye z, mouth z, lip colour,          iris
people = {
    'priya': (0, 0.0346, 1.656, 1.580, (0.42, 0.14, 0.12), (0.07, 0.03, 0.015)),
    'nina':  (2, 0.0346, 1.656, 1.580, (0.62, 0.22, 0.21), (0.05, 0.13, 0.07)),
    'kev':   (3, 0.0338, 1.6985, 1.624, (0.55, 0.25, 0.20), (0.06, 0.09, 0.14)),
    'dale':  (4, 0.0338, 1.6985, 1.623, (0.47, 0.20, 0.15), (0.10, 0.05, 0.02)),
}
SKINS = {0: (0.66, 0.45, 0.33), 2: (0.90, 0.69, 0.58), 3: (0.87, 0.64, 0.51), 4: (0.74, 0.52, 0.38)}
lin = lambda c: tuple(x ** 2.2 for x in c)
for name, (idx, EX, EZ, MZ, LIP, IRIS) in people.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath='%s/tech%d.glb' % (src, idx))
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    body = max((o for o in bpy.data.objects if o.type == 'MESH'), key=lambda o: len(o.data.vertices))
    for o in list(bpy.data.objects):
        if o.type == 'MESH' and o != body: bpy.data.objects.remove(o)
    ad = arm.animation_data
    if ad:
        for t in list(ad.nla_tracks): ad.nla_tracks.remove(t)
        ad.action = None
    for pb in arm.pose.bones:
        pb.custom_shape = None
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = (1, 0, 0, 0); pb.location = (0, 0, 0); pb.scale = (1, 1, 1)
    bpy.context.view_layer.update()
    me = body.data
    W = body.matrix_world; inv = W.inverted()

    # ---- the smile: corners of the mouth up and out, cheeks up with them (beard comes along)
    HW = 0.027
    for v in me.vertices:
        p = W @ v.co
        if p.y > -0.02 or abs(p.z - MZ) > 0.09: continue
        front = min(1.0, (-0.02 - p.y) / 0.035)
        d = Vector((0, 0, 0))
        for s in (-1, 1):
            q = (abs(p.x - s * HW) / 0.017) ** 2 + ((p.z - MZ) / 0.015) ** 2
            g = math.exp(-q)
            d += Vector((s * 0.0042, 0.0022, 0.0078)) * g
            c = math.exp(-((p.x - s * 0.043) / 0.022) ** 2 - ((p.z - (MZ + 0.033)) / 0.022) ** 2)
            d += Vector((s * 0.001, -0.0022, 0.0042)) * c
        v.co = inv @ (p + d * front)

    # rest position as an attribute, so eyes and lips can be painted in the shader whatever the pose
    at = me.attributes.new('rest', 'FLOAT_VECTOR', 'POINT')
    for i, v in enumerate(me.vertices): at.data[i].vector = W @ v.co
    for p in me.polygons: p.use_smooth = True
    me.use_auto_smooth = False

    def build(m):
        nt = m.node_tree
        b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
        a = nt.nodes.new('ShaderNodeAttribute'); a.attribute_name = 'rest'
        sep = nt.nodes.new('ShaderNodeSeparateXYZ'); nt.links.new(a.outputs['Vector'], sep.inputs[0])
        def M(op, x, y=None):
            n = nt.nodes.new('ShaderNodeMath'); n.operation = op
            for i, val in enumerate((x, y)):
                if val is None: continue
                if isinstance(val, (int, float)): n.inputs[i].default_value = val
                else: nt.links.new(val, n.inputs[i])
            return n.outputs[0]
        def mix(f, c1, c2):
            n = nt.nodes.new('ShaderNodeMixRGB'); nt.links.new(f, n.inputs[0])
            for i, c in ((1, c1), (2, c2)):
                if isinstance(c, tuple): n.inputs[i].default_value = (*c, 1)
                else: nt.links.new(c, n.inputs[i])
            return n.outputs[0]
        def soft(x, edge, w=0.0008):
            n = nt.nodes.new('ShaderNodeMapRange'); n.interpolation_type = 'SMOOTHSTEP'
            nt.links.new(x, n.inputs[0])
            n.inputs[1].default_value = edge + w; n.inputs[2].default_value = edge - w
            return n.outputs[0]
        return nt, b, sep.outputs, M, mix, soft

    for m in me.materials:
        nt = m.node_tree
        b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
        base = tuple(b.inputs['Base Color'].default_value[:3])
        if 'eyes' in m.name:
            nt, b, (X, Y, Z), M, mix, soft = build(m)
            dx = M('SUBTRACT', M('ABSOLUTE', X), EX); dz = M('SUBTRACT', Z, EZ - 0.0012)
            r = M('SQRT', M('ADD', M('MULTIPLY', dx, dx), M('MULTIPLY', dz, dz)))
            c = mix(soft(r, 0.0078), lin((0.93, 0.91, 0.88)), lin(IRIS))
            c = mix(soft(r, 0.0036), c, (0.003, 0.003, 0.003))
            gx = M('SUBTRACT', X, 0.0); sx = M('SIGN', gx)
            hx = M('SUBTRACT', M('MULTIPLY', dx, sx), 0.0028); hz = M('SUBTRACT', dz, 0.0032)
            hr = M('SQRT', M('ADD', M('MULTIPLY', hx, hx), M('MULTIPLY', hz, hz)))
            c = mix(soft(hr, 0.0017, 0.0005), c, (1.0, 1.0, 1.0))
            nt.links.new(c, b.inputs['Base Color'])
            b.inputs['Roughness'].default_value = 0.15
        elif 'skin' in m.name:
            nt, b, (X, Y, Z), M, mix, soft = build(m)
            # lips follow the smile
            curve = M('ADD', M('MULTIPLY', M('MULTIPLY', X, X), 0.0072 / (HW * HW)), MZ)
            u = M('DIVIDE', X, HW + 0.003)
            thick = M('MULTIPLY', M('SUBTRACT', 1.0, M('MULTIPLY', u, u)), 0.0088)
            dist = M('SUBTRACT', M('ABSOLUTE', M('SUBTRACT', Z, curve)), thick)
            lip = M('MULTIPLY', soft(dist, 0.0, 0.0018), soft(Y, -0.04, 0.01))
            c = mix(lip, lin(SKINS[idx]), lin(LIP))
            line = M('MULTIPLY', soft(M('ABSOLUTE', M('SUBTRACT', Z, curve)), 0.0011, 0.0008), lip)
            c = mix(line, c, lin((0.20, 0.06, 0.05)))
            nt.links.new(c, b.inputs['Base Color'])
            b.inputs['Roughness'].default_value = 0.5
            b.inputs['Subsurface'].default_value = 0.0

    # ---- pose: arms down, shoulders turned a little, face to the camera
    def aim(bone, child, d):
        pb = arm.pose.bones[bone]
        cur = arm.pose.bones[child].head - pb.head
        q = cur.rotation_difference(arm.matrix_world.inverted().to_3x3() @ Vector(d).normalized())
        h = pb.head.copy()
        pb.matrix = Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h) @ pb.matrix
        bpy.context.view_layer.update()
    def turn(bone, axis, deg):
        pb = arm.pose.bones[bone]
        ax = arm.matrix_world.inverted().to_3x3() @ Vector(axis)
        h = pb.head.copy()
        pb.matrix = Matrix.Translation(h) @ Matrix.Rotation(math.radians(deg), 4, ax) @ Matrix.Translation(-h) @ pb.matrix
        bpy.context.view_layer.update()
    for s in ('l', 'r'):
        sx = 1 if (arm.matrix_world @ arm.data.bones['upperarm_' + s].head_local).x > 0 else -1
        aim('upperarm_' + s, 'lowerarm_' + s, (sx * 0.22, 0.04, -0.97))
    turn('spine_01', (0, 0, 1), 20)
    turn('neck_01', (0, 0, 1), -9)
    turn('Head', (0, 0, 1), -10)
    turn('Head', (0, 1, 0), 3.5)

    sc = bpy.context.scene
    head = arm.matrix_world @ arm.pose.bones['Head'].head
    target = Vector((head.x, head.y, EZ - 0.065))
    cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
    sc.collection.objects.link(cam)
    cam.location = target + Vector((0, -1.9, 0.05))
    cam.rotation_euler = (target - cam.location).to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = 125
    sc.camera = cam
    def light(pos, power, size, col=(1, 1, 1)):
        l = bpy.data.lights.new('L', 'AREA'); l.energy = power; l.size = size; l.color = col
        o = bpy.data.objects.new('L', l); sc.collection.objects.link(o)
        o.location = target + Vector(pos)
        o.rotation_euler = (target - o.location).to_track_quat('-Z', 'Y').to_euler()
    light((-0.9, -1.2, 0.7), 34, 1.2, (1.0, 0.95, 0.88))
    light((1.2, -1.1, 0.2), 14, 1.6, (0.92, 0.95, 1.0))
    light((0.8, 0.9, 0.8), 45, 0.6, (1.0, 0.9, 0.7))
    w = bpy.data.worlds.new('W'); w.use_nodes = True
    w.node_tree.nodes['Background'].inputs[0].default_value = (0.32, 0.31, 0.29, 1)
    sc.world = w
    sc.render.engine = 'BLENDER_EEVEE'
    sc.eevee.taa_render_samples = 64
    sc.eevee.use_gtao = True
    sc.eevee.gtao_distance = 0.04
    sc.eevee.use_soft_shadows = True
    sc.view_settings.view_transform = 'Filmic'
    sc.view_settings.look = 'Medium High Contrast'
    sc.render.film_transparent = True
    sc.render.resolution_x = sc.render.resolution_y = 420
    sc.render.filepath = '%s/crew_%s.png' % (outdir, name)
    bpy.ops.render.render(write_still=True)
    print('DONE', name)
