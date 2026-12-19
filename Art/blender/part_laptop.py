"""MacBook-style laptop. cm, origin bottom centre, user sits at +Y, lid at -Y.  blender -b --python part_laptop.py -- <project dir>"""
import sys, os, math
proj = sys.argv[sys.argv.index('--') + 1]
sys.path.insert(0, os.path.join(proj, 'Art', 'blender'))
import bpy, lib
lib.reset()
from lib import box, mat

alu = mat('alu', (0.62, 0.64, 0.67), 0.95, 0.32)
alu2 = mat('pad', (0.50, 0.52, 0.55), 0.9, 0.24)
well = mat('well', (0.02, 0.02, 0.024), 0.2, 0.6)
key = mat('key', (0.012, 0.012, 0.014), 0.0, 0.5)
legend = mat('leg', (0.75, 0.77, 0.8), 0.0, 0.5, 0.6)
bezel = mat('bez', (0.006, 0.006, 0.008), 0.3, 0.2)

W, D, T = 31.4, 22.0, 1.05
silver = mat('silver', (0.80, 0.81, 0.83), 1.0, 0.24)

def slab(w, d, t, r, m, bevel, segs=4, at=(0, 0, 0)):
    """a plate with properly round corners, standing on z = at[2]"""
    pts = []
    for cx, cy, a0 in ((w / 2 - r, d / 2 - r, 0), (-w / 2 + r, d / 2 - r, 90), (-w / 2 + r, -d / 2 + r, 180), (w / 2 - r, -d / 2 + r, 270)):
        for k in range(9):
            a = math.radians(a0 + 90 * k / 8)
            pts.append((at[0] + cx + r * math.cos(a), at[1] + cy + r * math.sin(a)))
    return lib.poly(pts, at[2], at[2] + t, m, bevel, 'Z', segs)

def picture(corners, m):
    """one quad showing a whole picture, or a piece of it: corners = [((x,y,z),(u,v)), ...]"""
    me = bpy.data.meshes.new('pic')
    me.from_pydata([c[0] for c in corners], [], [tuple(range(len(corners)))])
    uv = me.uv_layers.new()
    for li, c in zip(me.polygons[0].loop_indices, corners): uv.data[li].uv = c[1]
    o = bpy.data.objects.new('pic', me); bpy.context.collection.objects.link(o)
    return lib._finish(o, m, 0, smooth=False)

slab(W, D, T, 1.5, alu, 0.16)
# the dark line where the lid rests, the notch you open it with, feet
box((5.4, 0.7, 0.22), (0, D / 2 - 0.16, T - 0.06), alu2, bevel=0.1)
for sx in (-1, 1):
    for sy in (-1, 1): lib.cyl(0.8, 0.16, (sx * 12.8, sy * 8.0, -0.02), key)
# ports: charger and two USB-C on the left, headphones, HDMI on the right
for side, ports in ((-1, ((-7.6, 1.9, 0.34), (-4.9, 0.95, 0.3), (-3.1, 0.95, 0.3))), (1, ((-7.4, 1.5, 0.44), (-4.8, 0.95, 0.3), (-2.9, 0.42, 0.42)))):
    for y, l, h in ports: box((0.12, l, h), (side * (W / 2 - 0.02), y, T * 0.5), well, bevel=min(h, l) * 0.4)

# keyboard, sunk into a dark tray
kw, ky0 = 27.4, -8.9
rows = [(0.95, [1] * 14), (1.72, [1] * 13 + [1.55]), (1.72, [1.55] + [1] * 13), (1.72, [1.85] + [1] * 11 + [1.85]),
        (1.72, [2.4] + [1] * 10 + [2.4]), (1.72, [1, 1, 1, 1.25, 5.6, 1.25, 1, 1, 1, 1])]
KH = sum(h for h, _ in rows)
slab(kw + 0.55, KH + 0.4, 0.06, 0.5, well, 0, at=(0, ky0 + KH / 2 - 0.22 / 2, T - 0.02))
letters = mat('txKeys', (1, 1, 1), 0, 0.5)
y = ky0
gap = 0.22
for h, ws in rows:
    unit = (kw - gap * (len(ws) - 1)) / sum(ws)
    x = -kw / 2
    for w in ws:
        ww = w * unit
        box((ww, h - gap, 0.2), (x + ww / 2, y + h / 2 - gap / 2, T + 0.12), key, bevel=0.08, segs=2)
        e = 0.13; z = T + 0.226
        c = []
        for px, py in ((x + e, y + e), (x + ww - e, y + e), (x + ww - e, y + h - gap - e), (x + e, y + h - gap - e)):
            c.append(((px, py, z), ((px + kw / 2) / kw, 1 - (py - ky0) / KH)))
        picture(c, letters)
        x += ww + gap
    y += h
# speaker grilles either side of the keys
for sx in (-1, 1):
    lib.boxes([((0.07, 0.07, 0.04), (sx * (14.22 + i * 0.2), ky0 + 0.2 + j * 0.2, T + 0.005)) for i in range(5) for j in range(46)], well)
# trackpad: a hairline gap round a satin plate
slab(13.5, 8.2, 0.03, 0.55, well, 0, at=(0, 6.2, T - 0.015))
slab(13.36, 8.06, 0.05, 0.5, alu2, 0.015, 1, at=(0, 6.2, T - 0.01))

# hinge + lid, tipped back 16 degrees
lib.cyl(0.40, W - 5, (0, -D / 2 + 0.35, T + 0.02), bezel, axis='X')
ang = math.radians(16)
hy, hz = -D / 2 + 0.35, 1.3
LH, LT = 19.55, 0.46
def lid(x, up, out):
    """up: distance from the hinge along the lid, out: off the lid's centre plane toward the user"""
    return (x, hy - math.sin(ang) * up + math.cos(ang) * out, hz + math.cos(ang) * up + math.sin(ang) * out)
def lid_slab(w, h, t, r, up, out, m, bevel, segs=4):
    pts = []
    for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        for k in range(9):
            a = math.radians(a0 + 90 * k / 8)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    o = lib.poly(pts, 0, t, m, bevel, 'Z', segs)
    for v in o.data.vertices:
        x, yy, zz = v.co
        v.co = lid(x, up + yy, out + zz)
    o.data.flip_normals(); o.data.update()
    return o
lid_slab(W, LH, LT, 1.2, LH / 2, -LT / 2, alu, 0.14)
lid_slab(W - 0.36, LH - 0.36, 0.05, 1.05, LH / 2, LT / 2 - 0.01, bezel, 0.012, 1)
# a badge on the back: an H
for x in (-1.05, 1.05): lib.box((0.62, 0.05, 3.0), lid(x, LH / 2, -LT / 2 - 0.01), silver, bevel=0.02, rot=(16, 0, 0))
lib.box((1.6, 0.05, 0.62), lid(0, LH / 2, -LT / 2 - 0.01), silver, bevel=0.02, rot=(16, 0, 0))
# the screen: what the laptop really shows (Data/UI, see Art/textures/make_desktop). The zoom in TycoonPlayer.cpp aims at its centre.
SW, SH, S0 = 29.5, 16.7, 1.37
f = LT / 2 + 0.06
scr = [(lid(-SW / 2, S0, f), (0, 0)), (lid(SW / 2, S0, f), (1, 0)), (lid(SW / 2, S0 + SH, f), (1, 1)), (lid(-SW / 2, S0 + SH, f), (0, 1))]
picture(scr[::-1], mat('txDesktop', (1, 1, 1), 0, 0.25, 1.4))
lib.cyl(0.11, 0.03, lid(0, LH - 0.72, f), mat('cam', (0.03, 0.05, 0.08), 0.5, 0.1), axis='Y')

if 'preview' in sys.argv:
    for n in ('Keys', 'Desktop'):
        for m in bpy.data.materials:
            if m.name.startswith('tx' + n):
                nt = m.node_tree; b = nt.nodes['Principled BSDF']; t = nt.nodes.new('ShaderNodeTexImage')
                t.image = bpy.data.images.load(os.path.join(proj, 'Art', 'textures', 'pictures', 'TC_%s.png' % n))
                nt.links.new(t.outputs[0], b.inputs['Base Color'])
                if n == 'Desktop': nt.links.new(t.outputs[0], b.inputs['Emission'])
    lib.preview(sys.argv[-1], (-16, 52, 34), (0, -3, 7), (1400, 900))
os.makedirs(os.path.join(proj, 'Art', 'out'), exist_ok=True)
lib.finish_export(os.path.join(proj, 'Art', 'out', 'SM_LAPTOP.fbx'))
print('LAPTOP_DONE')
