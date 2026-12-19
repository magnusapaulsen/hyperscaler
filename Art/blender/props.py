"""Room props in the same bevelled, flat-colour style as the hardware.
blender -b --python props.py -- <project dir>
cm, Unreal axes. Wall props: front is +Y, back against y=0, origin bottom centre unless noted."""
import sys, os, math
proj = sys.argv[sys.argv.index('--') + 1]
sys.path.insert(0, os.path.join(proj, 'Art', 'blender'))
import bpy, lib
from lib import box, cyl, mat, tube, ring

out = os.path.join(proj, 'Art', 'out_props')
os.makedirs(out, exist_ok=True)
C = {
    'white': (0.78, 0.77, 0.73), 'red': (0.42, 0.06, 0.04), 'redD': (0.27, 0.035, 0.025), 'brass': (0.75, 0.55, 0.15),
    'steel': (0.45, 0.47, 0.50), 'steelD': (0.12, 0.13, 0.15), 'black': (0.02, 0.02, 0.025), 'blue': (0.06, 0.16, 0.48),
    'orange': (0.90, 0.33, 0.03), 'wood': (0.42, 0.24, 0.10), 'woodL': (0.58, 0.39, 0.19), 'card': (0.52, 0.35, 0.17),
    'tape': (0.72, 0.58, 0.34), 'yellow': (0.92, 0.60, 0.02), 'grey': (0.33, 0.35, 0.37), 'glass': (0.45, 0.68, 0.85),
    'chest': (0.58, 0.025, 0.02), 'green': (0.05, 0.30, 0.19), 'led': (0.1, 1.0, 0.2), 'cool': (0.15, 0.55, 1.0),
    'chrome': (0.80, 0.81, 0.83), 'chromeD': (0.34, 0.35, 0.37),
    'dc': (0.82, 0.85, 0.85), 'mat': (0.012, 0.105, 0.06), 'matG': (0.07, 0.26, 0.16), 'matL': (0.30, 0.55, 0.36), 'dcD': (0.30, 0.34, 0.35),
}
def M(k, m=0.0, r=0.55, e=0.0): return mat(k, C[k], m, r, e)
def B(size, loc, k, bv=0.8, m=0.0, r=0.55, e=0.0, rot=(0, 0, 0)):
    return box(size, loc, M(k, m, r, e), bevel=min(bv, min(size) * 0.3), rot=rot, segs=2)
def Y(rad, h, loc, k, axis='Z', m=0.0, r=0.55, e=0.0, bv=0.5):
    return cyl(rad, h, loc, M(k, m, r, e), axis=axis, bevel=min(bv, rad * 0.3, h * 0.3), segs=28)

props = {}
def prop(f): props[f.__name__] = f; return f

@prop
def Door():
    W, H = 90, 206
    for s in (-1, 1): B((9, 6, H + 9), (s * (W / 2 + 4.5), 3, (H + 9) / 2), 'white')
    B((W + 18, 6, 9), (0, 3, H + 4.5), 'white')
    B((W, 4, H), (0, 3.5, H / 2), 'red', 1.0)
    for x in (-21, 21):
        for z, h in ((48, 62), (132, 82), (188, 16)):
            B((31, 1.6, h), (x, 5.8, z), 'redD', 0.7)
            B((24, 1.6, h - 7), (x, 6.6, z), 'red', 0.7)
    Y(2.6, 1.2, (-36, 6.0, 100), 'brass', 'Y', 1, 0.3)
    Y(1.0, 5, (-36, 8.5, 100), 'brass', 'Y', 1, 0.3)
    B((13, 2, 2.4), (-31, 11, 100), 'brass', 0.7, 1, 0.3)
    Y(1.7, 1.2, (-36, 6.0, 114), 'brass', 'Y', 1, 0.3)
    for z in (30, 103, 176): Y(1.3, 10, (W / 2, 6, z), 'brass', 'Z', 1, 0.3)

@prop
def OfficeDoor():
    W, H = 90, 206
    for s in (-1, 1): B((8, 6, H + 8), (s * (W / 2 + 4), 3, (H + 8) / 2), 'steelD')
    B((W + 16, 6, 8), (0, 3, H + 4), 'steelD')
    B((W, 4, H), (0, 3.5, H / 2), 'blue', 1.0, 0.3)
    B((60, 1.6, 72), (0, 5.8, 152), 'steelD', 0.7, 0.6)
    B((52, 1.6, 64), (0, 6.6, 152), 'glass', 0.5, 0, 0.15, 1.2)
    B((70, 1.2, 24), (0, 5.8, 22), 'steel', 0.5, 0.9, 0.35)
    Y(2.6, 1.2, (-36, 6.0, 100), 'steel', 'Y', 1, 0.3)
    Y(1.0, 5, (-36, 8.5, 100), 'steel', 'Y', 1, 0.3)
    B((13, 2, 2.4), (-31, 11, 100), 'steel', 0.7, 1, 0.3)

def roller(W, H):
    B((W, 3, H), (0, 2, H / 2), 'steelD', 0.3, 0.5)
    n = int((H - 12) / 11)
    for i in range(n):
        cyl(5.6, W - 6, (0, 3.2, 12 + i * 11 + 5), M('steel', 0.75, 0.42), axis='X', bevel=0, segs=12)
    B((W, 9, 12), (0, 5, 6), 'yellow', 1.2, 0.2)
    for i in range(int(W / 40)):
        B((13, 1, 12), (-W / 2 + 25 + i * 40, 10, 6), 'black', 0.2, rot=(0, 35, 0))
    B((26, 4, 4), (0, 11, 26), 'black', 1, 0.6, 0.4)
    for s in (-1, 1):
        B((12, 15, H), (s * (W / 2 + 6), 7.5, H / 2), 'grey', 1, 0.6, 0.45)
        for z in range(30, int(H), 60): Y(2, 2, (s * (W / 2 + 6), 15.5, z), 'steelD', 'Y', 0.9, 0.4)
    B((W + 34, 34, 40), (0, 17, H + 20), 'grey', 3, 0.6, 0.45)
    Y(13, 6, (W / 2 + 20, 17, H + 20), 'orange', 'X', 0.3, 0.4)

@prop
def RollerSmall(): roller(272, 218)
@prop
def RollerLarge(): roller(410, 392)

def shelving(L, bays, D=52):
    """boards with top surfaces at 105 and 203, origin bottom centre"""
    step = L / bays
    for k in range(bays + 1):
        x = -L / 2 + k * step
        x = max(-L / 2 + 2.5, min(L / 2 - 2.5, x))
        for y in (-D / 2 + 2.5, D / 2 - 2.5):
            B((5, 5, 214), (x, y, 107), 'blue', 0.7, 0.6, 0.4)
            B((11, 11, 2), (x, y, 1), 'steelD', 0.5, 0.7, 0.5)
            for z in range(18, 210, 14):
                B((1.6, 5.6, 4), (x, y, z), 'black', 0.3)
        for z in (30, 155): B((3, D - 6, 3), (x, 0, z), 'blue', 0.6, 0.6, 0.4)
    for top in (105, 203):
        for y in (-D / 2 + 2, D / 2 - 2):
            B((L, 4, 9), (0, y, top - 6.5), 'orange', 1, 0.5, 0.4)
        n = int(L / 17.5)
        for i in range(n):
            B((L / n - 1.2, D - 7, 4), (-L / 2 + (i + 0.5) * L / n, 0, top - 2), 'woodL', 0.7, 0, 0.75)

@prop
def ShelfGarage(): shelving(280, 3, 50)
@prop
def ShelfRow(): shelving(830, 3, 52)

def carton(x, y, z, w, d, h):
    B((w, d, h), (x, y, z + h / 2), 'card', 1.2, 0, 0.9)
    B((w + 0.5, 7, 0.6), (x, y, z + h), 'tape', 0.2)
    for s in (-1, 1): B((0.6, 7, 14), (x + s * w / 2, y, z + h - 7), 'tape', 0.2)
    B((16, 0.6, 10), (x, y + d / 2, z + h * 0.55), 'white', 0.2)

@prop
def PalletRack():
    """one 90 cm bay; left upright at x=-45"""
    for x in (-45, 45):
        for y in (-27, 27): B((6, 6, 300), (x, y, 150), 'blue', 0.8, 0.6, 0.4)
        for z in range(25, 290, 55): B((3, 50, 3), (x, 0, z), 'blue', 0.6, 0.6, 0.4)
    for lv in range(3):
        z = 40 + lv * 100
        for y in (-28, 28): B((90, 5, 10), (0, y, z), 'orange', 1, 0.5, 0.4)
        for x in (-28, 0, 28): B((20, 58, 3), (x, 0, z + 5.5), 'woodL', 0.6, 0, 0.8)
        carton(0, 0, z + 7, 72, 50, 48 if lv != 1 else 58)

@prop
def Pallet():
    for k in range(-2, 3): B((120, 17, 2.6), (0, k * 25, 14), 'woodL', 0.6, 0, 0.9)
    for k in (-1, 0, 1):
        for j in (-1, 0, 1): B((15, 17, 10), (k * 50, j * 50, 7.5), 'wood', 0.8, 0, 0.9)
        B((15, 117, 2.5), (k * 50, 0, 1.25), 'woodL', 0.6, 0, 0.9)
    for t in range(2):
        for q in range(4):
            carton(29 if q % 2 else -29, 29 if q // 2 else -29, 15.5 + t * 45, 55, 55, 44)

@prop
def Boxes():
    carton(0, 0, 0, 62, 50, 36); carton(4, 2, 37, 54, 46, 32); carton(-3, -2, 70, 44, 40, 28)

@prop
def Breaker():
    """origin centre of the cabinet; front is -Y"""
    W, D, H = 46, 12, 72
    B((W, D, H), (0, 0, 0), 'grey', 1.5, 0.6, 0.45)
    B((W - 6, 2, H - 8), (0, -D / 2 - 0.2, 0), 'steelD', 0.6, 0.4, 0.6)
    B((12, 2, 8), (0, -D / 2 - 1.6, 23), 'black', 0.5)
    B((8, 1.4, 4.5), (0, -D / 2 - 2.6, 23), 'red', 0.5, 0, 0.4)
    for row in range(6):
        for s in (-1, 1):
            z = 9 - row * 7
            B((13, 2.4, 5.6), (s * 9, -D / 2 - 1.8, z), 'black', 0.6)
            B((4.6, 3.4, 3.6), (s * 9 + s * 2.6, -D / 2 - 3.6, z), 'white', 0.6, 0, 0.4)
    Y(1.6, 1.4, (15, -D / 2 - 1.6, 27), 'led', 'Y', 0, 0.3, 5)
    # open door, hinged on the left
    a = math.radians(115)
    cx, cy = -W / 2 - math.cos(a) * -W / 2, -D / 2 + math.sin(a) * -W / 2
    B((W, 2, H), (cx, cy, 0), 'grey', 0.8, 0.6, 0.45, rot=(0, 0, -115))
    for z in (-24, 24): Y(1.5, 10, (-W / 2, -D / 2, z), 'steel', 'Z', 0.9, 0.35)
    for x in (-10, 10):
        Y(3.2, 95, (x, 0, H / 2 + 47), 'steel', 'Z', 0.9, 0.35)
        Y(4.4, 4, (x, 0, H / 2 + 2), 'steelD', 'Z', 0.9, 0.4)
    B((15, 1, 13), (0, -D / 2 - 1.5, -28), 'yellow', 0.3)
    B((2.6, 1.6, 9), (0, -D / 2 - 2, -28), 'black', 0.3, rot=(0, 18, 0))

@prop
def Bench():
    """origin on the work surface, centre"""
    for i in range(5): B((220, 13.6, 5), (0, -28 + i * 14, -2), 'wood', 0.9, 0, 0.6)
    for sx in (-1, 1):
        for sy in (-1, 1):
            B((7, 7, 84), (sx * 104, sy * 30, -46.5), 'steelD', 1, 0.8, 0.45)
            B((11, 11, 2.5), (sx * 104, sy * 30, -88), 'black', 0.6)
        B((5, 56, 6), (sx * 104, 0, -10), 'steelD', 0.8, 0.8, 0.45)
    for sy in (-1, 1): B((206, 5, 8), (0, sy * 30, -10), 'steelD', 0.8, 0.8, 0.45)
    for i in range(4): B((202, 14, 3), (0, -23 + i * 15.3, -62), 'woodL', 0.6, 0, 0.75)
    # self-healing cutting mat with a printed grid
    W, D, T = 112, 56, 0.6
    B((W, D, T), (0, 0, 0.5 + T / 2), 'mat', 0.25, 0, 0.9)
    z = 0.5 + T + 0.04
    for i in range(-10, 11):
        major = i % 5 == 0
        B((0.32 if major else 0.16, D - 8, 0.08), (i * 5, 0, z), 'matL' if major else 'matG', 0, 0, 0.9)
    for j in range(-4, 5):
        major = j % 4 == 0
        B((W - 10, 0.32 if major else 0.16, 0.08), (0, j * 5.5, z), 'matL' if major else 'matG', 0, 0, 0.9)
    for s_ in (-1, 1):
        B((W - 6, 0.45, 0.08), (0, s_ * (D / 2 - 2.6), z), 'matL', 0, 0, 0.9)
        B((0.45, D - 5.2, 0.08), (s_ * (W / 2 - 3.6), 0, z), 'matL', 0, 0, 0.9)

@prop
def BenchDC():
    """the datacenter workbench: white powder coat and steel, no wood; origin on the work surface, centre"""
    B((220, 70, 5), (0, 0, -2), 'dc', 1.2, 0.2, 0.35)
    for sx in (-1, 1):
        for sy in (-1, 1):
            B((7, 7, 84), (sx * 104, sy * 30, -46.5), 'steel', 1, 0.9, 0.3)
            B((11, 11, 2.5), (sx * 104, sy * 30, -88), 'dcD', 0.6)
        B((5, 56, 6), (sx * 104, 0, -10), 'steel', 0.8, 0.9, 0.3)
    for sy in (-1, 1): B((206, 5, 8), (0, sy * 30, -10), 'steel', 0.8, 0.9, 0.3)
    B((202, 60, 3), (0, 0, -62), 'steel', 0.8, 0.9, 0.32)
    W, D, T = 112, 56, 0.6
    B((W, D, T), (0, 0, 0.5 + T / 2), 'dcD', 0.25, 0, 0.9)
    z = 0.5 + T + 0.04
    for i in range(-10, 11):
        B((0.32 if i % 5 == 0 else 0.16, D - 8, 0.08), (i * 5, 0, z), 'white', 0, 0, 0.9)
    for j in range(-4, 5):
        B((W - 10, 0.32 if j % 4 == 0 else 0.16, 0.08), (0, j * 5.5, z), 'white', 0, 0, 0.9)

@prop
def Desk():
    """origin on the desk top, centre"""
    B((140, 60, 4), (0, 0, -2), 'woodL', 1.4, 0, 0.6)
    for sx in (-1, 1):
        for sy in (-1, 1): B((5, 5, 70), (sx * 65, sy * 25, -39), 'steelD', 0.9, 0.8, 0.45)
        B((5, 55, 5), (sx * 65, 0, -68), 'steelD', 0.7, 0.8, 0.45)
    B((126, 3, 24), (0, -26, -16), 'steelD', 0.8, 0.8, 0.45)

@prop
def Chair():
    B((48, 46, 9), (0, 0, 48), 'black', 3.5, 0, 0.8)
    B((45, 9, 58), (0, 25, 88), 'black', 3.5, 0, 0.8)
    B((8, 4, 30), (0, 25, 56), 'steelD', 1, 0.8, 0.4)
    for s in (-1, 1):
        B((5, 30, 4), (s * 28, 2, 66), 'black', 1.5, 0, 0.7)
        B((4, 5, 18), (s * 28, 8, 56), 'steelD', 1, 0.8, 0.4)
    Y(3.5, 36, (0, 0, 26), 'steel', 'Z', 1, 0.3)
    for k in range(5):
        a = k * math.tau / 5
        B((32, 5, 4.5), (15 * math.cos(a), 15 * math.sin(a), 10), 'steelD', 1.5, 0.5, 0.5, rot=(0, 0, math.degrees(a)))
        Y(4, 4.5, (29 * math.cos(a), 29 * math.sin(a), 4), 'black', 'X', 0, 0.8, bv=1)

@prop
def ToolChest():
    B((82, 46, 80), (0, 0, 50), 'chest', 2.5, 0.5, 0.35)
    B((84, 48, 4), (0, 0, 92), 'black', 1.2, 0, 0.85)
    for k in range(4):
        z = 24 + k * 18.5
        B((75, 2.4, 16), (0, -23.6, z), 'chest', 1, 0.6, 0.28)
        B((44, 3.6, 2.6), (0, -25.8, z + 4), 'steel', 0.9, 1, 0.25)
    for sx in (-1, 1):
        for sy in (-1, 1): Y(5.5, 5, (sx * 34, sy * 17, 5.5), 'black', 'X', 0, 0.85, bv=1.5)

@prop
def WaterHeater():
    Y(28, 152, (0, 0, 84), 'white', 'Z', 0.3, 0.35, bv=6)
    for z in (38, 130): ring(28.8, 27, 3, (0, 0, z), M('steel', 0.9, 0.35))
    for k in range(3):
        a = k * math.tau / 3
        B((6, 6, 10), (20 * math.cos(a), 20 * math.sin(a), 5), 'steelD', 1)
    Y(4.5, 122, (0, 0, 220), 'brass', 'Z', 0.9, 0.4)
    Y(2.6, 40, (15, 0, 178), 'steel', 'Z', 0.9, 0.3)
    Y(6, 2.5, (15, 0, 186), 'red', 'Z', 0.3, 0.4)
    B((15, 7, 25), (0, -29.5, 56), 'black', 1.5)
    Y(4.5, 3, (0, -34, 60), 'red', 'Y', 0, 0.4)

@prop
def Lamp():
    Y(9, 2.4, (0, 0, 1.2), 'black', 'Z', 0.6, 0.4)
    tube([(0, 0, 2), (0, -3, 30), (2, 2, 46), (7, 8, 50)], 1.3, M('black', 0.6, 0.4))
    cyl(12, 13, (9, 10, 45), M('green', 0.5, 0.35), bevel=0.6, segs=28, r2=5.5)
    Y(9.5, 1.2, (9, 10, 38.2), 'yellow', 'Z', 0, 0.3, 6)

def tire(cx, cy, z0, turn):
    """a car tyre lying flat, with a five spoke rim"""
    import bmesh
    W = 20
    prof = [(18.5, 1.5), (21, 0.3), (26, 0), (29.5, 1.2), (31.2, 4), (31.6, 7), (31.6, 13), (31.2, 16), (29.5, 18.8), (26, 20), (21, 19.7), (18.5, 18.5), (17.8, 14), (17.8, 6)]
    bm = bmesh.new()
    n = 56
    rows = [[bm.verts.new((cx + r * math.cos(k * math.tau / n), cy + r * math.sin(k * math.tau / n), z0 + z)) for r, z in prof] for k in range(n)]
    for k in range(n):
        for j in range(len(prof)):
            a, b = rows[k], rows[(k + 1) % n]
            bm.faces.new((a[j], b[j], b[(j + 1) % len(prof)], a[(j + 1) % len(prof)]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new('tyre'); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new('tyre', me); bpy.context.collection.objects.link(o)
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    lib._finish(o, M('black', 0, 0.9), 0)
    # tread blocks, two staggered rows
    for k in range(30):
        for row, z in enumerate((6.6, 13.4)):
            a = (k + 0.5 * row) * math.tau / 30
            B((1.6, 4.2, 5.6), (cx + 31.9 * math.cos(a), cy + 31.9 * math.sin(a), z0 + z), 'black', 0.35, 0, 0.95, rot=(0, 0, math.degrees(a)))
    ring(18.2, 16.2, 16, (cx, cy, z0 + 10), M('steel', 0.9, 0.3))
    Y(16.4, 3, (cx, cy, z0 + 7), 'steelD', 'Z', 0.8, 0.5)
    for k in range(5):
        a = turn + k * math.tau / 5
        B((13, 4.2, 3.4), (cx + 10.5 * math.cos(a), cy + 10.5 * math.sin(a), z0 + 15.6), 'steel', 0.9, 0.9, 0.28, rot=(0, 0, math.degrees(a)))
    Y(6, 6, (cx, cy, z0 + 15), 'steel', 'Z', 0.9, 0.28)
    Y(3, 1.2, (cx, cy, z0 + 18.4), 'steelD', 'Z', 0.8, 0.4)

@prop
def Tires():
    for i, (x, y) in enumerate(((0, 0), (3.5, -2), (-1.5, 3))):
        tire(x, y, i * 20.2, i * 0.5)

@prop
def PaintCan():
    Y(10, 22, (0, 0, 11), 'steel', 'Z', 0.9, 0.35)
    Y(10.4, 13, (0, 0, 10), 'blue', 'Z', 0, 0.5)
    Y(8.6, 1.6, (0, 0, 22.3), 'steelD', 'Z', 0.9, 0.4)
    tube([(-10.5, 0, 17), (-9, 0, 29), (0, 0, 33), (9, 0, 29), (10.5, 0, 17)], 0.5, M('steelD', 0.9, 0.4))

@prop
def Window():
    """wall window, origin bottom centre of the frame"""
    W, H = 160, 100
    B((W, 3, H), (0, 1.5, H / 2), 'white', 0.8)
    B((W - 14, 2, 46), (0, 3, 70), 'glass', 0.4, 0, 0.1, 2.8)
    B((W - 14, 2, 41), (0, 3, 27.5), 'green', 0.4, 0, 0.1, 1.6)
    B((5, 5, H - 8), (0, 4, H / 2), 'white', 0.8)
    B((W - 10, 5, 4), (0, 4, H / 2), 'white', 0.8)
    B((W + 12, 17, 5), (0, 8.5, -2), 'white', 1.2)

@prop
def Extinguisher():
    Y(8.5, 50, (0, 0, 27), 'chest', 'Z', 0.4, 0.3, bv=3)
    Y(3, 8, (0, 0, 56), 'steel', 'Z', 0.9, 0.3)
    B((16, 3, 2.4), (5, 0, 62), 'black', 0.8)
    B((13, 3, 2.4), (4, 0, 56), 'black', 0.8)
    tube([(-2, 0, 57), (-13, 0, 52), (-13, 0, 32), (-11, 0, 18)], 1.5, M('black', 0, 0.8))
    B((10, 1, 16), (0, -8.6, 32), 'white', 0.3)

@prop
def Forklift():
    """forks point -X"""
    B((150, 110, 62), (20, 0, 58), 'yellow', 6, 0.4, 0.4)
    B((52, 114, 98), (82, 0, 76), 'steelD', 10, 0.5, 0.5)
    for sx in (-48, 70):
        for s in (-1, 1):
            Y(28, 26, (sx, s * 61, 28), 'black', 'Y', 0, 0.9, bv=6)
            Y(14, 29, (sx, s * 61, 28), 'steel', 'Y', 0.9, 0.35)
    for x in (-42, 58):
        for s in (-1, 1): B((7, 7, 138), (x, s * 48, 156), 'black', 2, 0.5, 0.5)
    B((114, 110, 7), (8, 0, 228), 'black', 2.5, 0.5, 0.5)
    B((46, 48, 14), (30, 0, 100), 'black', 4, 0, 0.8)
    B((12, 46, 48), (54, 0, 128), 'black', 4, 0, 0.8)
    Y(2.5, 42, (-20, 0, 110), 'steelD', 'Z', 0.8, 0.4)
    ring(16, 13, 3, (-20, 0, 133), M('black', 0, 0.7))
    for s in (-1, 1):
        B((13, 11, 274), (-103, s * 38, 141), 'steelD', 2, 0.8, 0.4)
        B((8, 13, 60), (-116, s * 28, 43), 'steel', 1.5, 0.9, 0.35)
        B((112, 13, 6), (-172, s * 28, 16), 'steel', 2, 0.9, 0.35)
        Y(3.5, 150, (-93, s * 16, 100), 'steel', 'Z', 1, 0.2)
    for z in (40, 150, 272): B((12, 88, 10), (-103, 0, z), 'steelD', 2, 0.8, 0.4)
    Y(7, 15, (8, 0, 240), 'orange', 'Z', 0, 0.3, 8, bv=3)

@prop
def CRAH():
    """datacenter cooling unit, front +Y"""
    W, D, H = 240, 90, 230
    B((W, D, H), (0, D / 2, H / 2), 'dc', 2.5, 0.2, 0.45)
    for x in (-80, 0, 80):
        B((72, 2.5, 130), (x, D + 0.6, 80), 'dcD', 1, 0.4, 0.5)
        for i in range(13): B((66, 3.6, 3.5), (x, D + 1.6, 25 + i * 9.2), 'steel', 0.8, 0.7, 0.4, rot=(28, 0, 0))
    B((46, 3, 30), (0, D + 0.8, 190), 'black', 1.2)
    B((36, 2, 20), (0, D + 2, 190), 'cool', 0.5, 0, 0.3, 3)
    B((W, D, 8), (0, D / 2, 4), 'dcD', 1.5, 0.4, 0.5)

@prop
def AisleDoor():
    """end of a hot aisle, spans 150 along X, faces +Y"""
    W, H = 150, 236
    for s in (-1, 1): B((10, 10, H), (s * (W / 2 - 5), 0, H / 2), 'dcD', 1.5, 0.7, 0.4)
    B((W, 10, 26), (0, 0, H - 13), 'dcD', 1.5, 0.7, 0.4)
    B((92, 2, 14), (0, 5.6, H - 13), 'orange', 0.6, 0, 0.4, 2.5)
    for s in (-1, 1):
        x = s * 32.5
        B((64, 5, 208), (x, 0, 105), 'dc', 1.5, 0.5, 0.35)
        B((48, 6, 120), (x, 0, 140), 'dcD', 1, 0.5, 0.5)
        B((42, 7, 114), (x, 0, 140), 'glass', 0.8, 0, 0.1, 1.0)
        for sy in (-1, 1): B((3, 3.5, 44), (s * 7, sy * 4.6, 102), 'black', 1, 0.6, 0.35)

@prop
def Busway():
    """100 cm of overhead power busway with one orange tap box hanging from it; origin = bottom of tap box"""
    B((72, 14, 16), (0, 0, 42), 'steel', 1.5, 0.8, 0.35)
    for s in (-1, 1): Y(1.2, 130, (s * 30, 0, 115), 'steelD', 'Z', 0.8, 0.4)
    B((26, 22, 34), (0, 0, 17), 'orange', 2.5, 0.3, 0.4)
    Y(7, 5, (0, 0, -1.5), 'black', 'Z', 0.3, 0.5, bv=1.2)

def nema(y, z, x):
    """one US socket facing +X at (x, y, z): rounded face, two blade slots and the ground hole"""
    Y(2.75, 0.9, (x, y, z), 'white', 'X', 0, 0.35, bv=0.3)
    B((0.5, 0.5, 1.9), (x + 0.35, y - 1.05, z + 0.55), 'black', 0.08)
    B((0.5, 0.5, 1.5), (x + 0.35, y + 1.05, z + 0.55), 'black', 0.08)
    Y(0.55, 0.5, (x + 0.35, y, z - 1.35), 'black', 'X', 0, 0.5, bv=0.05)

@prop
def Pedestal():
    """floor power post; four sockets face +X"""
    B((34, 34, 4), (0, 0, 2), 'steelD', 1.2, 0.5, 0.5)
    B((24, 24, 80), (0, 0, 44), 'yellow', 3, 0.3, 0.45)
    B((2, 20, 46), (12.2, 0, 48), 'grey', 0.6, 0.3, 0.5)
    for y in (-5, 5):
        for z in (42, 56): nema(y, z, 13.4)
    B((28, 28, 5), (0, 0, 86), 'steelD', 2, 0.5, 0.45)

@prop
def Outlet():
    """one socket of a wall outlet, on its own piece of plate; faces +X, origin centre on the wall. The game puts several side by side"""
    B((1.6, 7.6, 12.5), (0.8, 0, 0), 'white', 0.5, 0, 0.45)
    nema(0, -0.6, 1.8)

@prop
def Router():
    """home router on the wall; faces +X, origin centre on the wall. Eight LAN ports in a row along the front, at z=-3.5"""
    B((5.5, 34, 15), (2.75, 0, 0), 'steelD', 1.6, 0, 0.6)
    for y in (-15, -5, 5, 15):
        Y(0.75, 19, (3.2, y, 16), 'black', 'Z', 0, 0.6, bv=0.3)
        Y(1.1, 2.4, (3.2, y, 8), 'black', 'Z', 0, 0.6, bv=0.3)
    for i in range(8):
        y = -12.95 + i * 3.7
        B((0.8, 2.6, 2.4), (5.6, y, -3.5), 'yellow', 0.15)
        B((0.9, 1.9, 1.6), (5.75, y, -3.6), 'black', 0.08)
        B((0.4, 0.9, 0.5), (5.65, y, -0.9), 'led', 0.1, 0, 0.3, 4)
    for i in range(5): B((0.4, 1.6, 0.6), (5.55, -8 + i * 4, 4.2), 'led', 0.1, 0, 0.3, 4)
    tube([(2.5, 17, -2), (2.5, 23, -8), (1.0, 25, -26), (0.8, 25, -44)], 0.55, M('white', 0, 0.6))
    B((1.6, 7, 10), (0.8, 25, -48), 'white', 0.5)

@prop
def NetSwitch():
    """wall-mounted 16-port switch; faces +X, origin centre on the wall. Two rows of eight ports at z=+2 and z=-2.6"""
    B((12, 48, 15), (6, 0, 0), 'grey', 1.2, 0, 0.6)
    B((1.0, 44, 11.5), (12.2, 0, -0.3), 'steelD', 0.5, 0, 0.6)
    for r, z in enumerate((2.0, -2.6)):
        for i in range(8):
            y = -16.8 + i * 4.8
            B((0.8, 3.2, 2.8), (12.9, y, z), 'steel', 0.15, 0.8, 0.4)
            B((0.9, 2.4, 1.9), (13.05, y, z - 0.1), 'black', 0.08)
            B((0.5, 0.8, 0.45), (12.95, y, z + 1.95), 'led', 0.1, 0, 0.3, 4)
    for s in (-1, 1): B((2.4, 3, 19), (1.2, s * 25, 0), 'steelD', 0.5, 0.5, 0.5)
    tube([(5, 0, 7.5), (5, 0, 24), (2, 0, 34), (1, 0, 70)], 0.7, M('yellow', 0, 0.6))

@prop
def BoxFan():
    """box fan; front +X, origin bottom centre. Blades are a separate mesh with its hub at (0, 0, 28)"""
    W, D = 50, 13
    for s in (-1, 1):
        B((D, 4, 50), (0, s * (W / 2 - 2), 28), 'white', 1.4, 0, 0.5)
        B((D + 9, 6, 3.5), (0, s * 17, 1.75), 'grey', 1.0, 0, 0.6)
    for z in (5, 51): B((D, W, 4), (0, 0, z), 'white', 1.4, 0, 0.5)
    for x in (-5.6, 5.6):
        for r in (7, 13, 19):
            n = 40
            pts = [(x, math.cos(i / n * 2 * math.pi) * r, 28 + math.sin(i / n * 2 * math.pi) * r) for i in range(n + 1)]
            tube(pts, 0.28, M('steel', 0.8, 0.35))
        for k in range(8):
            a = k / 8 * 2 * math.pi
            tube([(x, math.cos(a) * 4, 28 + math.sin(a) * 4), (x, math.cos(a) * 22.5, 28 + math.sin(a) * 22.5)], 0.28, M('steel', 0.8, 0.35))
    Y(5.5, 6, (-3.5, 0, 28), 'grey', 'X', 0, 0.5)
    Y(2.6, 2.2, (0, 17, 53.6), 'blue', 'Z', 0, 0.4)

@prop
def FanBlades():
    """spins around X; origin at the hub"""
    Y(4.6, 5, (0, 0, 0), 'blue', 'X', 0, 0.4)
    for k in range(5):
        a = k / 5 * 360
        ra = math.radians(a)
        B((1.2, 16.5, 8.5), (0, -math.sin(ra) * 12, math.cos(ra) * 12), 'blue', 0.5, 0, 0.4, rot=(a + 90, 0, 0))

@prop
def WindowAC():
    """window air conditioner; room side is +X, x=0 is the window, origin bottom centre"""
    W, H, D = 58, 38, 24
    B((D, W, H), (D / 2, 0, H / 2), 'white', 2.0, 0, 0.5)
    B((1.2, 39, H - 7), (D + 0.3, -7, H / 2), 'grey', 0.4, 0, 0.6)
    for i in range(9): B((1.8, 37, 1.3), (D + 0.9, -7, 6.5 + i * 3.1), 'white', 0.3, 0, 0.5)
    B((1.2, 13, H - 7), (D + 0.3, 20.5, H / 2), 'steelD', 0.4, 0, 0.5)
    B((1.2, 9.5, 5.5), (D + 0.9, 20.5, 28), 'cool', 0.3, 0, 0.3, 2.5)
    for z in (10, 18): Y(2.5, 2.4, (D + 1.6, 20.5, z), 'grey', 'X', 0, 0.4)
    for s in (-1, 1): B((2.5, 49, H), (1.25, s * (W / 2 + 24.5), H / 2), 'dc', 0.6, 0, 0.6)
    for s in (-1, 1):
        for i in range(8): B((1.2, 1.4, H - 5), (2.9, s * (W / 2 + 4 + i * 5.7), H / 2), 'white', 0.3, 0, 0.6)

@prop
def Thermometer():
    """big wall thermometer; faces +X, origin centre on the wall. The game draws the red column from z=-19 upward"""
    B((2.2, 17, 62), (1.1, 0, 0), 'woodL', 1.2, 0, 0.7)
    B((0.6, 13.5, 57), (2.4, 0, 0), 'white', 0.3, 0, 0.5)
    B((0.5, 3.4, 45), (2.85, -2.6, 3), 'glass', 0.2, 0, 0.2)
    Y(4.0, 1.4, (3.2, -2.6, -22), 'chest', 'X', 0, 0.25)
    for i in range(9):
        z = -15 + i * 5
        k = 'chest' if i >= 6 else 'orange' if i >= 4 else 'black'
        B((0.5, 5 if i % 2 == 0 else 3.2, 0.7), (2.95, 2.9, z), k, 0.1)

@prop
def DrumFan():
    """big industrial fan on a wheeled stand; front +X, origin bottom centre"""
    R_, Z = 44, 58
    ringpts = lambda x, r: [(x, math.cos(i / 48 * 2 * math.pi) * r, Z + math.sin(i / 48 * 2 * math.pi) * r) for i in range(49)]
    for x in (-13, -6, 0, 6, 13): tube(ringpts(x, R_), 2.6, M('yellow', 0.2, 0.5))
    for x in (-15.5, 15.5):
        for r in (11, 21, 31, 41): tube(ringpts(x, r), 0.5, M('steelD', 0.8, 0.4))
        for k in range(12):
            a = k / 12 * 2 * math.pi
            tube([(x, math.cos(a) * 6, Z + math.sin(a) * 6), (x, math.cos(a) * 43, Z + math.sin(a) * 43)], 0.5, M('steelD', 0.8, 0.4))
    Y(9, 16, (-8, 0, Z), 'grey', 'X', 0.4, 0.45)
    for s in (-1, 1):
        B((6, 5, Z), (0, s * 49, Z / 2 + 4), 'black', 1.0, 0.3, 0.5)
        B((48, 6, 5), (0, s * 49, 10), 'black', 1.0, 0.3, 0.5)
        Y(5.5, 6, (0, s * 48.5, Z), 'grey', 'Y', 0.4, 0.4)
        for x in (-19, 19): Y(5, 4.5, (x, s * 49, 5), 'grey', 'Y', 0, 0.7)

@prop
def DrumBlades():
    """the part of the drum fan that turns; origin on its axis"""
    Y(8, 9, (5, 0, 0), 'grey', 'X', 0.4, 0.45)
    for k in range(4):
        a = k * 90 + 20
        ra = math.radians(a)
        B((2, 34, 15), (6, -math.sin(ra) * 22, math.cos(ra) * 22), 'steel', 0.6, 0.7, 0.35, rot=(a + 90, 0, 0))

@prop
def FloorAC():
    """standing industrial air conditioner; front +X, origin bottom centre"""
    W, D, H = 74, 58, 168
    B((D, W, H - 10), (0, 0, H / 2 + 5), 'dc', 2.5, 0.1, 0.5)
    B((D - 6, W - 6, 10), (0, 0, 5), 'steelD', 1.5, 0.3, 0.6)
    B((1.5, W - 14, 62), (D / 2 + 0.5, 0, 56), 'dcD', 0.5, 0.2, 0.6)
    for i in range(12): B((2.4, W - 18, 1.8), (D / 2 + 1.2, 0, 31 + i * 4.6), 'dc', 0.4, 0, 0.5)
    B((1.5, 32, 20), (D / 2 + 0.6, -10, 137), 'black', 0.5, 0.2, 0.3)
    B((1.2, 25, 11), (D / 2 + 1.4, -10, 137), 'cool', 0.3, 0, 0.3, 3.0)
    for z in (131, 143): Y(3.2, 2.6, (D / 2 + 1.6, 21, z), 'grey', 'X', 0, 0.4)
    for s in (-1, 1):
        for i in range(10): B((D - 16, 1.8, 2), (0, s * (W / 2 + 0.6), 96 + i * 5), 'dcD', 0.3, 0, 0.6)
    Y(15, 34, (-8, 0, H + 14), 'steel', 'Z', 0.7, 0.35)
    for z in range(3): Y(16.5, 2.4, (-8, 0, H + 5 + z * 10), 'steelD', 'Z', 0.6, 0.4)

C.update({'skin': (0.72, 0.45, 0.32), 'vest': (0.95, 0.42, 0.02), 'hivis': (0.80, 0.95, 0.10), 'denim': (0.07, 0.12, 0.26), 'shirt': (0.16, 0.19, 0.24), 'hair': (0.06, 0.035, 0.02)})

@prop
def TechBody():
    """technician without arms or legs; faces +X, origin on the floor between the feet"""
    B((22, 38, 56), (0, 0, 115), 'shirt', 6.0, 0, 0.8)
    B((24.5, 39.5, 44), (0, 0, 116), 'vest', 6.0, 0, 0.7)
    for z in (104, 116): B((25.3, 40.2, 3.4), (0, 0, z), 'hivis', 1.2, 0, 0.35, 0.4)
    B((21.5, 34, 14), (0, 0, 84), 'denim', 4.0, 0, 0.85)
    B((22.5, 35, 4), (0, 0, 90), 'black', 1.2, 0, 0.6)
    Y(5.2, 10, (0, 0, 147), 'skin', 'Z', 0, 0.6)
    B((20, 19, 24), (1, 0, 163), 'skin', 7.0, 0, 0.6)
    B((21, 20.5, 11), (-1, 0, 173.5), 'blue', 4.5, 0, 0.7)
    B((13, 17, 2.4), (13.5, 0, 169.5), 'blue', 1.0, 0, 0.7)
    B((5, 20, 13), (-9, 0, 163), 'hair', 2.0, 0, 0.9)
    for s in (-1, 1):
        B((1.2, 2.4, 2.8), (11.1, s * 4.3, 165), 'black', 0.5, 0, 0.3)
        B((4, 3, 6), (0, s * 10, 162), 'skin', 1.3, 0, 0.6)
    B((3.4, 3.2, 5), (11.8, 0, 160), 'skin', 1.2, 0, 0.6)
    B((1.2, 7, 1.4), (11.1, 0, 155), 'redD', 0.4, 0, 0.5)

@prop
def TechArm():
    """hangs down from the shoulder; origin at the shoulder joint"""
    B((10.5, 9.5, 27), (0, 0, -10), 'shirt', 3.5, 0, 0.8)
    B((9, 8.5, 28), (0, 0, -35), 'skin', 3.0, 0, 0.6)
    B((9.5, 7.5, 12), (0.5, 0, -53), 'skin', 3.0, 0, 0.6)

@prop
def TechLeg():
    """hangs down from the hip; origin at the hip joint"""
    B((14.5, 15, 78), (0, 0, -38), 'denim', 4.0, 0, 0.85)
    B((27, 13.5, 10), (6, 0, -81), 'wood', 3.5, 0, 0.75)
    B((28, 14, 3), (6, 0, -84.6), 'black', 1.0, 0, 0.8)

def rods(segs, r, mt, n=6):
    """many thin straight wires as one mesh: segs = [((x,y,z),(x,y,z)), ...]"""
    import bmesh
    from mathutils import Vector
    bm = bmesh.new()
    for a, b in segs:
        a, b = Vector(a), Vector(b)
        q = (b - a).to_track_quat('Z', 'Y')
        rings = []
        for p in (a, b):
            rings.append([bm.verts.new(p + q @ Vector((math.cos(2 * math.pi * i / n) * r, math.sin(2 * math.pi * i / n) * r, 0))) for i in range(n)])
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((rings[0][i], rings[0][j], rings[1][j], rings[1][i]))
        bm.faces.new(rings[1]); bm.faces.new(rings[0][::-1])
    me = bpy.data.meshes.new('rods'); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new('rods', me); bpy.context.collection.objects.link(o)
    return lib._finish(o, mt, 0)

@prop
def ShelfWire():
    """chrome wire rack, 110 x 44, origin bottom centre. Wire decks with their tops at 10, 66, 122 and 178"""
    L, D, H = 110.0, 44.0, 190.0
    px, py = L / 2 - 1.5, D / 2 - 1.5
    ch, dk = M('chrome', 1.0, 0.22), M('chromeD', 1.0, 0.35)
    posts = [(sx * px, sy * py) for sx in (-1, 1) for sy in (-1, 1)]
    for x, y in posts:
        cyl(1.35, H - 2, (x, y, H / 2 + 1), ch, bevel=0.2, segs=20)
        Y(1.7, 3, (x, y, 1.5), 'black', r=0.6, bv=0.3)
        Y(1.45, 1.2, (x, y, H), 'black', r=0.6, bv=0.3)
    # the grooves every inch that the shelves clip to
    rods([((x, y, z - 0.12), (x, y, z + 0.12)) for x, y in posts for z in range(5, int(H) - 2, 4)], 1.39, dk, 20)
    wire, thin = [], []
    for top in (10, 66, 122, 178):
        for x, y in posts:
            cyl(2.15, 4.6, (x, y, top - 2.0), ch, bevel=0.3, segs=20, r2=1.95)
            Y(1.9, 1.0, (x, y, top - 4.7), 'black', r=0.6, bv=0.2)
        hi, lo = top - 0.8, top - 4.0
        for z in (hi, lo):
            for s in (-1, 1):
                wire.append(((-px, s * py, z), (px, s * py, z)))
                wire.append(((s * px, -py, z), (s * px, py, z)))
        # the zigzag between the two edge wires
        for s in (-1, 1):
            n = 16; pts = [(-px + 2 + (2 * px - 4) * i / n, s * py, hi if i % 2 else lo) for i in range(n + 1)]
            thin += list(zip(pts, pts[1:]))
            n = 6; pts = [(s * px, -py + 2 + (2 * py - 4) * i / n, hi if i % 2 else lo) for i in range(n + 1)]
            thin += list(zip(pts, pts[1:]))
        # the deck itself, with three wires carrying it from below
        n = 42
        for i in range(1, n): thin.append(((-px + 2 * px * i / n, -py, top - 0.25), (-px + 2 * px * i / n, py, top - 0.25)))
        for y in (-11, 0, 11): wire.append(((-px, y, hi - 0.1), (px, y, hi - 0.1)))
    rods(wire, 0.36, ch, 8)
    rods(thin, 0.24, ch, 6)

@prop
def NetBox():
    """the garage's network box; faces +X, origin centre on the wall. Twelve slots in a row, 4.6 apart, at z=-1.5"""
    B((6, 64, 15), (3, 0, 0), 'steelD', 1.4, 0, 0.55)
    B((0.8, 59, 10.5), (6.1, 0, -0.4), 'chrome', 0.3, 1.0, 0.3)
    for i in range(12):
        y = (i - 5.5) * 4.6
        B((0.6, 3.5, 3.3), (6.5, y, -1.5), 'black', 0.15)
        B((0.7, 2.5, 2.1), (6.55, y, -1.5), 'yellow', 0.1)
        B((0.8, 2.0, 1.6), (6.6, y, -1.5), 'black', 0.08)
        B((0.5, 1.4, 0.6), (6.5, y, 2.3), 'led', 0.1, 0, 0.3, 4)
    for s in (-1, 1): B((1.6, 5, 9), (0.8, s * 33, 0), 'steelD', 0.5, 0.0, 0.55)
    for y in (-26, 26):
        Y(1.2, 2.6, (3, y, 8.4), 'black', 'Z', 0, 0.6, bv=0.3)
        Y(0.8, 17, (3, y, 17), 'black', 'Z', 0, 0.6, bv=0.3)

def strip():
    B((7.5, 37, 4.2), (0, 0, 2.1), 'white', 1.0, 0, 0.45)
    for i in range(4):
        y = (i - 1.35) * 7.6
        B((5.8, 6.4, 0.5), (0, y, 4.25), 'dc', 0.2, 0, 0.5)
        for s in (-1, 1): B((2.3, 0.6, 0.3), (0.7, y + s * 1.25, 4.45), 'black', 0.05)
        Y(0.5, 0.3, (-1.7, y, 4.45), 'black', bv=0.05)
    B((3.2, 2.0, 1.0), (0, -16.2, 4.5), 'orange', 0.3, 0, 0.4, 2.0)
    Y(1.1, 2.4, (0, -19.2, 2.1), 'black', 'Y', bv=0.3)

@prop
def PowerStrip():
    """extension cord with four sockets on top, lying on the floor; long side along Y, cord out of the -Y end"""
    strip()

@prop
def PowerStripShop():
    """the shop photo: the strip with its cord and plug"""
    strip()
    pts = [(0, -20, 2), (4, -27, 1)]
    for k in range(2 * 12 + 5):
        a = -1.2 + k * math.pi / 6
        pts.append((16 + math.cos(a) * (10 - k * 0.07), -8 + math.sin(a) * (14 - k * 0.07), 0.9 + k * 0.07))
    pts += [(26, 14, 1), (24, 24, 1)]
    tube(pts, 0.65, M('black', 0, 0.5))
    B((3.4, 5.5, 3.2), (23, 27, 1.7), 'black', 0.6, 0, 0.5)
    for s in (-1, 1): B((0.4, 2.6, 1.0), (23 + s * 0.8, 31, 1.7), 'brass', 0.05, 1, 0.3)

# ---- things with a picture on them. The role is tx<Name>: the game shows TC_<Name>/TN_<Name> on it through the UVs, tinted by the slot colour.
import random
def T(name, tint=(1, 1, 1), r=0.6, e=0.0): return mat('tx' + name, tint, 0, r, e)
def mapped(o, size, along='x', shift=None):
    """box mapping in cm. size: what one repeat covers (along the grain, across it); every board gets its own piece of the picture"""
    su, sv = shift or (random.random(), random.random())
    me = o.data
    uv = me.uv_layers.active or me.uv_layers.new()
    ax = 'xyz'.index(along)
    for p in me.polygons:
        n = max(range(3), key=lambda k: abs(p.normal[k]))
        rest = [k for k in range(3) if k != n]
        u = ax if ax in rest else rest[0]
        v = [k for k in rest if k != u][0]
        for li in p.loop_indices:
            c = me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv = (su + c[u] / size[0], sv + c[v] / size[1])
    return o
def Wd(size, loc, along='x', tint=(1, 1, 1), bv=0.6, r=0.5):
    """a piece of wood"""
    return mapped(box(size, loc, T('Wood', tint, r), bevel=min(bv, min(size) * 0.3), segs=2), (160, 64), along)
HONEY, PALE, JOIST = (0.72, 0.52, 0.38), (1.0, 0.93, 0.82), (0.55, 0.43, 0.34)

@prop
def Desk():
    """origin on the desk top, centre: five glued oak boards in a steel frame"""
    random.seed(4)
    ws = (11.5, 13, 12, 11, 12.5); y = -30
    for i, w in enumerate(ws):
        k = random.uniform(0.9, 1.08)
        Wd((140, w - 0.05, 4), (0, y + w / 2, -2), 'x', tuple(min(1, c * k) for c in HONEY), 0.22, 0.42); y += w
    for s in (-1, 1): Wd((3, 60.2, 4.2), (s * 69.4, 0, -2), 'y', HONEY, 0.8, 0.42)      # breadboard ends
    for sx in (-1, 1):
        for sy in (-1, 1): B((5, 5, 70), (sx * 65, sy * 25, -39), 'steelD', 0.9, 0.8, 0.45)
        B((5, 55, 5), (sx * 65, 0, -68), 'steelD', 0.7, 0.8, 0.45)
    Wd((126, 2.2, 24), (0, -26, -16), 'x', HONEY, 0.5)
    # a drawer on the side you sit on
    Wd((46, 44, 9), (-30, 5, -8.8), 'x', HONEY, 0.4); Wd((47, 1.8, 10), (-30, 27.6, -9), 'x', tuple(c * 1.08 for c in HONEY), 0.5)
    tube([(-35, 28.2, -9), (-34.5, 30.4, -9), (-25.5, 30.4, -9), (-25, 28.2, -9)], 0.45, M('brass', 1, 0.3))

@prop
def DeskDC():
    """the desk in the datacenter: white powder coat and steel, no wood; origin on the desk top, centre"""
    B((140, 60, 2.6), (0, 0, -1.3), 'dc', 0.5, 0.15, 0.3)
    B((134, 54, 1.6), (0, 0, -3.3), 'steel', 0.3, 0.9, 0.35)
    for sx in (-1, 1):
        # a closed steel loop at either end
        for sy in (-1, 1): B((4, 6, 67), (sx * 64, sy * 24, -37.5), 'steel', 0.7, 0.95, 0.28)
        B((4, 54, 4), (sx * 64, 0, -72), 'steel', 0.7, 0.95, 0.28)
        B((4, 54, 4), (sx * 64, 0, -6), 'steel', 0.7, 0.95, 0.28)
        for sy in (-1, 1): Y(1.7, 1.2, (sx * 64, sy * 22, -73.6), 'dcD', 'Z', 0, 0.8, bv=0.2)
    B((124, 1.4, 30), (0, -24, -22), 'dc', 0.5, 0.2, 0.35)
    for i in range(22): B((3.4, 0.4, 1.0), (-52 + i * 5, -23.1, -22), 'dcD', 0.1)
    # two drawers hung under the top, on the side you sit on
    B((40, 46, 24), (-38, 3, -16.4), 'dc', 0.8, 0.2, 0.35)
    for z in (-10.4, -22.2):
        B((38.4, 1.6, 10.8), (-38, 26.4, z), 'dc', 0.5, 0.2, 0.28)
        B((16, 1.6, 1.2), (-38, 28.2, z + 3), 'steel', 0.4, 1, 0.22)
    # a cable grommet behind the laptop
    Y(3.2, 0.5, (40, -20, 0.1), 'steel', 'Z', 1, 0.3, bv=0.15); Y(2.3, 0.56, (40, -20, 0.1), 'dcD', 'Z', 0, 0.8, bv=0.1)

@prop
def FiberCab():
    """Where the internet comes into the building: a fiber distribution cabinet. Origin on the floor, centre; the front faces +Y.
    Thick orange trunk cables come down from the ceiling, end in patch panels, and thin yellow and aqua cords go on to the hall."""
    random.seed(7)
    W, D, H = 92, 66, 216
    B((W, D, 8), (0, 0, 4), 'dcD', 0.6, 0.3, 0.5)
    for sx in (-1, 1):
        B((3, D, H - 8), (sx * (W / 2 - 1.5), 0, 4 + H / 2), 'dc', 0.6, 0.2, 0.32)
        B((5, 4, H - 16), (sx * (W / 2 - 5.5), D / 2 - 7, 4 + H / 2), 'steel', 0.4, 0.9, 0.35)       # rails the panels are screwed to
    B((W, 3, H - 8), (0, -D / 2 + 1.5, 4 + H / 2), 'dc', 0.6, 0.2, 0.32)
    B((W, D, 4), (0, 0, H - 2), 'dc', 0.8, 0.2, 0.32)
    B((W - 6, 2, H - 14), (0, -D / 2 + 4, 4 + H / 2), 'dcD', 0, 0.2, 0.8)
    B((W - 14, 1.2, 9), (0, D / 2 - 1, H - 10.5), 'steel', 0.4, 0.9, 0.3)
    # panels: a dark face with two rows of twelve ports, coloured by fiber type
    aqua, yellow = (0.02, 0.55, 0.52), (1.0, 0.62, 0.03)
    AQ, YE, OR = mat('aqua', aqua, 0, 0.45), mat('yellowF', yellow, 0, 0.45), mat('trunk', (0.95, 0.28, 0.02), 0, 0.5)
    FY = D / 2 - 7
    for k in range(9):
        z = 34 + k * 18.6; m = AQ if k % 3 else YE
        B((W - 15, 3, 13), (0, FY, z), 'black', 0.4, 0.3, 0.4)
        B((W - 17, 0.5, 1.6), (0, FY + 1.8, z + 5.3), 'white', 0.1, 0, 0.6)
        for r in (-1, 1):
            for i in range(12):
                x = (-5.5 + i) * 5.4
                box((3.4, 1.6, 3.2), (x, FY + 1.7, z - 1 + r * 2.4), m, bevel=0.25, segs=1)
                if random.random() < 0.62:
                    # a cord: out of its port, down a little, over to the manager at the side
                    s = 1 if x > 0 else -1; drop = random.uniform(3, 7); out = random.uniform(5, 7.6)
                    tube([(x, FY + 2.4, z - 1 + r * 2.4), (x + s * 2, FY + out, z - 2 + r * 2.2), (x * 0.5 + s * 19, FY + out + 0.6, z - drop), (s * 35.6, FY + 4, z - drop - 3)], 0.26, m, 1)
    # cords running down either side in metal rings
    for sx in (-1, 1):
        for i in range(9):
            x = sx * (35.4 + (i % 3) * 1.1); y = FY + 3.4 + (i // 3) * 1.1
            tube([(x, y, 22), (x + random.uniform(-.5, .5), y, 80), (x + random.uniform(-.5, .5), y, 140), (x, y, 194)], 0.5, AQ if i % 3 else YE, 1)
        for z in (40, 77, 114, 151, 188):
            B((6.4, 0.7, 2), (sx * 36.6, FY + 7.4, z), 'steel', 0.2, 1, 0.3)
            for e in (-1, 1): B((0.7, 6, 2), (sx * 36.6 + e * 3.2, FY + 4.4, z), 'steel', 0.2, 1, 0.3)
    # the trunks in through the roof
    for i in range(4):
        x = -24 + i * 16
        Y(4.6, 3, (x, -6, H + 0.6), 'steel', 'Z', 1, 0.3, bv=0.4)
        tube([(x, -6, H - 20), (x, -6, H + 30), (x, -6, H + 110)], 2.6, OR)
    # a small status panel, and the glass door standing open against the side
    B((12, 0.8, 5), (0, D / 2 - 0.2, H - 10.5), 'black', 0.3, 0.2, 0.3)
    for i, c in enumerate(('0.1', '0.1', '0.1')): box((1.3, 0.6, 1.3), (-3.4 + i * 3.4, D / 2 + 0.2, H - 10.5), mat('ledG', (0.05, 0.9, 0.25), 0, 0.3, 4), bevel=0.2)

@prop
def Bench():
    """origin on the work surface, centre: thick butcher block on a steel frame"""
    random.seed(9)
    for i in range(10):
        k = random.uniform(0.84, 1.0)
        cut_ = random.uniform(-70, 70)
        for a, b in ((-110, cut_), (cut_, 110)): Wd((b - a - 0.04, 6.96, 5), ((a + b) / 2, -31.5 + i * 7, -2), 'x', tuple(c * k for c in PALE), 0.16, 0.5)
    for sx in (-1, 1):
        for sy in (-1, 1):
            B((7, 7, 84), (sx * 104, sy * 30, -46.5), 'steelD', 1, 0.8, 0.45)
            B((11, 11, 2.5), (sx * 104, sy * 30, -88), 'black', 0.6)
            for z in (-12, -58): Y(0.9, 0.7, (sx * 104, sy * 33.8, z), 'steel', 'Y', 1, 0.3, bv=0.2)
        B((5, 56, 6), (sx * 104, 0, -10), 'steelD', 0.8, 0.8, 0.45)
    for sy in (-1, 1): B((206, 5, 8), (0, sy * 30, -10), 'steelD', 0.8, 0.8, 0.45)
    for i in range(4): Wd((202, 14, 3), (0, -23 + i * 15.3, -62), 'x', tuple(c * random.uniform(0.75, 0.92) for c in PALE), 0.5, 0.7)
    W, D, T_ = 112, 56, 0.6
    B((W, D, T_), (0, 0, 0.5 + T_ / 2), 'mat', 0.25, 0, 0.9)
    z = 0.5 + T_ + 0.04
    for i in range(-10, 11):
        major = i % 5 == 0
        B((0.32 if major else 0.16, D - 8, 0.08), (i * 5, 0, z), 'matL' if major else 'matG', 0, 0, 0.9)
    for j in range(-4, 5):
        major = j % 4 == 0
        B((W - 10, 0.32 if major else 0.16, 0.08), (0, j * 5.5, z), 'matL' if major else 'matG', 0, 0, 0.9)
    for s_ in (-1, 1):
        B((W - 6, 0.45, 0.08), (0, s_ * (D / 2 - 2.6), z), 'matL', 0, 0, 0.9)
        B((0.45, D - 5.2, 0.08), (s_ * (W / 2 - 3.6), 0, z), 'matL', 0, 0, 0.9)

@prop
def ShelfBoard():
    """one 270 x 52 x 4 deck of the garage storage shelf: three planks; origin at its centre"""
    random.seed(2)
    for i in range(3): Wd((269.6, 17.1, 4), (0, -17.3 + i * 17.3, 0), 'x', tuple(c * random.uniform(0.8, 0.95) for c in PALE), 0.35, 0.65)

@prop
def Joist():
    """ceiling joist, 600 long along Y, 9 x 18"""
    random.seed(6); Wd((9, 600, 18), (0, 0, 0), 'y', JOIST, 0.5, 0.75)

@prop
def Rug():
    """190 x 120 hand knotted rug with a fringe on the short sides, lying on z=0"""
    random.seed(3)
    o = box((190, 120, 1.3), (0, 0, 0.66), T('Rug', (1, 1, 1), 1.0), bevel=0.55, segs=3)
    uv = o.data.uv_layers.active
    for p in o.data.polygons:
        for li in p.loop_indices:
            c = o.data.vertices[o.data.loops[li].vertex_index].co; uv.data[li].uv = (c.x / 190 + 0.5, c.y / 120 + 0.5)
    segs = []
    for s in (-1, 1):
        for i in range(118):
            y = -58.8 + i * 1.005 + random.uniform(-0.2, 0.2); a = random.uniform(-0.28, 0.28); L = random.uniform(4.2, 5.8)
            p0, p1, p2 = (s * 94.4, y, 0.7), (s * (94.4 + L * 0.45), y + a * L * 0.3, 0.36), (s * (94.4 + L), y + a * L, 0.2)
            segs += [(p0, p1), (p1, p2)]
    rods(segs, 0.2, M('fringe', 0, 1.0), 4)

@prop
def Painting():
    """a framed 108 x 72 oil painting; back against y=0, front +Y, origin at its centre"""
    W, H = 108, 72
    o = box((W, 1.2, H), (0, 1.6, 0), T('Painting', (1, 1, 1), 0.42), bevel=0)
    uv = o.data.uv_layers.active
    for p in o.data.polygons:
        for li in p.loop_indices:
            c = o.data.vertices[o.data.loops[li].vertex_index].co; uv.data[li].uv = (0.5 - c.x / W, c.z / H + 0.5)
    import bmesh
    # (out from the picture's edge, up off the wall)
    def moulding(prof, mt):
        bm = bmesh.new(); rows = []
        for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            rows.append([bm.verts.new((sx * (W / 2 + a), b, sz * (H / 2 + a))) for a, b in prof])
        for k in range(4):
            for j in range(len(prof) - 1): bm.faces.new((rows[k][j], rows[(k + 1) % 4][j], rows[(k + 1) % 4][j + 1], rows[k][j + 1]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        me = bpy.data.meshes.new('frame'); bm.to_mesh(me); bm.free()
        f = bpy.data.objects.new('frame', me); bpy.context.collection.objects.link(f)
        bpy.ops.object.select_all(action='DESELECT'); bpy.context.view_layer.objects.active = f; f.select_set(True)
        for p in f.data.polygons:
            pass
        bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT')
        return lib._finish(f, mt, 0)
    arc = lambda a0, b0, a1, b1, h, n=7: [(a0 + (a1 - a0) * k / n, b0 + (b1 - b0) * k / n + h * math.sin(math.pi * k / n)) for k in range(n + 1)]
    gold = mat('gild', (0.72, 0.48, 0.16), 0.9, 0.36)
    moulding([(-1.0, 2.0), (-1.0, 2.9)] + arc(-0.8, 2.9, 0.9, 3.3, 0.5) + [(0.9, 2.8), (1.2, 2.6)], gold)
    moulding([(1.2, 2.2)] + arc(1.2, 2.8, 5.6, 5.2, -0.7) + [(5.6, 4.6)], mat('frameW', (0.085, 0.04, 0.022), 0, 0.35))
    moulding([(5.6, 4.0)] + arc(5.6, 4.9, 7.6, 4.4, 1.2) + [(7.9, 3.6), (7.9, 0.0)], gold)

@prop
def Clock():
    """wall clock, back against y=0, front +Y, origin at its centre; ten past ten"""
    Y(17.6, 2.2, (0, 1.1, 0), 'steelD', 'Y', 0.6, 0.4)
    ring(18.4, 16.4, 4, (0, 2, 0), M('steelD', 0.6, 0.35), axis='Y')
    Y(16.6, 0.6, (0, 2.4, 0), 'white', 'Y', 0, 0.5, bv=0.1)
    for k in range(60):
        a = k * math.tau / 60; big = k % 5 == 0
        B((0.9 if big else 0.28, 0.2, 2.6 if big else 1.1), (math.sin(a) * (14.2 if big else 15), 2.75, math.cos(a) * (14.2 if big else 15)), 'black', 0.02, 0, 0.6, rot=(0, math.degrees(a), 0))
    for deg, L, w, y in ((305, 8.4, 1.1, 3.0), (60, 12.6, 0.75, 3.3), (200, 13.4, 0.22, 3.55)):
        a = math.radians(deg); B((w, 0.22, L + 2.5), (math.sin(a) * (L / 2 - 1), y, math.cos(a) * (L / 2 - 1)), 'red' if w < 0.3 else 'black', 0.05, 0, 0.5, rot=(0, deg, 0))
    Y(0.9, 1.3, (0, 3.2, 0), 'black', 'Y', 0.3, 0.4, bv=0.2)

@prop
def Mug():
    """standing on z=0, with coffee in it"""
    ring(4.1, 3.65, 9.4, (0, 0, 4.9), M('white', 0, 0.22))
    Y(4.0, 0.8, (0, 0, 0.5), 'white', 'Z', 0, 0.22, bv=0.25)
    Y(3.7, 0.4, (0, 0, 7.6), 'coffee', 'Z', 0, 0.12, bv=0)
    ring(4.16, 4.0, 1.6, (0, 0, 4.6), M('blue', 0, 0.3))
    tube([(3.9, 0, 7.8), (6.1, 0, 7.6), (6.9, 0, 5.2), (5.8, 0, 2.7), (3.9, 0, 2.2)], 0.55, M('white', 0, 0.22))

@prop
def FloorMat():
    """110 x 70 ribbed rubber mat with bevelled edges"""
    B((110, 70, 1.0), (0, 0, 0.5), 'rubber', 0.9, 0, 0.95)
    lib.boxes([((1.1, 62, 0.5), (-51 + i * 2.0, 0, 1.15)) for i in range(52)], M('rubber', 0, 0.9))

# cable plugs: the face that meets the socket is at x=0, the cord leaves along +X. The blades point into the socket, so they only show when it hangs loose.
def relief(x, r0, r1, L, n, k='plug'):
    """ribbed sleeve where the cord comes out"""
    for i in range(n):
        t = i / max(1, n - 1); r = r0 + (r1 - r0) * t
        Y(r, L / n * 0.62, (x + (i + 0.5) * L / n, 0, 0), k, 'X', 0, 0.6, bv=0.1)
    cyl(r0 * 0.82, L, (x + L / 2, 0, 0), M(k, 0, 0.6), axis='X', bevel=0, segs=16, r2=r1 * 0.8)
@prop
def PlugPower():
    """moulded three prong plug. Cord at x=5.2"""
    prof = lambda s: [(y * s * 1.28, z * s * 1.28) for y, z in ((-1.2, -0.75), (-0.75, -1.35), (0.75, -1.35), (1.2, -0.75), (1.2, 0.95), (0.95, 1.2), (-0.95, 1.2), (-1.2, 0.95))]
    lib.poly(prof(1.0), 0.0, 0.75, M('plug', 0, 0.5), 0.14, 'X')
    lib.poly(prof(0.9), 0.7, 2.6, M('plug', 0, 0.5), 0.22, 'X')
    for i in range(4):
        for s in (-1, 1): B((0.18, 0.14, 1.5), (1.1 + i * 0.38, s * 1.4, -0.1), 'plug', 0.04, 0, 0.5)
    Y(0.82, 0.9, (2.8, 0, -0.05), 'plug', 'X', 0, 0.5, bv=0.2)
    relief(3.1, 0.66, 0.46, 2.1, 5)
    for s in (-1, 1): B((1.7, 0.16, 0.62), (-0.85, s * 0.64, 0.45), 'brass', 0.05, 1, 0.28)
    Y(0.24, 1.9, (-0.95, 0, -0.75), 'brass', 'X', 1, 0.28, bv=0.12)
@prop
def PlugIEC():
    """the end that goes in the back of a PC. Cord at x=5.4"""
    lib.poly([(-1.3, -0.85), (1.3, -0.85), (1.3, 0.35), (0.8, 0.9), (-0.8, 0.9), (-1.3, 0.35)], 0, 1.4, M('plug', 0, 0.5), 0.12, 'X')
    lib.poly([(-1.4, -0.95), (1.4, -0.95), (1.4, 0.95), (-1.4, 0.95)], 1.2, 3.0, M('plug', 0, 0.5), 0.35, 'X')
    for i in range(4):
        for s in (-1, 1): B((0.18, 0.14, 1.2), (1.6 + i * 0.34, s * 1.42, 0), 'plug', 0.04, 0, 0.5)
    relief(2.95, 0.72, 0.46, 2.45, 5)
@prop
def PlugNet():
    """network plug in a blue boot. Cord at x=3.9"""
    B((1.5, 1.16, 0.84), (0.1, 0, 0), 'clear', 0.06, 0, 0.12)
    for i in range(8): B((0.5, 0.06, 0.1), (-0.4, -0.35 + i * 0.1, -0.42), 'brass', 0, 1, 0.3)
    B((1.7, 0.36, 0.1), (0.5, 0, 0.62), 'clear', 0.03, 0, 0.12, rot=(0, 12, 0))
    B((1.5, 1.3, 1.1), (1.45, 0, 0), 'boot', 0.28, 0, 0.5)
    relief(2.1, 0.58, 0.42, 1.8, 4, 'boot')

# ---- outside the garage
@prop
def SkyDome():
    """half a ball of 40 m radius seen from the inside, ground level at z=0"""
    import bmesh
    R, nu, nv = 4000, 96, 24
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap')
    P = lambda i, j: (R * math.cos(j / nv * math.pi / 2) * math.cos(i * math.tau / nu), R * math.cos(j / nv * math.pi / 2) * math.sin(i * math.tau / nu), R * math.sin(j / nv * math.pi / 2))
    V = [[bm.verts.new(P(i, j)) for i in range(nu)] for j in range(nv)]; top = bm.verts.new((0, 0, R))
    for j in range(nv):
        for i in range(nu):
            q = [(i + 1, j), (i, j), (i, j + 1), (i + 1, j + 1)] if j < nv - 1 else [(i + 1, j), (i, j), (i + 0.5, nv)]
            f = bm.faces.new([top if b == nv else V[b][int(a) % nu] for a, b in q])
            for l, (a, b) in zip(f.loops, q): l[uvl].uv = (a / nu, 0.0012 + b / nv * 0.9976)
    me = bpy.data.meshes.new('sky'); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new('sky', me); bpy.context.collection.objects.link(o)
    lib._finish(o, T('Sky', (1, 1, 1), 1.0, 1.0), 0)
def ground(pts, z, mt, rep):
    import bmesh
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap')
    f = bm.faces.new([bm.verts.new((x, y, z)) for x, y in pts])
    for l in f.loops: l[uvl].uv = (l.vert.co.x / rep, l.vert.co.y / rep)
    me = bpy.data.meshes.new('ground'); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new('ground', me); bpy.context.collection.objects.link(o)
    lib._finish(o, mt, 0, smooth=False)
@prop
def Yard():
    """grass all round the garage, and asphalt from its door (at x=-370) out to a road"""
    gr, asp = T('Grass', (1, 1, 1), 1.0, 0.5), T('Asphalt', (1, 1, 1), 1.0, 0.5)
    ground([(4010 * math.cos(k * math.tau / 64), 4010 * math.sin(k * math.tau / 64)) for k in range(64)], 0, gr, 700)
    ground([(-1500, -210), (-360, -210), (-360, 210), (-1500, 210)], 1.5, asp, 400)
    ground([(-2200, -3400), (-1500, -3400), (-1500, 3400), (-2200, 3400)], 1.5, asp, 400)
    for s in (-1, 1): B((1140, 12, 6), (-930, s * 216, 3), 'kerb', 0.8, 0, 0.9, 0.4)
    for k in range(-12, 13): B((14, 150, 0.6), (-1850, k * 270, 2), 'lineW', 0, 0, 0.9, 0.7)
C.update({'rubber': (0.02, 0.02, 0.022), 'coffee': (0.06, 0.025, 0.01), 'fringe': (0.72, 0.64, 0.50), 'plug': (0.025, 0.025, 0.03), 'boot': (0.03, 0.16, 0.62), 'clear': (0.62, 0.68, 0.72), 'kerb': (0.5, 0.5, 0.48), 'lineW': (0.8, 0.8, 0.76)})

names = os.environ.get('ONLY', '').split(',') if os.environ.get('ONLY') else list(props)
for n in names:
    lib.reset(); lib._matcache.clear()
    props[n]()
    lib.finish_export(os.path.join(out, 'SM_P_%s.fbx' % n))
    print('PROP_DONE', n)
