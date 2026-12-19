import sys, math, os
sys.path.insert(0, os.path.dirname(__file__))
from lib import *

# ------------------------------------------------------------------ shared materials
def M():
    d = {}
    d['blk'] = mat("blk", (0.012, 0.012, 0.014), 0.2, 0.6)
    d['blk2'] = mat("blk2", (0.03, 0.03, 0.034), 0.4, 0.45)
    d['sil'] = mat("sil", (0.6, 0.61, 0.65), 0.95, 0.28)
    d['dsil'] = mat("dsil", (0.14, 0.14, 0.15), 0.9, 0.3)
    d['gold'] = mat("gold", (0.85, 0.62, 0.14), 1.0, 0.25)
    d['cu'] = mat("cu", (0.8, 0.4, 0.2), 1.0, 0.25)
    d['wht'] = mat("wht", (0.82, 0.82, 0.8), 0.0, 0.5)
    d['led'] = mat("led", (0.2, 0.7, 1.0), 0.0, 0.3, 5.0)
    d['acc'] = mat("acc", (0.2, 0.7, 1.0), 0.0, 0.35)
    d['blue'] = mat("usb", (0.05, 0.2, 0.9), 0.1, 0.4)
    d['red'] = mat("red", (0.8, 0.08, 0.05), 0.1, 0.4)
    return d

# ------------------------------------------------------------------ motherboard
def motherboard(name, W, H, ramslots, out):
    reset(); m = M()
    pcb = mat("pcb", (0.012, 0.012, 0.016), 0.15, 0.45)
    snk = mat("snk", (0.07, 0.07, 0.08), 0.85, 0.33)
    top = -H * 0.2
    box((W, H, 0.5), (0, 0, 0.25), pcb, 0.08)
    Io = 3.6
    # I/O shroud + ports
    box((Io, 15.2, 4.6), (-W / 2 + Io / 2 + 0.2, top - 0.3, 2.5), m['blk2'], 0.25)
    for k in range(4):
        for r in range(2):
            col = m['blue'] if k % 2 else m['blk']
            box((0.5, 1.45, 0.95), (-W / 2 - 0.02, top - 6.4 + k * 1.75, 1.3 + r * 2.1), col, 0.05)
    box((0.5, 1.9, 1.7), (-W / 2 - 0.02, top + 2.7, 1.8), m['sil'], 0.06)
    box((0.5, 2.2, 1.2), (-W / 2 - 0.02, top + 4.8, 1.3), m['blk'], 0.05)
    for k in range(3):
        cyl(0.42, 0.5, (-W / 2 - 0.02, top + 3.4 + k * 1.4, 3.8), (m['acc'], m['red'], m['blue'])[k], 'X', 0.02, 16)
    # VRM heatsinks with fins
    sw = 2.8 if W > 20 else 1.6
    sx = -W / 2 + Io + sw / 2 + 0.2
    box((sw, 12.8, 3.4), (sx, top, 2.2), snk, 0.15)
    f1 = box((sw - 0.5, 0.18, 0.5), (sx, top - 5.7, 4.1), m['blk'], 0.0)
    ar = f1.modifiers.new("a", 'ARRAY'); ar.count = 7; ar.relative_offset_displace = (0, 9, 0)
    bpy.context.view_layer.objects.active = f1; bpy.ops.object.modifier_apply(modifier="a")
    box((W * 0.42, 3.0, 3.0), (sx + sw / 2 + W * 0.21 + 0.3, top - 7.2, 2.0), snk, 0.15)
    box((sw * 0.55, 6.0, 0.14), (sx, top, 3.98), m['led'], 0.02)
    for k in range(5): box((1.2, 1.2, 1.0), (sx + sw / 2 + 1.2, top - 4.0 + k * 2.0, 1.0), m['blk2'], 0.1)
    for k in range(4): cyl(0.5, 1.1, (sx + sw / 2 + 3.5, top - 3.5 + k * 2.3, 1.05), m['blk2'], 'Z', 0.1, 20)
    # CPU socket
    box((6.2, 6.2, 0.5), (0, top, 0.7), m['sil'], 0.08)
    box((4.6, 4.6, 0.12), (0, top, 1.0), mat("sock", (0.25, 0.25, 0.27), 0.3, 0.5), 0.02)
    for i in range(7):
        for j in range(7):
            box((0.3, 0.3, 0.06), (-1.8 + i * 0.6, top - 1.8 + j * 0.6, 1.08), m['gold'], 0.01)
    box((6.0, 0.35, 0.45), (0, top + 3.15, 1.05), m['sil'], 0.06)
    # RAM slots
    for i in range(ramslots):
        x = W * 0.27 + i * 1.3
        box((0.95, 13.8, 0.85), (x, top, 0.95), m['blk'] if i % 2 else m['dsil'], 0.06)
        box((0.22, 12.9, 0.06), (x, top, 1.4), m['gold'], 0.0)
        box((0.95, 0.6, 1.2), (x, top - 6.9, 1.1), m['wht'], 0.06)
    # PCIe slots
    box((8.9, 1.2, 1.1), (-6.4, 6.5, 1.05), m['blk'], 0.06)
    box((8.2, 0.25, 0.06), (-6.4, 6.5, 1.62), m['gold'], 0.0)
    box((8.9, 0.2, 1.3), (-6.4, 5.8, 1.15), m['sil'], 0.03)
    box((8.9, 0.2, 1.3), (-6.4, 7.2, 1.15), m['sil'], 0.03)
    if H > 20: box((2.6, 1.0, 0.9), (-9.6, 10.2, 1.0), m['blk'], 0.05)
    if H > 28: box((8.9, 1.0, 0.9), (-6.4, 12.9, 1.0), m['blk'], 0.05)
    # M.2 slot w/ heatsink, chipset, connectors
    box((2.6, 8.4, 0.4), (-1.7, H * 0.12, 0.7), snk, 0.1)
    box((5.0, 5.0, 1.4), (W * 0.28, H * 0.33, 1.2), snk, 0.2)
    f2 = box((4.6, 0.18, 0.2), (W * 0.28, H * 0.33 - 1.8, 1.95), m['blk'], 0.0)
    a2 = f2.modifiers.new("a", 'ARRAY'); a2.count = 5; a2.relative_offset_displace = (0, 5, 0)
    bpy.context.view_layer.objects.active = f2; bpy.ops.object.modifier_apply(modifier="a")
    box((2.0, 2.0, 0.08), (W * 0.28, H * 0.33, 1.95), m['led'], 0.01)
    box((1.5, 6.4, 2.1), (W / 2 - 0.9, 1.0, 1.5), m['wht'], 0.1)  # 24 pin
    for k in range(4): box((0.9, 1.9, 1.0), (W / 2 - 6 + k * 1.1, H / 2 - 1.3, 0.9), m['red'] if k > 1 else m['blk'], 0.05)
    box((5.0, 1.6, 2.0), (-W * 0.12, -H / 2 + 1.0, 1.3), m['blk'], 0.08)
    cyl(1.0, 0.75, (1.4, 3.7, 0.9), m['sil'], 'Z', 0.06, 28)
    for k in range(6):
        cyl(0.4, 0.2, ((1 if k % 2 else -1) * (W / 2 - 1.0), (k // 2 - 1) * (H / 2 - 1.3), 0.58), m['sil'], 'Z', 0.03, 12)
    finish_export(os.path.join(out, name + ".fbx"))

# ------------------------------------------------------------------ CPU
def cpu(name, amd, out):
    reset(); m = M()
    pcb = mat("pcb", (0.02, 0.1, 0.05) if not amd else (0.015, 0.07, 0.03), 0.15, 0.45)
    box((4.0, 4.0, 0.2), (0, 0, 0.1), pcb, 0.04)
    for k in range(8):
        a = math.radians(k * 45)
        box((0.35, 0.22, 0.12), (math.cos(a) * 1.85, math.sin(a) * 1.85, 0.26), mat("cap", (0.3, 0.25, 0.1), 0.8, 0.4), 0.02, (0, 0, k * 45))
    ihs = mat("ihs", (0.8, 0.81, 0.84), 1.0, 0.22)
    box((3.0, 3.0, 0.3), (0, 0, 0.4), ihs, 0.1)
    if amd:
        for sx in (-1, 1): box((0.6, 1.4, 0.28), (sx * 1.45, 0, 0.41), ihs, 0.08)
    box((2.0, 0.16, 0.03), (0, 0.5, 0.56), m['blk2'], 0.0)
    box((1.4, 0.12, 0.03), (0, 0.1, 0.56), m['blk2'], 0.0)
    box((2.0, 0.14, 0.03), (0, -0.35, 0.56), m['red'] if amd else m['blue'], 0.0)
    box((0.4, 0.4, 0.08), (-1.75, -1.75, 0.22), m['gold'], 0.02, (0, 0, 45))
    for k in range(8): box((0.2, 0.08, 0.2), (-1.4 + k * 0.4, -2.04, 0.1), m['gold'], 0.0)
    finish_export(os.path.join(out, name + ".fbx"))

# ------------------------------------------------------------------ coolers
def cooler_stock(out):
    reset(); m = M()
    cyl(4.6, 1.0, (0, 0, 0.5), m['sil'], 'Z', 0.1, 48)
    for k in range(30):
        a = k * 12
        box((1.6, 0.12, 1.4), (math.cos(math.radians(a)) * 3.9, math.sin(math.radians(a)) * 3.9, 1.7), m['sil'], 0.0, (0, 0, a))
    cyl(3.5, 1.4, (0, 0, 1.7), m['blk2'], 'Z', 0.15, 48)
    for k in range(4):
        a = math.radians(45 + k * 90)
        box((1.2, 1.2, 0.5), (math.cos(a) * 5.7, math.sin(a) * 5.7, 0.25), m['blk'], 0.1)
    fan((0, 0, 2.1), 3.35, 7, mat("blade", (0.06, 0.06, 0.065), 0, 0.5), m['blk'], m['blk'], mt_led=m['led'], frame=True, depth=0.9)
    finish_export(os.path.join(out, "SM_COOL_STOCK.fbx"))

def cooler_tower(name, dual, out):
    reset(); m = M()
    tall = 16.0 if dual else 14.5; wd = 12.0 if dual else 10.0; dep = 7.4
    box((8.5, 7.6, 1.2), (-0.5, 0, 0.6), m['sil'], 0.1)
    for h in range(5): cyl(0.32, tall, (-3.0 + h * 1.5, 1.0 if h % 2 else -1.0, tall / 2), m['cu'], 'Z', 0.04, 16)
    nf = 22
    fin = box((0.1, wd, tall - 1.2), (-5.3, 0, 1.2 + (tall - 1.2) / 2), mat("fin", (0.65, 0.66, 0.7), 1.0, 0.35), 0.01)
    ar = fin.modifiers.new("a", 'ARRAY'); ar.count = nf; ar.relative_offset_displace[0] = 4.2
    bpy.context.view_layer.objects.active = fin; bpy.ops.object.modifier_apply(modifier="a")
    if dual:
        fin2 = box((0.1, wd, tall - 1.2), (-12.5, 0, 1.2 + (tall - 1.2) / 2), mat("fin", (0.65, 0.66, 0.7), 1.0, 0.35), 0.01)
        a2 = fin2.modifiers.new("a", 'ARRAY'); a2.count = nf; a2.relative_offset_displace[0] = 4.2
        bpy.context.view_layer.objects.active = fin2; bpy.ops.object.modifier_apply(modifier="a")
    box((9.8, wd + 0.2, 0.5), (-1.1, 0, tall + 0.25), m['blk2'], 0.12)
    box((6.0, 0.5, 0.1), (-1.1, 0, tall + 0.5), m['led'], 0.01)
    # fans (airflow along X)
    def sfan(x):
        box((2.6, wd + 0.5, tall - 0.6), (x, 0, tall / 2 + 0.3), m['blk2'], 0.3)
        fan((x + 1.4, 0, tall / 2 + 0.3), min(wd, tall) * 0.46, 9, mat("blade", (0.05, 0.05, 0.055), 0, 0.5), m['blk2'], m['blk'], axis='X', mt_led=m['led'], frame=True, depth=1.1)
    sfan(4.2)
    if dual: sfan(-6.5 + 0.0)
    finish_export(os.path.join(out, name + ".fbx"))

def cooler_aio(out):
    reset(); m = M()
    box((7.8, 7.8, 0.4), (0, 0, 0.2), mat("cu", (0.75, 0.45, 0.2), 1.0, 0.25), 0.05)
    cyl(3.7, 4.2, (0, 0, 2.5), m['blk2'], 'Z', 0.3, 56)
    cyl(3.3, 0.14, (0, 0, 4.62), m['dsil'], 'Z', 0.02, 56)
    ring(2.9, 2.3, 0.12, (0, 0, 4.68), m['led'], 'Z', 56)
    cyl(1.7, 0.1, (0, 0, 4.7), m['blk'], 'Z', 0.02, 40)
    for y in (-1.5, 1.5): cyl(0.65, 4.2, (-4.4, y, 2.2), m['blk'], 'X', 0.1, 20)
    finish_export(os.path.join(out, "SM_COOL_AIO.fbx"))

def radiator(name, n, out):
    reset(); m = M()
    Ln = 14 * n - 0.0
    box((Ln, 12.2, 2.8), (0, 0, 1.4), m['blk2'], 0.25)
    rf = box((0.12, 12.0, 2.4), (-Ln / 2 + 1.3, 0, 1.4), mat("fin", (0.25, 0.25, 0.28), 0.9, 0.4), 0.0)
    ar = rf.modifiers.new("a", 'ARRAY'); ar.count = int(Ln * 1.2); ar.relative_offset_displace[0] = 6
    bpy.context.view_layer.objects.active = rf; bpy.ops.object.modifier_apply(modifier="a")
    for i in range(n):
        x = -Ln / 2 + 7 + i * 14
        fan((x, 0, 2.8 + 0.5), 5.6, 9, mat("blade", (0.05, 0.05, 0.055), 0, 0.5), m['blk2'], m['blk'], mt_led=m['led'], frame=True, depth=1.0)
    finish_export(os.path.join(out, name + ".fbx"))

# ------------------------------------------------------------------ RAM
def ram(name, server, out):
    reset(); m = M()
    pcb = mat("pcb", (0.01, 0.07, 0.03), 0.1, 0.5)
    box((13.3, 3.1, 0.18), (0, 0, 0), pcb, 0.01)
    box((12.7, 0.22, 0.2), (0, -1.46, 0), m['gold'], 0.0)
    box((0.3, 0.4, 0.3), (-1.3, -1.46, 0), pcb, 0.0)
    if server:
        for s in (-1, 1):
            for k in range(9): box((1.2, 0.9, 0.12), (-5.2 + k * 1.3, 0.2, s * 0.15), m['blk2'], 0.02)
        box((8.0, 1.0, 0.2), (0, 1.3, 0), m['sil'], 0.0)
    else:
        spr = mat("spr", (0.1, 0.1, 0.12), 0.85, 0.3)
        for s in (-1, 1):
            box((12.9, 2.7, 0.22), (-0.1, 0.1, s * 0.26), spr, 0.07)
            box((9.0, 0.5, 0.05), (-0.1, 0.18, s * 0.39), m['sil'], 0.0)
        box((12.9, 0.2, 0.7), (-0.1, 1.5, 0), spr, 0.06)
        box((12.4, 0.1, 0.5), (-0.1, 1.62, 0), m['led'], 0.0)
    finish_export(os.path.join(out, name + ".fbx"))

# ------------------------------------------------------------------ storage
def nvme(out):
    reset(); m = M()
    box((8.0, 2.2, 0.16), (0, 0, 0.08), mat("pcb", (0.01, 0.07, 0.03), 0.1, 0.5), 0.0)
    box((1.8, 1.7, 0.14), (2.4, 0, 0.23), m['blk2'], 0.02)
    box((1.6, 1.3, 0.12), (0.2, 0, 0.22), m['blk2'], 0.02)
    box((1.6, 1.3, 0.12), (-1.8, 0, 0.22), m['blk2'], 0.02)
    box((5.4, 1.95, 0.05), (0.3, 0, 0.31), mat("lbl", (0.2, 0.2, 0.25), 0.3, 0.4), 0.0)
    box((5.4, 0.5, 0.06), (0.3, 0.2, 0.33), m['led'], 0.0)
    box((0.3, 2.0, 0.2), (-3.9, 0, 0.1), m['gold'], 0.0)
    finish_export(os.path.join(out, "SM_NVME.fbx"))

def sata(out):
    reset(); m = M()
    box((10.0, 7.0, 0.7), (0, 0, 0.35), mat("cas", (0.45, 0.46, 0.5), 0.95, 0.35), 0.12)
    box((8.4, 5.4, 0.05), (-0.2, 0, 0.72), mat("lbl", (0.03, 0.03, 0.04), 0.2, 0.5), 0.0)
    box((5.4, 1.0, 0.04), (-0.2, 0, 0.75), m['led'], 0.0)
    box((0.5, 1.6, 0.45), (5.0, 1.6, 0.35), m['blk'], 0.03)
    box((0.5, 3.3, 0.45), (5.0, -1.4, 0.35), m['blk'], 0.03)
    finish_export(os.path.join(out, "SM_SATA.fbx"))

def hdd(out):
    reset(); m = M()
    box((14.7, 10.1, 2.6), (0, 0, 1.3), mat("cas", (0.58, 0.59, 0.62), 1.0, 0.38), 0.2)
    box((14.7, 10.1, 0.08), (0, 0, 2.62), mat("cas2", (0.4, 0.41, 0.44), 1.0, 0.3), 0.0)
    box((8.6, 6.9, 0.03), (-0.8, 0, 2.68), m['wht'], 0.0)
    box((7.0, 0.7, 0.03), (-0.8, 1.4, 2.72), m['led'], 0.0)
    for y in (-0.2, -1.2): box((6.0, 0.2, 0.03), (-0.8, y, 2.72), m['blk'], 0.0)
    for x in (-6.4, 6.4):
        for y in (-4.2, 4.2): cyl(0.36, 0.08, (x, y, 2.66), m['sil'], 'Z', 0.02, 6)
    box((0.3, 3.2, 0.85), (7.3, -1.1, 1.0), m['blk'], 0.03)
    box((0.3, 1.6, 0.85), (7.3, 2.5, 1.0), m['blk'], 0.03)
    finish_export(os.path.join(out, "SM_HDD.fbx"))

# ------------------------------------------------------------------ PSU
def psu(out):
    reset(); m = M()
    body = mat("psub", (0.03, 0.031, 0.036), 0.55, 0.45)
    box((15.0, 14.0, 8.6), (0, 0, 4.3), body, 0.3)
    # fan grill rings on top
    ring(6.3, 6.0, 0.12, (1.0, 0, 8.65), m['sil'], 'Z', 64)
    ring(4.4, 4.1, 0.12, (1.0, 0, 8.65), m['dsil'], 'Z', 64)
    ring(2.5, 2.2, 0.12, (1.0, 0, 8.65), m['sil'], 'Z', 48)
    cyl(1.1, 0.14, (1.0, 0, 8.67), m['dsil'], 'Z', 0.02, 32)
    for a in (0, 90): box((12.4, 0.3, 0.1), (1.0, 0, 8.64), m['sil'], 0.0, (0, 0, a))
    # rear honeycomb + inlet + switch
    for r in range(3):
        for c in range(8):
            box((0.4, 0.9, 1.05), (-7.45, -5.3 + c * 1.15 + (r % 2) * 0.5, 1.4 + r * 1.7), m['blk'], 0.05)
    box((0.5, 3.8, 2.6), (-7.5, 5.2, 6.1), m['blk'], 0.1)
    box((0.5, 1.5, 2.3), (-7.5, -5.4, 6.1), m['wht'], 0.1)
    box((0.3, 0.9, 0.9), (-7.7, -5.4, 6.5), m['red'], 0.03)
    # modular face
    for r in range(2):
        for c in range(6):
            box((0.4, 1.5, 1.5), (7.5, -5.0 + c * 1.95, 2.2 + r * 3.1), m['blk'] if c % 2 else m['dsil'], 0.06)
    # label
    box((9.0, 0.08, 4.2), (0, 7.04, 4.3), m['wht'], 0.0)
    box((5.0, 0.1, 0.9), (-1.0, 7.08, 4.9), m['led'], 0.0)
    box((6.0, 0.1, 0.4), (-1.0, 7.08, 3.5), m['blk'], 0.0)
    cyl(0.7, 0.08, (3.5, 7.07, 3.3), m['gold'], 'Y', 0.01, 24)
    finish_export(os.path.join(out, "SM_PSU.fbx"))

# ------------------------------------------------------------------ cases
def case_tower(name, front, out):
    reset(); m = M()
    body = mat("body", (0.035, 0.037, 0.042), 0.3, 0.5)
    trim = mat("trim", (0.012, 0.012, 0.014), 0.3, 0.6)
    led = mat("led", (0.2, 0.7, 1.0), 0.0, 0.3, 4.0)
    # shell: floor, roof, back-wall (motherboard tray), rear, front
    box((45, 21, 0.9), (0, 0, 0.45), body, 0.1)
    roof = box((45, 21, 0.9), (0, 0, 45.55), body, 0.1)
    for k in range(6): box((1.0, 14, 0.2), (-14 + k * 3, 0, 46.05), trim, 0.03)
    box((45, 0.9, 46), (0, -10.05, 23), body, 0.1)
    box((44, 0.25, 45), (0, -9.55, 23), mat("tray", (0.02, 0.02, 0.024), 0.4, 0.5), 0.0)
    box((8, 0.25, 8), (-9.5, -9.45, 26), mat("cut", (0.004, 0.004, 0.005), 0, 0.7), 0.0)
    rear = box((0.9, 21, 46), (-22.05, 0, 23), body, 0.1)
    cut(rear, [box((1.6, 8.0, 12.0), (-22.05, -5.0, 34.0), trim, 0)])
    for k in range(7): box((0.3, 2.0, 1.6), (-22.0, -2.5, 10.0 + k * 1.95), m['dsil'], 0.04)
    fan((-20.3, 3.5, 36.0), 5.4, 7, mat("blade", (0.05, 0.05, 0.055), 0, 0.5), m['blk2'], m['blk'], axis='X', mt_led=led, frame=True, depth=2.2)
    fr = box((0.9, 21, 46), (22.05, 0, 23), body, 0.1)
    if front == 0:
        for k in range(18): box((0.3, 0.3, 41), (22.6, -8.5 + k, 23), m['dsil'], 0.04)
        box((0.3, 19, 43), (22.45, 0, 23), mat("hole", (0.004, 0.004, 0.005), 0, 0.7), 0.0)
    elif front == 1:
        box((0.4, 19, 43), (22.5, 0, 23), trim, 0.08)
        box((0.25, 0.6, 38), (22.8, 8.0, 23), led, 0.02)
    else:
        box((0.3, 19, 43), (22.45, 0, 23), mat("hole", (0.004, 0.004, 0.005), 0, 0.7), 0.0)
        for k in range(3):
            fan((20.0, 0, 11 + k * 12.0), 5.4, 9, mat("blade", (0.05, 0.05, 0.055), 0, 0.5), m['blk2'], m['blk'], axis='-X', mt_led=led, frame=True, depth=2.2)
    cyl(0.9, 0.5, (22.4, 6.5, 44.0), m['sil'], 'X', 0.05, 28)
    box((0.5, 1.0, 0.6), (22.4, 3.2, 44), m['blue'], 0.05)
    box((0.5, 1.0, 0.6), (22.4, 4.4, 44), m['blue'], 0.05)
    box((0.3, 8.0, 0.5), (22.9, -7.0, 4.0), led, 0.02)
    finish_export(os.path.join(out, name + ".fbx"))

def case_panel(out):
    reset(); m = M()
    body = mat("body", (0.035, 0.037, 0.042), 0.3, 0.5)
    edge = mat("trim", (0.012, 0.012, 0.014), 0.2, 0.4)
    led = mat("led", (0.2, 0.7, 1.0), 0.0, 0.3, 3.0)
    box((45, 0.5, 1.6), (0, 10.55, 45.0), edge, 0.08)
    box((45, 0.5, 1.6), (0, 10.55, 1.0), edge, 0.08)
    box((1.6, 0.5, 46), (-21.7, 10.55, 23), edge, 0.08)
    box((1.6, 0.5, 46), (21.7, 10.55, 23), edge, 0.08)
    box((36, 19, 0.7), (-4.0, 0, 10.4), body, 0.1)
    box((8, 19, 0.7), (14.0, 0, 10.4), body, 0.1)
    box((0.3, 0.3, 8.0), (13.0, 9.6, 6.0), led, 0.02)
    box((24, 0.2, 0.3), (-2.0, 9.9, 10.9), led, 0.02)
    finish_export(os.path.join(out, "SM_CASE_PANEL.fbx"))

def case_frame(L, name, out):
    reset(); m = M()
    al = mat("alu", (0.55, 0.57, 0.6), 0.9, 0.35)
    for sx in (-1, 1):
        for sy in (-1, 1):
            box((2.0, 2.0, 24), (sx * (L / 2 - 1), sy * 15.5, 12), al, 0.12)
            box((3.0, 3.0, 0.8), (sx * (L / 2 - 1), sy * 15.5, -0.4), m['blk'], 0.1)
    box((L, 34, 0.5), (0, 0, 5.2), mat("plate", (0.12, 0.12, 0.13), 0.8, 0.45), 0.05)
    for sy in (-1, 1):
        box((L, 2.0, 2.0), (0, sy * 15.5, 23), al, 0.12)
        box((L, 2.0, 2.0), (0, sy * 15.5, 6), al, 0.12)
        box((2.0, 34, 2.0), (sy * (L / 2 - 1), 0, 23), al, 0.12)
        box((2.0, 34, 2.0), (sy * (L / 2 - 1), 0, 6), al, 0.12)
    h = box((2.2, 2.2, 0.14), (-L / 2 + 5, -10, 5.5), m['blk'], 0.0)
    ar = h.modifiers.new("a", 'ARRAY'); ar.count = int(L / 5) - 1; ar.relative_offset_displace[0] = 2.27
    ar2 = h.modifiers.new("b", 'ARRAY'); ar2.count = 5; ar2.relative_offset_displace[0] = 0; ar2.use_relative_offset = False; ar2.use_constant_offset = True; ar2.constant_offset_displace = (0, 5, 0)
    bpy.context.view_layer.objects.active = h; bpy.ops.object.modifier_apply(modifier="a"); bpy.ops.object.modifier_apply(modifier="b")
    finish_export(os.path.join(out, name + ".fbx"))

if __name__ == "__main__":
    out = sys.argv[sys.argv.index("--") + 1]
    only = sys.argv[sys.argv.index("--") + 2:] 
    jobs = {
        "mb": lambda: [motherboard("SM_MB_ATX", 24.4, 30.5, 4, out), motherboard("SM_MB_MATX", 24.4, 24.4, 4, out), motherboard("SM_MB_ITX", 17.0, 17.0, 2, out)],
        "cpu": lambda: [cpu("SM_CPU_INTEL", False, out), cpu("SM_CPU_AMD", True, out)],
        "cool": lambda: [cooler_stock(out), cooler_tower("SM_COOL_TOWER", False, out), cooler_tower("SM_COOL_DUAL", True, out), cooler_aio(out), radiator("SM_RAD_2", 2, out), radiator("SM_RAD_3", 3, out)],
        "ram": lambda: [ram("SM_RAM", False, out), ram("SM_RAM_SRV", True, out)],
        "stor": lambda: [nvme(out), sata(out), hdd(out)],
        "psu": lambda: [psu(out)],
        "case": lambda: [case_tower("SM_CASE_T0", 0, out), case_tower("SM_CASE_T1", 1, out), case_tower("SM_CASE_T2", 2, out), case_panel(out), case_frame(86, "SM_FRAME_6", out), case_frame(98, "SM_FRAME_8", out)],
    }
    for k, f in jobs.items():
        if not only or k in only:
            f()
    print("MISC_DONE")
