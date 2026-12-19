import bpy, bmesh, math, sys, os, json
from mathutils import Vector, Matrix, Euler

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system='METRIC'
    bpy.context.scene.unit_settings.scale_length=0.01
    global OBJS
    OBJS = []

_matcache = {}
def mat(role, rgb, m=0.0, r=0.5, e=0.0):
    """Material named so UE can rebuild it at runtime: role_RRGGBB_mNN_rNN_eNN"""
    hexs = "%02x%02x%02x" % tuple(int(max(0, min(1, c)) ** (1 / 2.2) * 255) for c in rgb)
    name = "%s_%s_m%02d_r%02d_e%02d" % (role, hexs, round(m * 100), round(r * 100), round(e * 10))
    if name in _matcache and name in bpy.data.materials:
        return bpy.data.materials[name]
    mt = bpy.data.materials.new(name)
    mt.use_nodes = True
    b = mt.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*rgb, 1)
    b.inputs["Metallic"].default_value = m
    b.inputs["Roughness"].default_value = r
    if e > 0:
        b.inputs["Emission"].default_value = (*rgb, 1)
        b.inputs["Emission Strength"].default_value = e
    mt.diffuse_color = (*rgb, 1)
    _matcache[name] = 1
    return mt

def _finish(o, mt, bevel, segs=3, smooth=True):
    o.data.materials.clear()
    o.data.materials.append(mt)
    if bevel > 0:
        md = o.modifiers.new("bev", 'BEVEL')
        md.width = bevel; md.segments = segs; md.limit_method = 'ANGLE'; md.angle_limit = math.radians(35)
        bpy.context.view_layer.objects.active = o
        o.select_set(True)
        bpy.ops.object.modifier_apply(modifier="bev")
    if smooth:
        for p in o.data.polygons: p.use_smooth = True
        o.data.use_auto_smooth = True
        o.data.auto_smooth_angle = math.radians(32)
    OBJS.append(o)
    return o

def box(size, loc, mt, bevel=0.06, rot=(0, 0, 0), segs=3):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=[math.radians(a) for a in rot])
    o = bpy.context.active_object
    o.scale = size
    bpy.ops.object.transform_apply(scale=True)
    return _finish(o, mt, bevel, segs)

def cyl(r, h, loc, mt, axis='Z', bevel=0.05, segs=32, r2=None, rot=None):
    bpy.ops.mesh.primitive_cone_add(vertices=segs, radius1=r, radius2=(r if r2 is None else r2), depth=h, location=loc)
    o = bpy.context.active_object
    if axis == 'X': o.rotation_euler = (0, math.radians(90), 0)
    if axis == 'Y': o.rotation_euler = (math.radians(90), 0, 0)
    if rot: o.rotation_euler = [math.radians(a) for a in rot]
    bpy.ops.object.transform_apply(rotation=True)
    return _finish(o, mt, bevel, 2)

def ring(rout, rin, h, loc, mt, axis='Z', segs=48):
    o = cyl(rout, h, loc, mt, axis, 0, segs)
    c = cyl(rin, h * 3, loc, mt, axis, 0, segs)
    OBJS.remove(c)
    bm = o.modifiers.new("b", 'BOOLEAN'); bm.operation = 'DIFFERENCE'; bm.object = c
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.modifier_apply(modifier="b")
    bpy.data.objects.remove(c)
    return o

def cut(target, tool_objs):
    """boolean-subtract list of objects from target, deleting the tools"""
    bpy.context.view_layer.objects.active = target
    for t in tool_objs:
        if t in OBJS: OBJS.remove(t)
        bm = target.modifiers.new("b", 'BOOLEAN'); bm.operation = 'DIFFERENCE'; bm.object = t; bm.solver = 'FAST'
        bpy.ops.object.modifier_apply(modifier="b")
        bpy.data.objects.remove(t)

def fan(center, R, blades, mt_blade, mt_hub, mt_ring, axis='Z', depth=0.9, frame=True, twist=28, sweep=24, mt_led=None):
    """Axial fan with broad, swept, pitched blades. Built facing +Z at origin, then rotated to `axis`, moved to center."""
    parts = []
    # hub
    h = cyl(R * 0.31, depth * 0.9, (0, 0, 0), mt_hub, 'Z', 0.04, 40)
    cap = cyl(R * 0.21, 0.12, (0, 0, depth * 0.45), mt_led or mt_hub, 'Z', 0.02, 32)
    parts += [h, cap]
    bm = bmesh.new()
    pitch = 2 * math.pi / blades
    n, ns = 7, 3
    for k in range(blades):
        rows = []
        for i in range(n + 1):
            t = i / n
            rr = R * (0.27 + 0.69 * t)
            span = pitch * (0.66 + 0.16 * t)
            ang0 = k * pitch + math.radians(sweep) * t ** 1.4
            row = []
            for j in range(ns + 1):
                u = j / ns - 0.5
                a = ang0 + u * span
                z = u * depth * 0.62 + depth * 0.08
                row.append(bm.verts.new((rr * math.cos(a), rr * math.sin(a), z)))
            rows.append(row)
        for i in range(n):
            for j in range(ns):
                bm.faces.new((rows[i][j], rows[i + 1][j], rows[i + 1][j + 1], rows[i][j + 1]))
    me = bpy.data.meshes.new("blade"); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("blade", me); bpy.context.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    sol = o.modifiers.new("s", 'SOLIDIFY'); sol.thickness = max(0.07, R * 0.022); sol.offset = 0
    bpy.ops.object.modifier_apply(modifier="s")
    _finish(o, mt_blade, 0, 1)
    # the blades of a fan turn in the game, so they are left out of the mesh and only their place is written down
    o["rotor"] = 1
    SPIN.append({"at": list(center), "r": R, "depth": depth, "axis": axis, "blades": blades})
    parts.append(o)
    if frame:
        parts.append(ring(R * 1.05, R * 0.99, depth, (0, 0, 0), mt_ring, 'Z', 64))
    # rotate / move
    for o in parts:
        if o in OBJS: pass
    pivot = bpy.data.objects.new("fp", None); bpy.context.collection.objects.link(pivot)
    for o in parts: o.parent = pivot
    if axis == 'X': pivot.rotation_euler = (0, math.radians(90), 0)
    if axis == '-X': pivot.rotation_euler = (0, math.radians(-90), 0)
    if axis == 'Y': pivot.rotation_euler = (math.radians(-90), 0, 0)
    if axis == '-Y': pivot.rotation_euler = (math.radians(90), 0, 0)
    if axis == '-Z': pivot.rotation_euler = (math.radians(180), 0, 0)
    pivot.location = center
    bpy.context.view_layer.update()
    for o in parts:
        mw = o.matrix_world.copy(); o.parent = None; o.matrix_world = mw
    bpy.data.objects.remove(pivot)
    return parts

SPIN = []
def rotor(name, blades, out):
    """just the blades, facing +Z, radius 10 and 2 deep; the game scales it to every fan in Data/Fans.json"""
    reset()
    for o in fan((0, 0, 0), 10, blades, mat("blade", (0.15, 0.155, 0.17), 0, 0.42), mat("a", (0, 0, 0)), mat("a", (0, 0, 0)), frame=False, depth=2.0):
        if o.get("rotor"): del o["rotor"]
        else: bpy.data.objects.remove(o)
    SPIN.clear()
    finish_export(os.path.join(out, name + ".fbx"))

def finish_export(out_path, scale=1.0):
    """Join everything into one mesh and export FBX (cm units, UE axes)."""
    if SPIN:
        fj = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Data", "Fans.json")
        d = json.load(open(fj)) if os.path.exists(fj) else {}
        d[os.path.splitext(os.path.basename(out_path))[0]] = [dict(f, at=[f["at"][0], -f["at"][1], f["at"][2]]) for f in SPIN]
        json.dump(d, open(fj, "w"), indent=1)
        SPIN.clear()
        for o in [o for o in bpy.data.objects if o.get("rotor")]: bpy.data.objects.remove(o)
    bpy.ops.object.select_all(action='DESELECT')
    objs = [o for o in bpy.data.objects if o.type == 'MESH']
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    # bake all object transforms first: the joined mesh must have its origin at the world origin,
    # otherwise the Y mirror below happens around whatever offset objs[0] has (e.g. a fan hub)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    bpy.ops.object.join()
    o = bpy.context.active_object
    o.name = os.path.splitext(os.path.basename(out_path))[0]
    o.scale = (1, -1, 1)
    bpy.ops.object.transform_apply(scale=True)
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.flip_normals(); bpy.ops.object.mode_set(mode='OBJECT')
    print("JOINED idx", sorted(set(p.material_index for p in o.data.polygons)), len(o.data.materials))
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=out_path, use_selection=True, global_scale=1.0, apply_unit_scale=True,
        axis_forward='Y', axis_up='Z', bake_space_transform=True, mesh_smooth_type='FACE', add_leaf_bones=False,
        object_types={'MESH'}, use_mesh_modifiers=True)
    return o

def preview(out_png, cam_loc, look_at, res=(1000, 700)):
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 24; sc.cycles.device = 'CPU'
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.filepath = out_png
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.75, 0.78, 0.85, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 1.0
    bpy.ops.object.light_add(type='AREA', location=(0, -40, 60)); L = bpy.context.active_object
    L.data.energy = 18000; L.data.size = 60
    L.rotation_euler = Euler((math.radians(35), 0, 0))
    bpy.ops.object.camera_add(location=cam_loc); cam = bpy.context.active_object
    d = Vector(look_at) - Vector(cam_loc)
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = 50
    sc.camera = cam
    bpy.ops.render.render(write_still=True)

def poly(pts, a0, a1, mt, bevel=0.05, axis='Z', segs=2):
    """Extrude a 2D polygon. axis Z: pts=(x,y); axis X: pts=(y,z); axis Y: pts=(x,z). Spans a0..a1 along axis."""
    def P(p, w):
        if axis == 'Z': return (p[0], p[1], w)
        if axis == 'X': return (w, p[0], p[1])
        return (p[0], w, p[1])
    bm = bmesh.new()
    f = bm.faces.new([bm.verts.new(P(p, a0)) for p in pts])
    r = bmesh.ops.extrude_face_region(bm, geom=[f])
    vs = [e for e in r['geom'] if isinstance(e, bmesh.types.BMVert)]
    d = a1 - a0
    bmesh.ops.translate(bm, verts=vs, vec=P((0, 0), d))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new("poly"); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("poly", me); bpy.context.collection.objects.link(o)
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    return _finish(o, mt, bevel, segs)

def tube(path, r, mt, res=3):
    """Round tube along a smooth path of 3D points."""
    cu = bpy.data.curves.new("tube", 'CURVE'); cu.dimensions = '3D'
    cu.bevel_depth = r; cu.bevel_resolution = res; cu.use_fill_caps = True; cu.resolution_u = 6
    sp = cu.splines.new('BEZIER'); sp.bezier_points.add(len(path) - 1)
    for bp, p in zip(sp.bezier_points, path):
        bp.co = p; bp.handle_left_type = bp.handle_right_type = 'AUTO'
    o = bpy.data.objects.new("tube", cu); bpy.context.collection.objects.link(o)
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    bpy.ops.object.convert(target='MESH')
    o = bpy.context.active_object
    return _finish(o, mt, 0)

def boxes(items, mt):
    """Many un-bevelled boxes as one object: items = [((sx,sy,sz),(x,y,z)), ...]. Cheap for fins, pins, grilles."""
    bm = bmesh.new()
    for size, loc in items:
        r = bmesh.ops.create_cube(bm, size=1.0)
        for v in r['verts']:
            v.co = Vector((v.co.x * size[0] + loc[0], v.co.y * size[1] + loc[1], v.co.z * size[2] + loc[2]))
    me = bpy.data.meshes.new("boxes"); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("boxes", me); bpy.context.collection.objects.link(o)
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    o.data.materials.append(mt)
    OBJS.append(o)
    return o
