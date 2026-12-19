# The engineers, second design: real faces and hands from the old technicians, with clothes that are their own layers over the skin.
# blender -b --python make_crew.py -- <project dir> [only this index]      writes Art/engineers/crew<i>.glb
import bpy, bmesh, sys, math, os
from mathutils import Vector, Matrix, noise
from mathutils.bvhtree import BVHTree
ARGS = sys.argv[sys.argv.index('--') + 1:]
PROJ = ARGS[0]
_lib = os.environ.get('ENG_LIB'); os.environ['ENG_LIB'] = '1'
exec(compile(open(PROJ + '/Art/engineers/make_engineers.py', encoding='utf-8').read(), 'make_engineers.py', 'exec'))   # loft, along, ball, weigh, mat ...
if not _lib: del os.environ['ENG_LIB']
CREW = [
    dict(base=0, skin=(0.66, 0.45, 0.34), hair=(0.06, 0.05, 0.05), shirt=(0.10, 0.28, 0.62), kind='tee', legs=(0.17, 0.19, 0.24), boot=(0.36, 0.24, 0.14), glasses=(0.07, 0.07, 0.08), iris=(0.22, 0.12, 0.06)),
    dict(base=1, skin=(0.40, 0.25, 0.18), hair=(0.05, 0.04, 0.04), shirt=(0.74, 0.74, 0.72), kind='tee',    legs=(0.20, 0.26, 0.36), boot=(0.20, 0.15, 0.12), glasses=None, iris=(0.20, 0.11, 0.06)),
    dict(base=2, skin=(0.86, 0.66, 0.57), hair=(0.46, 0.17, 0.08), shirt=(0.04, 0.38, 0.36), kind='tee',    legs=(0.18, 0.23, 0.33), boot=(0.46, 0.32, 0.17), glasses=None, iris=(0.18, 0.38, 0.30)),
    dict(base=3, skin=(0.83, 0.64, 0.53), hair=(0.27, 0.15, 0.09), shirt=(0.30, 0.16, 0.46), kind='tee', legs=(0.30, 0.28, 0.25), boot=(0.26, 0.17, 0.11), glasses=None, iris=(0.20, 0.36, 0.52)),
    dict(base=4, skin=(0.72, 0.52, 0.40), hair=(0.10, 0.08, 0.07), shirt=(0.55, 0.08, 0.07), kind='tee',    legs=(0.15, 0.16, 0.19), boot=(0.36, 0.24, 0.14), glasses=(0.30, 0.31, 0.33), iris=(0.26, 0.17, 0.08)),
]

def solve(f, a, b):
    """where f crosses zero between a and b"""
    lo, hi = 0.0, 1.0; s = f(a) >= 0
    for _ in range(16):
        m = (lo + hi) / 2
        if (f(a.lerp(b, m)) >= 0) == s: lo = m
        else: hi = m
    return (lo + hi) / 2
def cut(bm, f):
    """split the faces along the smooth line f = 0, so colours and openings get clean edges"""
    for e in list(bm.edges):                                   # corners almost on the line move onto it: no slivers
        a, b = e.verts; fa, fb = f(a.co), f(b.co)
        if (fa >= 0) != (fb >= 0) and abs(fa) > 1e-4 and abs(fb) > 1e-4:
            t = solve(f, a.co.copy(), b.co.copy())
            if t < .18: a.co = a.co.lerp(b.co, t)
            elif t > .82: b.co = a.co.lerp(b.co, t)
    for e in list(bm.edges):
        a, b = e.verts; fa, fb = f(a.co), f(b.co)
        if (fa >= 0) != (fb >= 0) and abs(fa) > 1e-4 and abs(fb) > 1e-4: bmesh.utils.edge_split(e, a, solve(f, a.co.copy(), b.co.copy()))
    on_ = {v for v in bm.verts if abs(f(v.co)) <= 1.2e-4}
    for fc in list(bm.faces):
        vs = [v for v in fc.verts if v in on_]
        if len(vs) == 2 and not any(set(e.verts) == set(vs) for e in fc.edges):
            try: bmesh.utils.face_split(fc, vs[0], vs[1])
            except ValueError: pass
    bmesh.ops.triangulate(bm, faces=[fc for fc in bm.faces if len(fc.verts) > 4])
def mid(fc): return fc.calc_center_median()
def even(pts, step=.009):
    """a closed loop with evenly spaced points, first one repeated at the end"""
    pts = pts + [pts[0]]; L = [0]
    for a, b in zip(pts, pts[1:]): L.append(L[-1] + (b - a).length)
    n = max(12, int(L[-1] / step)); out = []; j = 0
    for k in range(n):
        t = L[-1] * k / n
        while L[j + 1] < t: j += 1
        out.append(pts[j].lerp(pts[j + 1], (t - L[j]) / max(1e-9, L[j + 1] - L[j])))
    return out + [out[0].copy()]

def make_person(i):
    P = CREW[i]; parts.clear()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=PROJ + '/Art/tech/tech%d.glb' % P['base'])
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE'); body = next(o for o in bpy.data.objects if o.type == 'MESH')
    for tr in list(arm.animation_data.nla_tracks): arm.animation_data.nla_tracks.remove(tr)
    arm.animation_data.action = None
    for pb in arm.pose.bones: pb.matrix_basis = Matrix()
    bpy.context.view_layer.update()
    mw = body.matrix_world.copy(); body.parent = None; body.modifiers.clear(); body.data.transform(mw); body.matrix_world = Matrix()
    J = {b.name: arm.matrix_world @ b.head_local for b in arm.data.bones}
    man = J['upperarm_l'].x > .18
    dz = J['spine_03'].z - 1.291; dx = J['upperarm_l'].x - .152; top = max(v.co.z for v in body.data.vertices if abs(v.co.x) < .02) if not man else 1.80 + .012
    kinds = [m.name.split('_')[2].split('.')[0] for m in body.data.materials]
    ay, az, ax0, ax1 = J['lowerarm_l'].y, J['lowerarm_l'].z, J['upperarm_l'].x, J['hand_l'].x
    if man:
        for v in body.data.vertices:
            c = v.co; a = abs(c.x)
            if ax0 - .02 < a < ax1 + .02:                        # the arms of somebody who carries servers, not of a wrestler
                k = min(1, (a - ax0 + .02) / .09) * min(1, max(0, (ax1 + .02 - a) / .08)); cy = J['upperarm_l'].y + (ay - J['upperarm_l'].y) * min(1, max(0, (a - ax0) / (J['lowerarm_l'].x - ax0)))
                c.y = cy + (c.y - cy) * (1 - .17 * k); c.z = az + (c.z - az) * (1 - .17 * k)
    for a in ('color_attributes',):
        for c in list(getattr(body.data, a)): getattr(body.data, a).remove(c)
    groups = [g.name for g in body.vertex_groups]
    skin = mat('skin', P['skin'], 0.5, 0.35); shirt = mat('shirt', P['shirt'], 0.92, 0.1); legs = mat('trousers', P['legs'], 0.94, 0.08)
    boot = mat('boot', P['boot'], 0.62, 0.25); sole = mat('sole', (0.09, 0.085, 0.08), 0.85, 0.15); hair = mat('hair', P['hair'], 0.55, 0.3)
    vest = mat('vest', (0.72, 0.84, 0.10), 0.85, 0.12); band = mat('band', (0.66, 0.68, 0.70), 0.38, 0.5, 0.35); trim = mat('trim', (0.80, 0.34, 0.07), 0.88, 0.12)
    white = mat('eyewhite', (0.90, 0.89, 0.87), 0.22, 0.5); iris = mat('iris', P['iris'], 0.2, 0.5); pupil = mat('pupil', (0.02, 0.02, 0.02), 0.12, 0.6); lash = mat('lash', (0.06, 0.05, 0.05), 0.7, 0.1)
    hat = mat('hat', (0.90, 0.90, 0.88), 0.34, 0.4); cup = mat('cup', (0.07, 0.075, 0.08), 0.55, 0.3); cupc = mat('cupc', (0.66, 0.14, 0.09), 0.45, 0.35); metal = mat('metal', (0.62, 0.64, 0.66), 0.35, 0.5, 0.9)
    strap = mat('strap', (0.16, 0.17, 0.19), 0.9, 0.1); lace = mat('lace', (0.62, 0.56, 0.44), 0.9, 0.1); card = mat('card', (0.86, 0.87, 0.88), 0.4, 0.4); blue = mat('cardblue', (0.12, 0.30, 0.58), 0.5, 0.3)

    def grab(pred, name, mats, matfn=None):
        """a copy of the faces of the body that pred(face kind, centre) picks, weights and all"""
        bm = bmesh.new(); bm.from_mesh(body.data)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if not pred(kinds[f.material_index], mid(f))], context='FACES')
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=.0002)
        return bm
    def put(name, bm, mats, smooth=True):
        o = new(name, bm, mats, smooth)
        for g in groups: o.vertex_groups.new(name=g)
        return o
    # ---- everything that has a body under it, as one closed surface to lay cloth on
    flesh = ('skin', 'shirt', 'denim', 'boot', 'belt', 'vest', 'hivis')
    bb = grab(lambda k, c: k in flesh, '', None); bb.normal_update()
    tree = BVHTree.FromBMesh(bb)
    sx = .0
    def cloth(name, keep, off, its, fold, cuts, stay, mats, matfn=None, thick=.004, under=None, gap=.004, sub=1, shape=None):
        bm = bb.copy()
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if not keep(mid(f))], context='FACES')
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
        for _ in range(sub): bmesh.ops.subdivide_edges(bm, edges=bm.edges, cuts=1, use_grid_fill=True, smooth=0)
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
        vs = list(bm.verts)
        for _ in range(its):                                   # let it hang over the hollows instead of following every muscle
            nw = {}
            for v in vs:
                if v.is_boundary or not v.link_edges: continue
                nw[v] = v.co.lerp(sum((e.other_vert(v).co for e in v.link_edges), Vector()) / len(v.link_edges), .5)
            for v, c in nw.items(): v.co = c
        bm.normal_update()
        pos = [(v, v.co + v.normal * off(v.co)) for v in vs]
        for v, c in pos: v.co = c
        bm.normal_update()
        if fold:
            for v, c in [(v, v.co + v.normal * fold(v.co)) for v in vs]: v.co = c
        for t, g in ((tree, gap),) + (((under, .0055),) if under else ()):          # never inside what it is worn over
            for v in vs:
                loc, n, _, d = t.find_nearest(v.co)
                if loc is None: continue
                s = (v.co - loc).dot(n)
                if s < g and d < .05: v.co += n * (g - s)
        if shape:
            for v in vs: v.co = shape(v.co)
        for f in stay: cut(bm, f)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if any(g(mid(f)) < 0 for g in stay)], context='FACES')
        bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.0002)
        # the open edges: smoothed, and handed back as loops for hems and bindings
        loops, left = [], {e for e in bm.edges if e.is_boundary}
        while left:
            e = left.pop(); ring = [e.verts[0], e.verts[1]]
            while ring[-1] is not ring[0]:
                nx = next((x for x in ring[-1].link_edges if x in left), None)
                if not nx: break
                left.discard(nx); ring.append(nx.other_vert(ring[-1]))
            if len(ring) > 12 and ring[-1] is ring[0]: loops.append(ring[:-1])
        for r_ in loops:
            for _ in range(18):
                c_ = [(r_[k - 1].co + r_[k].co * 2 + r_[(k + 1) % len(r_)].co) / 4 for k in range(len(r_))]
                for v, c in zip(r_, c_): v.co = c
        rim = {v for r_ in loops for v in r_}; near = set(rim)
        for _ in range(3): near |= {e.other_vert(v) for v in near for e in v.link_edges}
        near -= rim
        for _ in range(8):                                     # what lies next to a moved edge follows it
            nw = {v: v.co.lerp(sum((e.other_vert(v).co for e in v.link_edges), Vector()) / len(v.link_edges), .5) for v in near if not v.is_boundary and v.link_edges}
            for v, c in nw.items(): v.co = c
        for t, g in ((tree, gap),) + (((under, .0055),) if under else ()):
            for v in near | rim:
                loc, n, _, d = t.find_nearest(v.co)
                if loc and (v.co - loc).dot(n) < g and d < .05: v.co += n * (g - (v.co - loc).dot(n))
        cloth.loops = [even([v.co.copy() for v in r_]) for r_ in loops]
        for f in cuts: cut(bm, f)                              # colour edges last, so nothing bends them
        if matfn:
            for f in bm.faces: f.material_index = matfn(mid(f))
        else:
            for f in bm.faces: f.material_index = 0
        bm.normal_update(); out = BVHTree.FromBMesh(bm)
        o = put(name, bm, mats); s = o.modifiers.new('S', 'SOLIDIFY'); s.thickness = thick; s.offset = 1
        # bmesh.recalc may have turned an open shell inside out: its normals must point away from the body
        me = o.data; bad = 0
        for p in list(me.polygons)[::7]:
            loc, n, _, _ = tree.find_nearest(p.center)
            if loc and n.dot(p.normal) < 0: bad += 1
            elif loc: bad -= 1
        if bad > 0: me.flip_normals()
        return apply(o), out
    from mathutils.kdtree import KDTree
    kd = KDTree(len(body.data.vertices)); bone = {g.index: g.name for g in body.vertex_groups}
    for v in body.data.vertices: kd.insert(v.co, v.index)
    kd.balance()
    def at(p): return {bone[g.group]: g.weight for g in body.data.vertices[kd.find(p)[1]].groups}
    def wof(o):
        """weights of the nearest point of a finished layer, so trim moves exactly with it"""
        k2 = KDTree(len(o.data.vertices)); nm = [g.name for g in o.vertex_groups]; W = [{nm[g.group]: g.weight for g in v.groups} for v in o.data.vertices]
        for v in o.data.vertices: k2.insert(v.co, v.index)
        k2.balance(); return lambda p: W[k2.find(p)[1]]
    def stiff(p): w = at(p); return lambda _: w
    def N(p, sx_, sz_, seed=0): return noise.noise(Vector((p.x * sx_, p.y * sx_, p.z * sz_ + seed)))
    long_ = P['kind'] == 'collar'; ua, fa, ha = J['upperarm_l'].x, J['lowerarm_l'].x, J['hand_l'].x
    end = ha - .035 if long_ else ua + (fa - ua) * .70
    dn = J['neck_01'].z - 1.485
    nr = .078 if man else .062; ny = .040 if man else .038; nz = 1.40 + dn
    def neckhole(p):                                           # a round neck lying on the collarbones, higher at the nape
        if p.z < nz - .02 or abs(p.x) > nr + .05: return 1.0
        side, dip, w = (1.573, .066, .086) if man else (1.504, .050, .064)      # seen from the front: a round U, close to the neck
        if p.z > side: return -1.0 * (p.z - side) if p.y < ny else side + .10 * (p.y - ny) - p.z
        if p.y > ny: return side + .10 * (p.y - ny) - p.z
        return (math.hypot(p.x / w, (side - p.z) / dip) - 1) * dip
    # ---- shirt: creases ring the sleeves and run aslant over the trunk
    def shirt_off(p):
        a = abs(p.x)
        if a > ua + .02: return .007 + .010 * min(1, (a - ua) / (end - ua)) * (.55 if long_ else 1)
        return .008
    def shirt_fold(p):
        a = abs(p.x)
        if a > ua:
            w = math.exp(-((a - fa) / .07) ** 2) if long_ else .35
            return (.0028 + .0045 * w) * noise.noise(Vector((p.x * 55, p.y * 12, p.z * 12 + 3)))
        return .004 * N(p, 11, 26)
    sh, sh_tree = cloth('Shirt', lambda c: c.z > .90 and abs(c.x) < end + .03 and (c.z < 1.56 + dn), shirt_off, 5, shirt_fold, [], [lambda p: end - abs(p.x), neckhole, lambda p: p.z - .925], [shirt], sub=1)
    def drop(x, y, up=1.62):
        loc, n, _, _ = sh_tree.ray_cast(Vector((x, y, up)), Vector((0, 0, -1)))
        return (loc, n) if loc else (Vector((x, y, 1.46 + dz)), Vector((0, 0, 1)))
    sw = wof(sh)                                               # rolled hems on the sleeves and a ribbed neckband
    for lp in cloth.loops:
        c = sum(lp[:-1], Vector()) / (len(lp) - 1)
        print('  shirt loop', [round(x, 3) for x in c], len(lp))
        if abs(c.x) > .2: weigh(along('Hem', lp, .0036, shirt, n=8, caps=False, rounded=False), sw)
        elif c.z > 1.3: weigh(along('Neckband', [p + Vector((0, 0, .001)) for p in lp], .0062, shirt, n=10, caps=False, rounded=False), sw)
    # ---- trousers: straight legs that break over the boots
    tx, knee, ank = J['thigh_l'].x, J['calf_l'].z, J['foot_l'].z
    def leg_off(p): return .008 + .016 * min(1, max(0, (.62 - p.z) / .25))
    def leg_fold(p):
        k = math.exp(-((p.z - knee) / .09) ** 2) + .5 * math.exp(-((p.z - .27) / .05) ** 2) + .8 * math.exp(-((p.z - .88) / .05) ** 2)
        return (.0025 + .0062 * k) * noise.noise(Vector((p.x * 9, p.y * 9 + (7 if p.x > 0 else 0), p.z * 42)))
    pocket = lambda p: min(abs(p.x) - (tx + .045), .030 - abs(p.y - .045 - .0), p.z - .600, .765 - p.z)
    hemz = .150
    def leg_shape(p):                                          # the leg opens into a round, roomy hem that clears the boot
        k = min(1, max(0, (.40 - p.z) / .20)); k = k * k * (3 - 2 * k)
        if k <= 0: return p
        s = 1 if p.x > 0 else -1; c = Vector((s * J['foot_l'].x, J['foot_l'].y - .004, p.z)); d = p - c; r = max(d.length, 1e-5)
        return p.lerp(c + d * (math.hypot(d.x / r * .070, d.y / r * .082) / r), k)
    trs, tr_tree = cloth('Trousers', lambda c: c.z < 1.02 and c.z > .05 and abs(c.x) < .30, leg_off, 6, leg_fold, [], [lambda p: p.z - hemz, lambda p: 1.0 - p.z], [legs], thick=.0045, sub=1, shape=leg_shape)
    tw = wof(trs)
    for lp in cloth.loops:
        c = sum(lp[:-1], Vector()) / (len(lp) - 1)
        if c.z < .3: weigh(along('LegHem', lp, .0040, legs, n=8, caps=False, rounded=False), on('calf_l' if c.x > 0 else 'calf_r'))
    for s in (-1, 1):                                          # cargo pockets on the thighs, seams down the sides
        z0, z1 = .585, .745; bm = bmesh.new(); V = []
        for a in range(11):
            row = []
            for b in range(11):
                y = J['thigh_l'].y - .010 + (-.052 + .104 * a / 10); z = z0 + (z1 - z0) * b / 10
                loc, n, _, _ = tr_tree.ray_cast(Vector((s * .40, y, z)), Vector((-s, 0, 0)))
                e = min(1, 3.2 * min(a, 10 - a) / 10 * 2) * min(1, 3.2 * min(b, 10 - b) / 10 * 2)
                row.append(bm.verts.new((loc or Vector((s * (tx + .07), y, z))) + Vector((s * (.0035 + .011 * e), 0, 0))))
            V.append(row)
        for a in range(10):
            for b in range(10): bm.faces.new((V[a][b], V[a + 1][b], V[a + 1][b + 1], V[a][b + 1]))
        weigh(new('Pocket', bm, legs), at)
        fl = []
        for a in range(9):
            y = J['thigh_l'].y - .010 + (-.054 + .108 * a / 8); loc, n, _, _ = tr_tree.ray_cast(Vector((s * .40, y, z1 - .016)), Vector((-s, 0, 0)))
            fl.append((loc or Vector((s * (tx + .07), y, z1))) + Vector((s * .0125, 0, 0)))
        weigh(along('Flap', fl, .021, legs, n=12, flat=.22, up=(s, 0, 0)), at)
        sm = []
        for k in range(14):
            z = .56 - k * .029; loc, n, _, _ = tr_tree.ray_cast(Vector((s * .40, J['calf_l'].y + .012, z)), Vector((-s, 0, 0)))
            if loc: sm.append(loc + Vector((s * .0042, 0, 0)))
        sd = 'l' if s > 0 else 'r'
        weigh(along('Seam', sm, .0017, legs, n=6), lambda p: ramp(-p.z, [(-knee - .05, 'thigh_' + sd), (-knee + .05, 'calf_' + sd)]))
    def rebone(o, m):                                          # cloth is moved by fewer bones than the body under it
        for v in o.data.vertices:
            for g in list(v.groups):
                for a, (b, k) in m.items():
                    if o.vertex_groups[g.group].name == a:
                        w = g.weight; gi = o.vertex_groups[a]; gi.add([v.index], w * (1 - k), 'REPLACE'); o.vertex_groups[b].add([v.index], w * k, 'ADD')
    rebone(trs, {a + '_' + d: ('calf_' + d, 1) for a in ('foot', 'ball') for d in 'lr'})
    # ---- vest: hangs from the shoulders, nearly straight down
    R_ = .098 if man else .082; zv = 1.265 + dz; ztop = 1.45 + dz; sz = J['upperarm_l'].z; xe = ua + (.002 if man else .012); rx_, rz_ = (.078, .140) if man else (.062, .115)
    def neck(p):
        a = abs(p.x); ring = math.hypot(a, (p.y - ny) * .92) - R_ if p.z > 1.38 + dn else 1.0
        return min(ring, a - (p.z - zv) * (R_ + .004) / (ztop - zv)) if p.y < ny - .01 else ring
    def armh(p):
        if p.z < 1.14 + dz: return 1.0
        a = abs(p.x); e = math.hypot((a - ua - .035) / rx_, (p.z - sz + .045) / rz_) - 1
        return min(xe - a, e * .07)
    b1, b2, w_ = 1.000 + dz, 1.150 + dz, .050
    bc = (R_ + xe) / 2 - .003; bl, bh = bc - .018, bc + .018
    cuts = [lambda p: p.z - b1, lambda p: p.z - b1 - w_, lambda p: p.z - b2, lambda p: p.z - b2 - w_, lambda p: abs(p.x) - bl, lambda p: abs(p.x) - bh]
    def vm(p):
        if b1 < p.z < b1 + w_ or b2 < p.z < b2 + w_: return 1
        if p.z >= b2 + w_ and bl < abs(p.x) < bh: return 1
        return 0
    def vest_off(p): return .019 + .024 * max(0, (1.12 + dz - p.z) / .2)
    def vest_fold(p): return (.0035 + .004 * max(0, min(1, (1.15 + dz - p.z) / .2))) * noise.noise(Vector((p.x * 17 + 5, p.y * 17, p.z * 7)))
    vs_, v_tree = cloth('Vest', lambda c: c.z > .84 and abs(c.x) < .28 + dx and c.z < 1.54 + dn, vest_off, 26, vest_fold, cuts, [neck, armh, lambda p: p.z - .915], [vest, band, trim], vm, thick=.0035, under=sh_tree, sub=1)
    vl = cloth.loops; vw = wof(vs_)
    rebone(vs_, {'thigh_l': ('pelvis', .3), 'thigh_r': ('pelvis', .3)})
    vw = wof(vs_)
    for lp in vl:
        q = [p + v_tree.find_nearest(p)[1] * .0018 for p in lp[:-1]]
        for _ in range(5): q = [(q[k - 1] + q[k] * 2 + q[(k + 1) % len(q)]) / 4 for k in range(len(q))]
        lp[:] = even(q, .010)
        weigh(along('Binding', lp, .0060, trim, n=8, caps=False, rounded=False), vw)
    def front(x, z):
        loc, n, _, _ = v_tree.ray_cast(Vector((x, -.6, z)), Vector((0, 1, 0))); return (loc or Vector((x, -.13, z))), (n or Vector((0, -1, 0)))
    zp = [front(0, .920 + (zv - .916) * k / 24)[0] + Vector((0, -.0038, 0)) for k in range(25)]
    zp.append(zp[-1] + (zp[-1] - zp[-2]).normalized() * .022)
    weigh(along('Zip', zp, .0055, trim, n=8, flat=.5, up=(0, -1, 0)), vw)
    # a chest pocket with a pen, an access card on its clip, and a radio on the other side
    def patch(x0, x1, z0, z1, m, up_, w):
        bm = bmesh.new(); V = []
        for a in range(8):
            row = []
            for b in range(8):
                c, n = front(x0 + (x1 - x0) * a / 7, z0 + (z1 - z0) * b / 7); e = min(1, 1.6 * min(a, 7 - a)) * min(1, 1.6 * min(b, 7 - b)); row.append(bm.verts.new(c + Vector((0, -.0036 - up_ * e, 0))))
            V.append(row)
        for a in range(7):
            for b in range(7): bm.faces.new((V[a][b], V[a + 1][b], V[a + 1][b + 1], V[a][b + 1]))
        return weigh(new('Patch', bm, m), w)
    chest = on('spine_02', 'spine_03'); low = on('spine_01', 'spine_02')
    q, n = front(.092 + dx * .4, 1.135 + dz); q = q + Vector((0, -.004, -.018)); nq = Vector((n.x, n.y, 0)).normalized(); nq = nq if nq.y < 0 else -nq; R_ = Matrix.Rotation(math.atan2(nq.x, -nq.y), 4, 'Z'); q = q + nq * .013; low = stiff(q)
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); bmesh.ops.transform(bm, matrix=Matrix.Translation(q) @ R_ @ Matrix.Diagonal((.046, .0026, .066, 1)), verts=bm.verts); weigh(new('Card', bm, card, False), low)
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); bmesh.ops.transform(bm, matrix=Matrix.Translation(q + nq * .0016 + Vector((0, 0, .022))) @ R_ @ Matrix.Diagonal((.046, .0016, .016, 1)), verts=bm.verts); weigh(new('CardTop', bm, blue, False), low)
    weigh(along('Clip', [q + Vector((0, -.001, .034)), q + Vector((0, .004, .050))], .0045, metal, n=8), low)
    # ---- boots
    fx, fy, fz = J['foot_l'].x - .111, J['foot_l'].y - .077, 0
    for side, s in (('l', 1), ('r', -1)):
        fw = lambda p: ramp(-(p.y - fy), [(.045, 'foot_' + side), (.085, 'ball_' + side)])
        def foot(rows, m, name, sq=2.8): return weigh(loft(name, [((s * (.112 + fx), y * .93 + fy, z), (w * .90, 0, 0), (0, 0, hh)) for y, w, z, hh in rows], m, n=24, sq=sq), fw)
        foot([(y, w * .94, z, hh) for y, w, z, hh in [(.130, .030, .013, .012), (.120, .044, .013, .013), (.070, .048, .013, .013), (.062, .046, .015, .011), (.000, .044, .015, .011), (-.060, .053, .013, .013), (-.130, .056, .014, .013), (-.172, .044, .015, .012), (-.188, .026, .016, .010)]], sole, 'Sole', 3.4)
        foot([(.122, .026, .060, .038), (.110, .040, .068, .050), (.062, .045, .080, .060), (.010, .043, .078, .060), (-.034, .044, .066, .047), (-.085, .050, .054, .035), (-.135, .051, .048, .030), (-.168, .038, .043, .023), (-.181, .020, .038, .013)], boot, 'Boot')
        foot([(-.118, .0525, .046, .0295), (-.126, .0530, .047, .0310), (-.140, .0515, .046, .0290)], boot, 'Toecap')
        weigh(loft('Shaft', [((s * (.112 + fx), .056 + fy, z), (a, 0, 0), (0, b, 0)) for z, a, b in ((.080, .043, .054), (.125, .042, .053), (.150, .043, .054), (.180, .045, .056), (.230, .046, .057))], boot, n=24), lambda p: ramp(p.z, [(.115, 'foot_' + side), (.150, 'calf_' + side)]))
        for k in range(4):
            y = -.016 - k * .019; z = .113 - k * .0088
            weigh(along('Lace', [(s * (.112 + fx) - .019, y * .93 + fy, z - .004), (s * (.112 + fx), y * .93 + fy - .003, z + .0015), (s * (.112 + fx) + .019, y * .93 + fy, z - .004)], .0026, lace, n=6), fw)
    # ---- the person: face, neck and hands
    mz, mx = (1.623, .027) if man else (1.585, .028)
    def smile(p):
        for s in (-1, 1):
            d2 = (p.x - s * mx) ** 2 + (p.z - mz) ** 2
            if p.y < 0 and d2 < .0016: p += Vector((s * .0020, .0012, .0056 if man else .0052)) * math.exp(-d2 / .00022) + Vector((0, -.0016, .0018)) * math.exp(-((p.x - s * .043) ** 2 + (p.z - mz - .024) ** 2) / .0004)
    arm0 = end - .03
    bm = grab(lambda k, c: k in flesh and (abs(c.x) > arm0 or (c.z > 1.36 + dz and abs(c.x) < .13 + dx * .4)), '', None)
    for v in bm.verts: smile(v.co)
    for f in bm.faces: f.material_index = 0
    ab = bm.copy(); lim = ua + .03                             # bare arms get a finer mesh, the face keeps its own
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if abs(mid(f).x) > lim], context='FACES'); bmesh.ops.delete(ab, geom=[f for f in ab.faces if abs(mid(f).x) <= lim], context='FACES')
    put('Skin', bm, [skin]); o = put('Arms', ab, [skin]); o.modifiers.new('U', 'SUBSURF').levels = 1; apply(o)
    # eyes: the dark shells become eyeballs with an iris; the lashes stay dark
    bm = grab(lambda k, c: k == 'eyes', '', None)
    seen, isl = set(), []
    for v in bm.verts:
        if v in seen: continue
        st, comp = [v], []; seen.add(v)
        while st:
            x = st.pop(); comp.append(x)
            for e in x.link_edges:
                y = e.other_vert(x)
                if y not in seen: seen.add(y); st.append(y)
        isl.append(comp)
    eyes = []; sink = .0016 if man else 0
    for c in isl:
        mn = Vector([min(v.co[a] for v in c) for a in range(3)]); mxx = Vector([max(v.co[a] for v in c) for a in range(3)]); sz = mxx - mn
        round_ = sz.y > .012 and sz.z > .016
        print('  eye part', len(c), [round(x, 4) for x in sz], [round(x, 4) for x in (mn + mxx) / 2], round_)
        if round_:
            for v in c: v.co.y += sink
            eyes.append(((mn + mxx) / 2 + Vector((0, sink, 0)), sz / 2))
        for f in {f for v in c for f in v.link_faces}: f.material_index = 0 if round_ else 1
    put('Eyes', bm, [white, lash])
    for c, r in eyes:
        for name, rad, m, push in (('Iris', .0062, iris, .0000), ('Pupil', .0031, pupil, .0005), ('Glint', .0011, white, .0009)):
            o = Vector((.0017, 0, .0022)) if name == 'Glint' else Vector()
            yy = -r.y * math.sqrt(max(0, 1 - (rad / r.x) ** 2 * .5))
            weigh(ball(name, c + o + Vector((0, yy + .0006 - push, 0)), (rad, .0014, rad), m, 18), on('Head'))
    # brows, turned a little so nobody looks cross
    bm = grab(lambda k, c: k == 'brow', '', None)
    for v in bm.verts:
        s = 1 if v.co.x > 0 else -1; u = abs(v.co.x) - .034; v.co.z += -u * .20 + .0022; v.co.y -= .0006
    for f in bm.faces: f.material_index = 0
    if not man: put('Brow', bm, [hair])
    else:                                                      # clean, slim brows drawn on the face
        zb = sum(v.co.z for v in bm.verts) / len(bm.verts); face = BVHTree.FromObject(next(o for o in parts if o.name.startswith('Skin')), bpy.context.evaluated_depsgraph_get())
        for s in (-1, 1):
            for k0, k1, r in ((0, 5, .0033), (3, 9, .0030), (7, 12, .0021)):
                pts = []
                for k in range(k0, k1 + 1):
                    u = k / 12; loc, n, _, _ = face.ray_cast(Vector((s * (.013 + .036 * u), -.4, zb + .0015 + .0040 * math.sin(u * math.pi) - .0030 * u)), Vector((0, 1, 0)))
                    if loc: pts.append(loc + Vector((0, -.0006, 0)))
                if len(pts) > 2: weigh(along('Brow', pts, r, hair, n=10, up=(0, -1, 0)), on('Head'))
    # ---- helmet
    bz = (1.748 if man else 1.706); hy = .012 if not man else .008; rx, ry, rz = (.104, .124, .094) if man else (.101, .121, .092)
    hc = Vector((0, hy, bz)); head_w = on('Head'); Tilt = Matrix.Rotation(-.17, 3, 'X'); Back = Tilt.inverted()   # worn level: low at the nape
    bm = grab(lambda k, c: k == 'hair' and not (P['base'] == 0 and abs(c.x) > .084 and c.z > 1.60) and not (P['base'] in (1, 4) and c.y < .004 and c.z < 1.735), '', None)
    for v in bm.verts:
        if v.co.y < 0 and v.co.z < mz + .04: smile(v.co)
        d = Back @ (v.co - hc); up_ = max(0, d.z)
        q = math.sqrt((d.x / rx) ** 2 + (d.y / ry) ** 2 + (up_ / rz) ** 2); lim = .90 + .10 * min(1, max(0, -d.z / .035))
        if d.z > -.035 and q > lim: v.co = hc + Tilt @ Vector((d.x * lim / q, d.y * lim / q, d.z * (lim / q if d.z > 0 else 1)))
    for f in bm.faces: f.material_index = 0
    put('Hair', bm, [hair])
    hr = [(hc + Vector((0, 0, math.sin(el) * rz)), (math.cos(el) * rx, 0, 0), (0, math.cos(el) * ry, 0)) for el in (0, .18, .4, .65, .9, 1.15, 1.38)]
    weigh(loft('Hat', hr, hat, n=36, cap=(False, True), sub=1, thick=-.0035, sq=2.1), head_w)
    bm = bmesh.new(); A = []
    for k in range(56):
        a = tau * k / 56; fr = max(0, -math.sin(a)) ** 2.2; w = .005 + .043 * fr; row = []
        c_, s_ = math.copysign(abs(math.cos(a)) ** (2 / 2.1), math.cos(a)), math.copysign(abs(math.sin(a)) ** (2 / 2.1), math.sin(a))
        p = hc + Vector((c_ * rx, s_ * ry, 0)); d = Vector((math.cos(a) / rx, math.sin(a) / ry, 0)).normalized()
        for t, z in ((0, .003), (.5, .0015), (1, -.003), (1.0, -.0065), (.5, -.0035), (0, -.003)): row.append(bm.verts.new(p + d * w * t + Vector((0, 0, z - .009 * fr * t))))
        A.append(row)
    for k in range(56):
        for j in range(6): bm.faces.new((A[k][j], A[(k + 1) % 56][j], A[(k + 1) % 56][(j + 1) % 6], A[k][(j + 1) % 6]))
    o = new('Brim', bm, hat); o.modifiers.new('U', 'SUBSURF').levels = 1; weigh(apply(o), head_w)
    for x, r in ((0, .0070), (-.026, .0046), (.026, .0046)):
        q = math.sqrt(max(0, 1 - (x / rx) ** 2)); pts = [hc + Vector((x, -math.cos(t) * ry * q, math.sin(t) * rz * q)) for t in [.35 + (math.pi - .70) * k / 12 for k in range(13)]]
        weigh(along('Ridge', pts, r, hat, n=10, up=(1, 0, 0)), head_w)
    for o in parts:
        if o.name.split('.')[0] in ('Hat', 'Brim', 'Ridge'):
            for v in o.data.vertices: v.co = hc + Tilt @ (v.co - hc)
    ez = J['Head'].z + (.083 if man else .099); ear = .090 if man else .084; eh = .049 if man else .046; ey = .014 if man else .019
    for s in (-1, 1):                                          # ear defenders clipped to the helmet: the cushion closes round the whole ear and rests on the head
        ec = Vector((0, ey, ez))
        def slab_(name, rows, m): return weigh(loft(name, [((s * x, ec.y, ec.z), (0, a * .039, 0), (0, 0, a * eh)) for x, a in rows], m, n=32, sq=2.5), head_w)
        slab_('Pad', [(.058, .86), (.063, .95), (.072, 1.0), (.084, 1.0), (.091, .95), (.094, .88)], cup)
        slab_('Cup', [(.093, .90), (.097, .97), (.106, .95), (.113, .84), (.118, .62), (.120, .34)], cupc)
        for yy in (-.012, .012): weigh(along('Arm', [ec + Vector((s * .1165, yy, -.004)), ec + Vector((s * .121, yy, .022)), ec + Vector((s * .119, yy, .044)), hc + Vector((s * (rx + .006), .010 + yy * .6, .012))], .0024, metal, n=8), head_w)
        bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); bmesh.ops.transform(bm, matrix=Matrix.Translation(hc + Vector((s * (rx + .001), .010, .012))) @ Matrix.Diagonal((.010, .026, .020, 1)), verts=bm.verts)
        o = new('Mount', bm, cup); m_ = o.modifiers.new('B', 'BEVEL'); m_.width = .003; m_.segments = 2; weigh(apply(o), head_w)
    if P['glasses'] and eyes:
        gm = mat('frame', P['glasses'], 0.35, 0.45); fy_ = min(c.y - r.y for c, r in eyes) - .013; gz = eyes[0][0].z - .002
        for s in (-1, 1):
            c = Vector((s * .0325, fy_, gz)); pts = []
            for k in range(25):
                a = tau * k / 24; ca, sa = math.cos(a), math.sin(a); ca = math.copysign(abs(ca) ** .72, ca); sa = math.copysign(abs(sa) ** .72, sa)
                pts.append(c + Vector((ca * .0235, max(0, ca * s) * .006, sa * .0170)))
            weigh(along('Rim', pts, .0016, gm, n=8, up=(0, 1, 0), caps=False, rounded=False), head_w)
            weigh(along('Temple', [c + Vector((s * .0235, .006, .006)), Vector((s * (ear - .012), -.020, gz + .006)), Vector((s * (ear - .006), .012, gz + .004))], .0016, gm, n=8), head_w)
        weigh(along('Bridge', [Vector((-.0090, fy_, gz + .003)), Vector((0, fy_ - .001, gz + .006)), Vector((.0090, fy_, gz + .003))], .0016, gm, n=8), head_w)
    # a slightly larger head reads better from across the hall
    piv = J['Head'].copy()
    for o in parts:
        gi = o.vertex_groups.get('Head')
        if not gi: continue
        if o.name.split('.')[0] in ('Shirt', 'Vest', 'Binding', 'Neckband', 'Hem', 'Zip', 'Arms'): continue
        for v in o.data.vertices:                              # by height, not by weight: lids and eyes must grow alike
            w = min(1, max(0, (v.co.z - piv.z + .045) / .075)); w = w * w * (3 - 2 * w) if abs(v.co.x) < .2 else 0
            if w: v.co = v.co.lerp(piv + (v.co - piv) * (1.15 if man else 1.09), w)
    bpy.data.objects.remove(body)
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts: o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]; bpy.ops.object.join()
    o = bpy.context.active_object; o.name = 'Engineer'
    bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL', limit=4); bpy.ops.object.vertex_group_normalize_all(group_select_mode='ALL', lock_active=False)
    o.parent = arm; md = o.modifiers.new('Armature', 'ARMATURE'); md.object = arm
    print('BUILT', i, len(o.data.vertices), 'verts', 'top', round(top, 3), [m.name for m in o.data.materials])
    return arm, o
make = make_person
PEOPLE = CREW

def work_action(arm):
    """hands busy at the height of a workbench, standing: for building servers"""
    ac = bpy.data.actions.new('Work_Armature'); arm.animation_data.action = ac
    idle = next(a for a in bpy.data.actions if a.name.startswith('Carry')); sc = bpy.context.scene
    base = {}
    arm.animation_data.action = idle; sc.frame_set(int(idle.frame_range[0]))
    for pb in arm.pose.bones: base[pb.name] = (pb.location.copy(), pb.rotation_quaternion.copy(), pb.scale.copy())
    st = next(a for a in bpy.data.actions if a.name.startswith('Idle')); arm.animation_data.action = st; sc.frame_set(int(st.frame_range[0]))
    for pb in arm.pose.bones:
        if any(k in pb.name for k in ('thigh', 'calf', 'foot', 'ball', 'pelvis', 'root')): base[pb.name] = (pb.location.copy(), pb.rotation_quaternion.copy(), pb.scale.copy())
    arm.animation_data.action = ac
    from mathutils import Quaternion, Euler
    for f in range(0, 61, 6):
        t = tau * f / 60
        for pb in arm.pose.bones:
            l, q, s = base[pb.name]; pb.rotation_mode = 'QUATERNION'; pb.location = l; pb.scale = s; e = None
            if pb.name in ('spine_02', 'spine_03'): e = (.10 + .02 * math.sin(t), 0, 0)
            if pb.name == 'neck_01': e = (.14, .03 * math.sin(t), 0)
            if pb.name == 'Head': e = (.16, .07 * math.sin(t), 0)
            if pb.name == 'lowerarm_l': e = (.16 * math.sin(2 * t), 0, .16 * math.cos(t))
            if pb.name == 'lowerarm_r': e = (.18 * math.sin(2 * t + 1.6), 0, .16 * math.sin(t))
            if pb.name in ('hand_l', 'hand_r'): e = (0, .30 * math.sin(3 * t + (1 if pb.name[-1] == 'l' else 0)), 0)
            pb.rotation_quaternion = q @ Euler(e).to_quaternion() if e else q
            for d in ('location', 'rotation_quaternion', 'scale'): pb.keyframe_insert(d, frame=f)
    return ac

if __name__ == '__main__' and not os.environ.get('ENG_LIB'):
    for i in range(len(CREW)):
        if len(ARGS) > 1 and i != int(ARGS[1]): continue
        arm, o = make_person(i)
        work_action(arm); arm.animation_data.action = None
        for ac in list(bpy.data.actions):
            ac.name = ac.name.replace('_Armature', '')
            tr = arm.animation_data.nla_tracks.new(); tr.name = ac.name; tr.strips.new(ac.name, 0, ac)
        bpy.context.scene.render.fps = 30
        bpy.ops.export_scene.gltf(filepath=PROJ + '/Art/engineers/crew%d.glb' % i, export_format='GLB', export_animations=True, export_nla_strips=True, export_yup=True)
        print('EXPORTED', i, [a.name for a in bpy.data.actions])
