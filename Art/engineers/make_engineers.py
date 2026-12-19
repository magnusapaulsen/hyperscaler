# The engineers: cartoon people in the spirit of a hospital-management game, every piece of clothing its own mesh over the skin.
# They are modelled on the rest pose of the old technicians' skeleton, so all five animations keep working.
# blender -b --python make_engineers.py -- <project dir> [only this index]      writes Art/engineers/eng<i>.glb
import bpy, bmesh, sys, math, os
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
args = sys.argv[sys.argv.index('--') + 1:]
PROJ = args[0]; ONLY = int(args[1]) if len(args) > 1 else None
tau = math.tau
PEOPLE = [
    dict(skin=(0.60, 0.36, 0.24), hair=(0.07, 0.04, 0.03), style='bun',      shirt=(0.16, 0.42, 0.75), kind='collar', legs=(0.16, 0.20, 0.31), boot=(0.52, 0.30, 0.13), glasses=(0.85, 0.16, 0.22), jaw=0.94, belly=0.0,  tall=1.00, iris=(0.20, 0.10, 0.04), lips=(0.72, 0.30, 0.33)),
    dict(skin=(0.36, 0.20, 0.13), hair=(0.04, 0.03, 0.03), style='beard',    shirt=(0.92, 0.92, 0.90), kind='tee',    legs=(0.22, 0.30, 0.44), boot=(0.24, 0.16, 0.11), glasses=None,               jaw=1.10, belly=0.25, tall=1.02, iris=(0.18, 0.09, 0.04), lips=None),
    dict(skin=(0.92, 0.64, 0.49), hair=(0.72, 0.28, 0.08), style='ponytail', shirt=(0.10, 0.48, 0.50), kind='tee',    legs=(0.17, 0.24, 0.40), boot=(0.80, 0.50, 0.12), glasses=None,               jaw=0.92, belly=0.0,  tall=1.05, iris=(0.10, 0.42, 0.30), lips=(0.86, 0.42, 0.45)),
    dict(skin=(0.90, 0.63, 0.48), hair=(0.40, 0.22, 0.10), style='tache',    shirt=(0.15, 0.40, 0.74), kind='collar', legs=(0.30, 0.29, 0.27), boot=(0.36, 0.22, 0.13), glasses=None,               jaw=1.14, belly=0.65, tall=0.98, iris=(0.15, 0.35, 0.60), lips=None),
    dict(skin=(0.74, 0.48, 0.32), hair=(0.10, 0.06, 0.04), style='short',    shirt=(0.78, 0.22, 0.17), kind='tee',    legs=(0.15, 0.17, 0.22), boot=(0.52, 0.30, 0.13), glasses=(0.05, 0.05, 0.06), jaw=1.04, belly=0.0,  tall=1.10, iris=(0.25, 0.42, 0.12), lips=None),
]

def lin(c): return tuple(x ** 2.2 for x in c)
def mat(name, rgb, rough=0.6, spec=0.35, metal=0.0):
    m = bpy.data.materials.get('M_Eng_' + name) or bpy.data.materials.new('M_Eng_' + name)
    m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*lin(rgb), 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Specular'].default_value = spec
    b.inputs['Metallic'].default_value = metal
    m.diffuse_color = (*lin(rgb), 1)
    return m

parts = []
def new(name, bm, mats, smooth=True):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = smooth
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    for m in (mats if isinstance(mats, (list, tuple)) else [mats]): me.materials.append(m)
    parts.append(o); return o
def apply(o):
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    for m in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=m.name)
    return o
def weigh(o, fn):
    """fn(point) -> {bone: weight}"""
    acc = {}
    for v in o.data.vertices:
        for b, w in fn(v.co).items():
            if w > 0.001: acc.setdefault((b, round(w, 3)), []).append(v.index)
    for (b, w), ids in acc.items(): (o.vertex_groups.get(b) or o.vertex_groups.new(name=b)).add(ids, w, 'REPLACE')
    return o
def on(*b): return lambda p: {x: 1.0 / len(b) for x in b}
def ramp(v, stops):
    """stops: [(value, bone)...] blends from one bone to the next"""
    if v <= stops[0][0]: return {stops[0][1]: 1.0}
    for (a, ba), (c, bc) in zip(stops, stops[1:]):
        if v <= c:
            t = (v - a) / (c - a); t = t * t * (3 - 2 * t)
            return {ba: 1.0} if ba == bc else {ba: 1 - t, bc: t}
    return {stops[-1][1]: 1.0}

def loft(name, rings, mats, n=24, cap=(True, True), sub=1, thick=0.0, sq=2.0, facemat=None, drop=None):
    """rings: (centre, axis u, axis v) with u and v the half axes of an ellipse; sq > 2 makes it squarer"""
    bm = bmesh.new(); R = []
    for c, u, v in rings:
        c, u, v = Vector(c), Vector(u), Vector(v); row = []
        for k in range(n):
            a = tau * k / n; x, y = math.cos(a), math.sin(a)
            x = math.copysign(abs(x) ** (2 / sq), x); y = math.copysign(abs(y) ** (2 / sq), y)
            row.append(bm.verts.new(c + u * x + v * y))
        R.append(row)
    for i in range(len(R) - 1):
        for k in range(n):
            q = (R[i][k], R[i][(k + 1) % n], R[i + 1][(k + 1) % n], R[i + 1][k])
            mid = sum((v.co for v in q), Vector()) / 4
            if drop and drop(mid): continue
            f = bm.faces.new(q)
            if facemat: f.material_index = facemat(mid)
    for end, row in ((0, R[0]), (1, R[-1])):
        if cap[end]:
            m = bm.verts.new(sum((v.co for v in row), Vector()) / n)
            for k in range(n): bm.faces.new((row[k], row[(k + 1) % n], m))
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    o = new(name, bm, mats)
    if thick:
        s = o.modifiers.new('S', 'SOLIDIFY'); s.thickness = thick; s.offset = 1
    if sub:
        s = o.modifiers.new('U', 'SUBSURF'); s.levels = s.render_levels = sub
    return apply(o)
def ball(name, c, r, m, seg=24, rot=None):
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=seg // 2, radius=1)
    r = Vector((r, r, r)) if isinstance(r, (int, float)) else Vector(r)
    M = Matrix.Translation(Vector(c)) @ (rot or Matrix()) @ Matrix.Diagonal((*r, 1))
    bmesh.ops.transform(bm, matrix=M, verts=bm.verts)
    return new(name, bm, m)
def along(name, pts, rad, m, n=14, flat=1.0, up=(0, 0, 1), caps=True, sub=1, rounded=True):
    """a soft tube through points; rad: one radius per point, flat squashes it in the 'up' direction"""
    pts = [Vector(p) for p in pts]; rings = []
    if not isinstance(rad, (list, tuple)): rad = [rad] * len(pts)
    def ring(c, d, r):
        d = d.normalized(); u = d.cross(Vector(up))
        if u.length < 0.01: u = d.cross(Vector((0, 1, 0)))
        u.normalize(); v = u.cross(d); rings.append((c, u * r, v * r * flat))
    if rounded:
        d = (pts[1] - pts[0]).normalized()
        for t in (0.25, 0.7): ring(pts[0] - d * rad[0] * math.cos(t * math.pi / 2) * 0.9, d, rad[0] * math.sin(t * math.pi / 2))
    for i, p in enumerate(pts):
        ring(p, pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)], rad[i])
    if rounded:
        d = (pts[-1] - pts[-2]).normalized()
        for t in (0.7, 0.25): ring(pts[-1] + d * rad[-1] * math.cos(t * math.pi / 2) * 0.9, d, rad[-1] * math.sin(t * math.pi / 2))
    return loft(name, rings, m, n=n, cap=(caps, caps), sub=sub)

def build(i):
    P = PEOPLE[i]; parts.clear()
    skin = mat('skin', P['skin'], 0.48, 0.4); shirt = mat('shirt', P['shirt'], 0.85, 0.15); legs = mat('trousers', P['legs'], 0.9, 0.12)
    boot = mat('boot', P['boot'], 0.5, 0.35); sole = mat('sole', (0.10, 0.09, 0.09), 0.8, 0.2); hair = mat('hair', P['hair'], 0.5, 0.35)
    vest = mat('vest', (0.80, 0.95, 0.06), 0.75, 0.2); band = mat('band', (0.80, 0.82, 0.84), 0.32, 0.6, 0.35); trim = mat('trim', (0.93, 0.42, 0.06), 0.8, 0.2)
    white = mat('eyewhite', (0.96, 0.96, 0.94), 0.18, 0.6); iris = mat('iris', P['iris'], 0.2, 0.6); pupil = mat('pupil', (0.02, 0.02, 0.02), 0.12, 0.7)
    dark = mat('mouth', (0.22, 0.05, 0.05), 0.6, 0.2); teeth = mat('teeth', (0.96, 0.95, 0.91), 0.25, 0.5)
    hat = mat('hat', (0.95, 0.95, 0.94), 0.28, 0.5); cup = mat('cup', (0.07, 0.08, 0.09), 0.45, 0.4); cupc = mat('cupc', (0.90, 0.20, 0.10), 0.4, 0.4); metal = mat('metal', (0.72, 0.74, 0.77), 0.3, 0.5, 0.9)
    J, B, Tl = P['jaw'], P['belly'], P['tall']
    HZ = 1.545                                   # chin
    h = lambda z: HZ + (z - HZ) * Tl             # stretches the head
    HY = -0.018                                  # the head sits a little forward of the neck
    head_w = on('Head')
    # ---- head: narrow at the top, wide and heavy round the mouth
    prof = [(1.548, .050, .058, -.012), (1.556, .078, .082, -.016), (1.578, .101, .101, -.022), (1.608, .110, .108, -.024), (1.640, .106, .103, -.020), (1.672, .096, .098, -.011),
            (1.706, .091, .100, -.003), (1.744, .090, .104, .004), (1.780, .084, .100, .008), (1.808, .066, .080, .010), (1.824, .036, .044, .010)]
    rings = [((0, HY + y, h(z)), (rx * (J if z < 1.66 else (1 + J) / 2), 0, 0), (0, ry, 0)) for z, rx, ry, y in prof]
    head = weigh(loft('Head', rings, skin, n=28, sub=2, sq=2.25), head_w)
    tree = BVHTree.FromPolygons([v.co[:] for v in head.data.vertices], [tuple(p.vertices) for p in head.data.polygons])
    def face(x, z, off=0.0):
        loc, nrm, _, _ = tree.ray_cast(Vector((x, -0.6, z)), Vector((0, 1, 0)))
        if not loc: return Vector((x, HY - 0.05, z))
        if nrm.y > 0: nrm = -nrm
        return loc + nrm * off
    weigh(loft('Neck', [((0, .030, 1.40), (.060, 0, 0), (0, .056, 0)), ((0, .022, 1.47), (.054, 0, 0), (0, .052, 0)), ((0, .006, 1.53), (.054, 0, 0), (0, .054, 0)), ((0, -.004, 1.585), (.062, 0, 0), (0, .062, 0))], skin, n=20),
          lambda p: ramp(p.z, [(1.44, 'spine_03'), (1.48, 'neck_01'), (1.50, 'neck_01'), (1.55, 'Head')]))
    # nose: long, round at the end
    f0, f1 = face(0, h(1.705)), face(0, h(1.645))
    weigh(along('Nose', [f0 + Vector((0, .004, 0)), f0.lerp(f1, .5) + Vector((0, -.010, 0)), f1 + Vector((0, -.020, .002)), f1 + Vector((0, -.021, -.008))], [.011, .014, .0205, .0195], skin, n=16, up=(1, 0, 0)), head_w)
    for s in (-1, 1): weigh(ball('Nostril', f1 + Vector((s * .0155, -.009, -.008)), (.0115, .013, .011), skin, 16), head_w)
    for s in (-1, 1): weigh(ball('Ear', (s * .098, HY + .012, h(1.672)), (.013, .021, .031), skin, 20, Matrix.Rotation(s * .35, 4, 'Z')), head_w)
    # eyes close together, popping out a little, with a lid over each
    ez = h(1.706); ex = .0315
    for s in (-1, 1):
        c = face(s * ex, ez) + Vector((0, .0115, 0)); r = Vector((.0225, .0205, .0265))
        weigh(ball('Eye', c, r, white, 28), head_w)
        look = Vector((.0015, 0, .0005))
        for name, rad, m, d in (('Iris', .0128, iris, .0030), ('Pupil', .0070, pupil, .0048), ('Glint', .0026, white, .0066)):
            o = Vector((.0035, 0, .0045)) if name == 'Glint' else Vector()
            weigh(ball(name, c + look + o + Vector((0, -r.y + .0035 - d * .35, 0)), (rad, .0042, rad), m, 20), head_w)
        lid = bmesh.new(); bmesh.ops.create_uvsphere(lid, u_segments=28, v_segments=20, radius=1)
        bmesh.ops.bisect_plane(lid, geom=list(lid.verts) + list(lid.edges) + list(lid.faces), plane_co=(0, 0, .56), plane_no=(0, .12, 1), clear_inner=True)
        bmesh.ops.transform(lid, matrix=Matrix.Translation(c) @ Matrix.Diagonal((r.x * 1.09, r.y * 1.10, r.z * 1.07, 1)), verts=lid.verts)
        weigh(new('Lid', lid, skin), head_w)
        up = .006 if s > 0 else .001
        bp = [face(s * x, h(1.742) + z + up, .004) for x, z in ((.012, .002), (.027, .006), (.044, .002), (.057, -.009))]
        weigh(along('Brow', bp, [.0048, .0062, .0056, .0034], hair, n=10, up=(0, -1, 0), flat=.8), head_w)
    # the grin: a dark opening laid on the face, teeth in it, lips round it
    mz = h(1.597); mw = .052 * J
    def lip(t): return mz + .019 * abs(t) ** 1.8, mz - .0235 * max(0, 1 - t * t) ** .7 + .019 * abs(t) ** 1.8   # top, bottom
    bm = bmesh.new(); V = []
    for a in range(27):
        t = -1 + 2 * a / 26; top, bot = lip(t)
        V.append([bm.verts.new(face(t * mw, top + (bot - top) * b / 6, .0012)) for b in range(7)])
    for a in range(26):
        for b in range(6): bm.faces.new((V[a][b], V[a + 1][b], V[a + 1][b + 1], V[a][b + 1]))
    weigh(new('Mouth', bm, dark), head_w)
    for row, (lo, hi, off) in enumerate(((.02, .56, .0030), (.62, .90, .0022))):     # each tooth is its own little cushion
        num = 8 if row == 0 else 7
        for k in range(num):
            a, b = -.80 + 1.60 * k / num + .012, -.80 + 1.60 * (k + 1) / num - .012
            bm = bmesh.new(); V = []
            for u in range(5):
                t = a + (b - a) * u / 4; top, bot = lip(t); col = []
                for w in range(5):
                    e = min(1, 6.4 * (u / 4) * (1 - u / 4)) * min(1, 6.4 * (w / 4) * (1 - w / 4))
                    col.append(bm.verts.new(face(t * mw, top + (bot - top) * (lo + (hi - lo) * w / 4), .0014 + off * e)))
                V.append(col)
            for u in range(4):
                for w in range(4): bm.faces.new((V[u][w], V[u + 1][w], V[u + 1][w + 1], V[u][w + 1]))
            weigh(new('Tooth', bm, teeth), head_w)
    lipm = mat('lips', P['lips'], 0.4, 0.4) if P['lips'] else skin
    for e, r in ((0, .0036 if P['lips'] else .0030), (1, .0046 if P['lips'] else .0036)):
        ts = [-1 + 2 * k / 14 for k in range(15)]
        weigh(along('Lip', [face(t * mw, lip(t)[e], .0012) for t in ts], [r * (.55 + .45 * (1 - abs(t) ** 3)) for t in ts], lipm, n=10, up=(0, -1, 0)), head_w)

    # ---- hard hat: shell, rim, peak, three ridges, and ear defenders clipped to its sides
    bz = h(1.775); hc = Vector((0, HY + .006, bz)); rx, ry, rz = .119, .134, .100
    hr = [(hc + Vector((0, 0, math.sin(el) * rz)), (math.cos(el) * rx, 0, 0), (0, math.cos(el) * ry, 0)) for el in (0, .18, .4, .65, .9, 1.15, 1.38)]
    weigh(loft('Hat', hr, hat, n=32, cap=(False, True), sub=1, thick=-.005), head_w)
    bm = bmesh.new(); A = []                                      # the brim: narrow all round, a proper peak in front
    for k in range(48):
        a = tau * k / 48; front = max(0, -math.sin(a)) ** 2.5; w = .010 + .052 * front; row = []
        p = hc + Vector((math.cos(a) * rx, math.sin(a) * ry, 0)); d = Vector((math.cos(a) / rx, math.sin(a) / ry, 0)).normalized()
        for t, dz in ((0, .004), (.5, .002), (1, -.004), (1.0, -.009), (.5, -.005), (0, -.004)):
            row.append(bm.verts.new(p + d * w * t + Vector((0, 0, dz - .006 * front * t))))
        A.append(row)
    for k in range(48):
        for j in range(6): bm.faces.new((A[k][j], A[(k + 1) % 48][j], A[(k + 1) % 48][(j + 1) % 6], A[k][(j + 1) % 6]))
    o = new('Brim', bm, hat); o.modifiers.new('U', 'SUBSURF').levels = 1; weigh(apply(o), head_w)
    for x, r in ((0, .0105), (-.034, .0075), (.034, .0075)):
        q = math.sqrt(max(0, 1 - (x / rx) ** 2))
        pts = [hc + Vector((x, -math.cos(t) * ry * q, math.sin(t) * rz * q)) for t in [.30 + (math.pi - .60) * k / 12 for k in range(13)]]
        weigh(along('Ridge', pts, r, hat, n=10, up=(1, 0, 0)), head_w)
    for s in (-1, 1):
        ec = Vector((s * .121, HY + .012, h(1.672)))
        for name, rr, m, dx in (('Pad', (.0150, .034, .042), cup, -.012), ('Cup', (.0220, .031, .039), cupc, .006)):
            weigh(ball(name, ec + Vector((s * dx, 0, 0)), rr, m, 24), head_w)
        weigh(along('Arm', [ec + Vector((s * .020, 0, .010)), ec + Vector((s * .021, 0, .045)), hc + Vector((s * (rx + .006), .006, .012))], [.0055, .0050, .0060], metal, n=10), head_w)
    # ---- hair showing under the hat
    def shell(z0, z1, grow, fa):
        """hair round the back and sides of the head; fa: how far the front opening reaches round"""
        bm = bmesh.new(); V = []
        for a in range(33):
            ang = -math.pi / 2 + fa + (tau - 2 * fa) * a / 32; col = []
            d = Vector((math.cos(ang), math.sin(ang), 0))
            for b in range(9):
                z = z0 + (z1 - z0) * b / 8; loc, _, _, _ = tree.ray_cast(Vector((0, HY, z)), d)
                e = min(1, 7.8 * min(a, 32 - a) / 32 + .15) * min(1, b * .6 + .25)
                col.append(bm.verts.new((loc or Vector((0, HY, z)) + d * .09) + d * grow * e))
            V.append(col)
        for a in range(32):
            for b in range(8): bm.faces.new((V[a][b], V[a + 1][b], V[a + 1][b + 1], V[a][b + 1]))
        o = new('Hair', bm, hair); s = o.modifiers.new('S', 'SOLIDIFY'); s.thickness = -.012; o.modifiers.new('U', 'SUBSURF').levels = 1
        return weigh(apply(o), head_w)
    st = P['style']
    if st in ('bun', 'ponytail'):
        shell(h(1.640), h(1.775), .020, 1.02)
        for s in (-1, 1):                                          # a lock in front of each ear
            q = [Vector((s * .089, HY - .050, h(1.770))), Vector((s * .100, HY - .048, h(1.720))), Vector((s * .102, HY - .036, h(1.665))), Vector((s * .096, HY - .030, h(1.630)))]
            weigh(along('Lock', q, [.010, .013, .011, .004], hair, n=10), head_w)
    if st == 'bun':
        weigh(ball('Bun', (0, HY + .146, h(1.700)), (.050, .044, .048), hair, 28), head_w); weigh(along('Tie', [(0, HY + .112, h(1.700)), (0, HY + .122, h(1.700))], .030, trim, n=16, up=(1, 0, 0)), head_w)
    if st == 'ponytail':
        y = HY + .112
        weigh(along('Tail', [(0, y, h(1.720)), (0, y + .040, h(1.712)), (0, y + .062, h(1.660)), (.010, y + .054, 1.590), (.018, y + .050, 1.520), (.014, y + .058, 1.455)], [.020, .031, .037, .034, .026, .008], hair, n=16, up=(1, 0, 0)), head_w)
        weigh(along('Tie', [(0, y + .004, h(1.722)), (0, y + .018, h(1.720))], .026, trim, n=16, up=(1, 0, 0)), head_w)
    if st in ('short', 'beard', 'tache'): shell(h(1.668), h(1.775), .010, 1.22)
    if st == 'beard':
        bm = bmesh.new(); V = []
        for a in range(41):
            t = -1 + 2 * a / 40; x = t * .100 * J; col = []
            hi = mz - .030 + .078 * abs(t) ** 2.6
            for b in range(8):
                lo_ = 1.552 + .050 * abs(t) ** 3; z = lo_ + (hi - lo_) * b / 7
                col.append(bm.verts.new(face(x, z, .0075 * min(1, .35 + 3 * min(b / 7, 1 - b / 7)) * (1 - .5 * abs(t) ** 4))))
            V.append(col)
        for a in range(40):
            for b in range(7): bm.faces.new((V[a][b], V[a + 1][b], V[a + 1][b + 1], V[a][b + 1]))
        o = new('Beard', bm, hair); o.modifiers.new('U', 'SUBSURF').levels = 1; weigh(apply(o), head_w)
        weigh(along('Chin', [face(-.034, 1.566, .0), face(0, 1.560, .004), face(.034, 1.566, .0)], [.016, .021, .016], hair, n=14), head_w)
    if st in ('beard', 'tache'):
        big = st == 'tache'
        for s in (-1, 1):
            z = mz + .020
            q = [face(s * .002, z + .002, .006), face(s * .020, z + .003, .008), face(s * .040, z - .004, .008), face(s * (.060 if big else .050), z - (.012 if big else .010), .005)]
            weigh(along('Tache', q, [.009, .0135 if big else .008, .0115 if big else .006, .0045], hair, n=12), head_w)
    if P['glasses']:
        gm = mat('frame', P['glasses'], 0.3, 0.5); gy = min(face(ex, ez).y, face(-ex, ez).y) - .0145
        for s in (-1, 1):
            c = Vector((s * .0335, gy, ez - .002)); pts = []
            for k in range(21):
                ca, sa = math.cos(tau * k / 20), math.sin(tau * k / 20)
                pts.append(c + Vector((ca * .0300, max(0, ca * s) * .004, sa * .0285)))
            weigh(along('Rim', pts, .0034, gm, n=8, up=(0, 1, 0), caps=False, rounded=False), head_w)
            weigh(along('Temple', [c + Vector((s * .029, .003, .006)), Vector((s * .087, HY - .050, ez + .006)), Vector((s * .104, HY + .004, ez + .002))], .0032, gm, n=8), head_w)
        weigh(along('Bridge', [Vector((-.006, gy, ez + .002)), Vector((0, gy - .002, ez + .006)), Vector((.006, gy, ez + .002))], .0034, gm, n=8), head_w)

    # ---- body. The shirt is a loose tube; the vest hangs outside it
    def torso(z, grow=0.0):
        T_ = [(.900, .150, .108, .030), (.960, .150, .110, .030), (1.040, .143, .107, .022), (1.130, .143, .107, .012), (1.220, .150, .112, .008), (1.300, .157, .115, .012), (1.365, .152, .108, .022), (1.410, .124, .090, .030), (1.440, .092, .076, .032), (1.466, .070, .066, .028)]
        for a, b in zip(T_, T_[1:]):
            if z <= b[0] or b is T_[-1]:
                t = min(1, max(0, (z - a[0]) / (b[0] - a[0]))); rx_, ry_, y_ = (a[k] + (b[k] - a[k]) * t for k in (1, 2, 3)); break
        g = B * math.exp(-((z - 1.07) / .125) ** 2)
        return (0, y_ - g * .050, z), (rx_ + g * .030 + grow, 0, 0), (0, ry_ + g * .055 + grow, 0)
    spine = [(.96, 'pelvis'), (1.07, 'spine_01'), (1.18, 'spine_02'), (1.31, 'spine_03')]
    body_w = lambda p: ramp(p.z, spine)
    weigh(loft('Shirt', [torso(z) for z in (.915, .96, 1.04, 1.13, 1.22, 1.30, 1.345, 1.385, 1.415, 1.440, 1.462)], shirt, n=32, cap=(False, False), thick=-.006, sq=2.3), body_w)
    long_ = P['kind'] == 'collar'
    if long_:                                                      # a folded collar, open at the throat
        for s in (-1, 1):
            bm = bmesh.new(); V = []
            for a in range(13):
                ang = -math.pi / 2 + s * (.17 + (math.pi - .17) * a / 12); ca, sa = math.cos(ang), math.sin(ang); front = max(0, 1 - a / 5.0)
                inn = Vector((ca * .0640, .024 + sa * .0620, 1.458)); top = inn + Vector((ca * .004, sa * .004, .032 + .002 * front)); fold = top + Vector((ca * .010, sa * .010, -.004)); out = Vector((ca * (.094 + .010 * front), .026 + sa * (.088 + .022 * front), 1.444 - .030 * front))
                V.append([bm.verts.new(x) for x in (inn, top, fold, out)])
            for a in range(12):
                for b in range(3): bm.faces.new((V[a][b], V[a + 1][b], V[a + 1][b + 1], V[a][b + 1]))
            o = new('Collar', bm, shirt); q = o.modifiers.new('S', 'SOLIDIFY'); q.thickness = .006; q.offset = 1; o.modifiers.new('U', 'SUBSURF').levels = 2; weigh(apply(o), on('spine_03'))
        for z in (1.425, 1.385): weigh(ball('Button', (0, torso(z)[0][1] - torso(z)[2][1] - .004, z), (.0055, .003, .0055), teeth, 14), on('spine_03'))
    else:                                                          # a ribbed neckband
        pts = [Vector((math.cos(tau * k / 28) * .0690, .027 + math.sin(tau * k / 28) * .0660, 1.460 + .012 * math.sin(tau * k / 28))) for k in range(29)]
        weigh(along('Neckband', pts, .0082, shirt, n=10, caps=False, rounded=False), on('spine_03'))
    # vest, with armholes, a V at the neck and reflective bands
    zs = [.895, .930, .965, 1.000, 1.030, 1.048, 1.090, 1.130, 1.165, 1.195, 1.213, 1.250, 1.285, 1.320, 1.350, 1.378, 1.402, 1.422, 1.432]
    def vring(z):
        c, u, v = torso(max(z, .93), .0135); flare = .014 * max(0, (1.0 - z) / .1); return ((c[0], c[1], z), (u[0] + flare, 0, 0), (0, v[1] + flare, 0))
    # the openings and stripes are cut along smooth lines, each a function that is positive on the side that stays
    def neck(p): return abs(p.x) - .034 - max(0, p.z - 1.262) * .30 + 9 * max(0, 1.262 - p.z) if p.y < .02 else 1.0
    def armh(p):
        t = min(1, max(0, (p.z - 1.205) / .05)); edge = .205 - .083 * t ** .5 + .02 * max(0, (p.z - 1.36) / .06)
        return edge - abs(p.x)
    cuts = [lambda p: p.z - 1.030, lambda p: p.z - 1.085, lambda p: p.z - 1.180, lambda p: p.z - 1.235, lambda p: abs(p.x) - .066, lambda p: abs(p.x) - .100, lambda p: abs(p.x) - .009,
            lambda p: neck(p) - .010, lambda p: armh(p) - .010]
    zf = [zs[0] + (zs[-1] - zs[0]) * k / 44 for k in range(45)]; polys = []; N = 112; ringp = []
    for z in zf:
        c, u, v = (Vector(q) for q in vring(z)); row = []
        for k in range(N):
            x, y = math.cos(tau * k / N), math.sin(tau * k / N)
            row.append(c + u * math.copysign(abs(x) ** (2 / 2.3), x) + v * math.copysign(abs(y) ** (2 / 2.3), y))
        ringp.append(row)
    for a in range(44):
        for k in range(N): polys.append([ringp[a][k], ringp[a][(k + 1) % N], ringp[a + 1][(k + 1) % N], ringp[a + 1][k]])
    def split(poly, f):
        A_, B_ = [], []; d = [f(p) for p in poly]
        for k, p in enumerate(poly):
            q, e0, e1 = poly[(k + 1) % len(poly)], d[k], d[(k + 1) % len(poly)]
            (A_ if e0 >= 0 else B_).append(p)
            if (e0 >= 0) != (e1 >= 0):
                lo, hi = (p, q) if e0 >= 0 else (q, p)
                for _ in range(18):
                    m = (lo + hi) / 2
                    if f(m) >= 0: lo = m
                    else: hi = m
                A_.append(lo.copy()); B_.append(lo.copy())
        return (A_ if len(A_) > 2 else None), (B_ if len(B_) > 2 else None)
    for f in (neck, armh): polys = [q for q in (split(p, f)[0] for p in polys) if q]
    for f in cuts: polys = [q for p in polys for q in split(p, f) if q]
    def vm(p):
        if neck(p) < .010 or armh(p) < .010: return 2              # orange binding round the openings
        if 1.030 < p.z < 1.085 or 1.180 < p.z < 1.235: return 1
        if p.z >= 1.235 and .066 < abs(p.x) < .100: return 1
        if p.y < 0 and abs(p.x) < .009: return 2                   # zip
        return 0
    bm = bmesh.new()
    for p in polys:
        try: fc = bm.faces.new([bm.verts.new(q) for q in p]); fc.material_index = vm(sum(p, Vector()) / len(p))
        except ValueError: pass
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=.0002); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.0001)
    o = new('Vest', bm, [vest, band, trim]); q = o.modifiers.new('S', 'SOLIDIFY'); q.thickness = .0075; q.offset = 1
    weigh(apply(o), body_w)
    # ---- arms, along x in the rest pose
    for side, s in (('l', 1), ('r', -1)):
        U, Lo, Ha = 'upperarm_' + side, 'lowerarm_' + side, 'hand_' + side
        arm_w = lambda p: ramp(abs(p.x), [(.115, 'spine_03'), (.135, 'clavicle_' + side), (.190, U), (.350, U), (.435, Lo), (.615, Lo), (.665, Ha)])
        def r(x, a, b=None): return ((s * x, .054, 1.418 - max(0, .215 - x) * .30), (0, a, 0), (0, 0, b or a))
        end = .612 if long_ else .330
        sl = [(.080, .050, .036), (.110, .060, .046), (.145, .066, .053), (.185, .066, .059), (.250, .062, .062), (.330 if long_ else .300, .057, .058)] + ([(.385, .053, .055), (.450, .050, .051), (.530, .047, .047), (.585, .046, .046)] if long_ else [])
        weigh(loft('Sleeve', [r(*x) for x in sl] + [r(end, sl[-1][1] + .001, sl[-1][2] + .001)], shirt, n=22, cap=(True, False), thick=-.006), arm_w)
        if long_: weigh(loft('Cuff', [r(.578, .0495), r(.582, .0520), r(.612, .0515), r(.618, .0485)], shirt, n=22, cap=(False, False), thick=-.006), arm_w)
        else: weigh(loft('Hem', [r(.312, .0600), r(.316, .0620), r(.334, .0615), r(.338, .0590)], shirt, n=22, cap=(False, False), thick=-.005), arm_w)
        weigh(loft('ArmSkin', [r(.28, .038), r(.36, .041), r(.42, .044), r(.50, .041), r(.58, .034), r(.630, .0325, .030), r(.655, .036, .029)], skin, n=18), arm_w)
        weigh(loft('Palm', [((s * .640, .050, 1.416), (0, .031, 0), (0, 0, .026)), ((s * .668, .050, 1.416), (0, .043, 0), (0, 0, .029)), ((s * .705, .052, 1.415), (0, .049, 0), (0, 0, .028)), ((s * .735, .053, 1.415), (0, .047, 0), (0, 0, .024)), ((s * .748, .053, 1.415), (0, .036, 0), (0, 0, .016))], skin, n=20, sq=2.4), on(Ha))
        for f, y, rad, L in (('index', .016, .0165, .100), ('middle', .041, .0172, .112), ('ring', .066, .0166, .102), ('pinky', .089, .0150, .080)):
            x0 = .722 if f != 'pinky' else .708
            fw = lambda p, f=f, x0=x0, L=L: ramp(abs(p.x), [(x0 + .004, Ha), (x0 + .020, f + '_01_' + side), (x0 + L * .42, f + '_02_' + side), (x0 + L * .78, f + '_03_' + side)])
            weigh(along('Finger', [(s * (x0 + L * k / 4), y, 1.415) for k in range(5)], [rad, rad, rad * .97, rad * .98, rad * .86], skin, n=12), fw)
        tp = [Vector((s * x, y, z)) for x, y, z in ((.655, .024, 1.410), (.682, .000, 1.396), (.712, -.016, 1.378), (.736, -.026, 1.362))]
        weigh(along('Thumb', tp, [.0205, .0195, .0180, .0155], skin, n=14), lambda p: ramp(abs(p.x), [(.655, Ha), (.675, 'thumb_01_' + side), (.700, 'thumb_02_' + side), (.728, 'thumb_03_' + side)]))
    # ---- trousers
    hip = lambda p: ramp(-p.z, [(-.960, 'pelvis'), (-.880, 'thigh_l' if p.x > 0 else 'thigh_r')]) if abs(p.x) > .03 else {'pelvis': .5, 'thigh_l': .25, 'thigh_r': .25}
    g = B * .02
    weigh(loft('Seat', [((0, .030, .840), (.140, 0, 0), (0, .085, 0)), ((0, .032, .875), (.152, 0, 0), (0, .104, 0)), ((0, .030, .920), (.150 + g, 0, 0), (0, .107 + g, 0)), ((0, .026, .985), (.141 + g, 0, 0), (0, .103 + g, 0))], legs, n=28, sq=2.3), hip)
    for side, s in (('l', 1), ('r', -1)):
        leg_w = lambda p: ramp(-p.z, [(-.900, 'pelvis'), (-.820, 'thigh_' + side), (-.600, 'thigh_' + side), (-.480, 'calf_' + side)])
        prof = [(.900, .068, .088, .092, .038), (.820, .078, .084, .094, .036), (.720, .090, .074, .080, .032), (.620, .100, .064, .068, .028), (.535, .104, .059, .062, .026), (.440, .107, .057, .062, .036), (.320, .109, .057, .063, .052), (.200, .110, .063, .070, .062), (.105, .111, .071, .080, .064), (.075, .111, .073, .083, .062)]
        weigh(loft('Leg', [((s * a, y, z), (rx_, 0, 0), (0, ry_, 0)) for z, a, rx_, ry_, y in prof], legs, n=24, cap=(True, False), thick=-.007), leg_w)
        weigh(loft('LegHem', [((s * .111, .062, z), (.0730 + e, 0, 0), (0, .0830 + e, 0)) for z, e in ((.112, .000), (.106, .004), (.080, .005), (.072, .002))], legs, n=24, cap=(False, False), thick=-.006), on('calf_' + side))
        # boots: thick sole, round toe, laces
        fw = lambda p: ramp(-p.y, [(.045, 'foot_' + side), (.085, 'ball_' + side)])
        def foot(rows, m, name): return weigh(loft(name, [((s * .113, y, z), (w, 0, 0), (0, 0, hh)) for y, w, z, hh in rows], m, n=22, sq=3.2), fw)
        foot([(.128, .036, .017, .015), (.118, .046, .017, .017), (.060, .049, .017, .017), (.000, .047, .017, .017), (-.060, .054, .017, .017), (-.130, .058, .018, .017), (-.175, .046, .019, .016), (-.190, .030, .020, .013)], sole, 'Sole')
        foot([(.120, .030, .060, .036), (.108, .042, .070, .052), (.060, .047, .080, .062), (.010, .046, .076, .058), (-.040, .048, .066, .044), (-.090, .053, .058, .036), (-.140, .053, .054, .033), (-.172, .040, .048, .025), (-.184, .022, .044, .015)], boot, 'Boot')
        weigh(loft('Shaft', [((s * .113, .058, z), (a, 0, 0), (0, b, 0)) for z, a, b in ((.080, .050, .062), (.130, .052, .064), (.165, .054, .066))], boot, n=20), on('foot_' + side))
        for k in range(3):
            y = -.030 - k * .026; z = .112 - k * .0085
            weigh(along('Lace', [(s * .113 - .024, y, z - .006), (s * .113, y - .004, z + .003), (s * .113 + .024, y, z - .006)], .0046, teeth, n=8), fw)
    for o in parts:                                                # a big head on a long body: that is where the fun is
        if [g.name for g in o.vertex_groups] == ['Head']:
            for v in o.data.vertices: v.co = Vector((0, -.006, 1.530)) + (v.co - Vector((0, -.006, 1.530))) * 1.20
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts: o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    o = bpy.context.active_object; o.name = 'Engineer'
    return o

def make(i):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=PROJ + '/Art/tech/tech0.glb')
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    for o in list(bpy.data.objects):
        if o != arm: bpy.data.objects.remove(o)
    for m in list(bpy.data.materials): bpy.data.materials.remove(m)
    for tr in list(arm.animation_data.nla_tracks): arm.animation_data.nla_tracks.remove(tr)
    arm.animation_data.action = None
    for pb in arm.pose.bones: pb.matrix_basis = Matrix()
    o = build(i)
    o.parent = arm; md = o.modifiers.new('Armature', 'ARMATURE'); md.object = arm
    print('BUILT', i, len(o.data.vertices), 'verts', [m.name for m in o.data.materials])
    return arm, o

if __name__ == '__main__' and not os.environ.get('ENG_LIB'):
    for i in range(len(PEOPLE)):
        if ONLY is not None and i != ONLY: continue
        arm, o = make(i)
        for ac in list(bpy.data.actions):
            ac.name = ac.name.replace('_Armature', '')
            tr = arm.animation_data.nla_tracks.new(); tr.name = ac.name; tr.strips.new(ac.name, 0, ac)
        bpy.context.scene.render.fps = 30
        bpy.ops.export_scene.gltf(filepath=PROJ + '/Art/engineers/eng%d.glb' % i, export_format='GLB', export_animations=True, export_nla_strips=True, export_yup=True)
        print('EXPORTED', i)
