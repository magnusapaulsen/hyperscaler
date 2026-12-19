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
def mb_socket(m, x, y):
    box((6.2, 6.2, 0.5), (x, y, 0.7), m['sil'], 0.08)
    box((4.6, 4.6, 0.12), (x, y, 1.0), mat("sock", (0.25, 0.25, 0.27), 0.3, 0.5), 0.02)
    boxes([((0.34, 0.34, 0.06), (x - 1.8 + i * 0.6, y - 1.8 + j * 0.6, 1.08)) for i in range(7) for j in range(7)
           if not (2 <= i <= 4 and 2 <= j <= 4)], m['gold'])
    box((6.0, 0.35, 0.45), (x, y + 3.15, 1.05), m['sil'], 0.06)
    box((0.35, 5.2, 0.35), (x + 3.3, y + 0.2, 1.1), m['sil'], 0.05)

def mb_ramslot(m, x, y, i):
    body = m['blk'] if i % 2 else m['dsil']
    box((0.95, 13.8, 0.85), (x, y, 0.95), body, 0.06)
    box((0.22, 12.9, 0.06), (x, y, 1.4), m['gold'], 0.0)
    for s in (-1, 1): box((0.95, 0.6, 1.3), (x, y + s * 6.95, 1.15), m['wht'], 0.06)

def mb_x16(m, x, y, along_y=False):
    """A full-length GPU slot: black channel, gold contacts, bright steel armour, end latch."""
    def b(sx, sy, dx, dy, sz, z, mt, bev):
        if along_y: box((sy, sx, sz), (x + dy, y + dx, z), mt, bev)
        else: box((sx, sy, sz), (x + dx, y + dy, z), mt, bev)
    b(8.9, 1.2, 0, 0, 1.1, 1.05, m['blk'], 0.06)
    b(8.2, 0.34, 0, 0, 0.06, 1.62, m['gold'], 0.0)
    b(0.22, 0.6, -2.3, 0, 0.12, 1.64, m['blk'], 0.0)
    b(8.9, 0.28, 0, -0.72, 1.3, 1.15, m['sil'], 0.03)
    b(8.9, 0.28, 0, 0.72, 1.3, 1.15, m['sil'], 0.03)
    b(0.8, 1.7, 4.75, 0, 1.6, 1.3, m['wht'], 0.1)

def mb_traces(W, H, segs):
    tr = mat("trace", (0.07, 0.075, 0.085), 0.4, 0.5)
    boxes([(((w, h, 0.04)), (x, y, 0.51)) for (w, h, x, y) in segs], tr)

def mb_m2(m, x, y, along_y=False):
    """A place for an M.2 drive, centred on (x, y): socket at one end, the outline on the board, a post with its screw at the other."""
    def p(dx, dy): return (x - dy, y + dx) if along_y else (x + dx, y + dy)
    def b(sx, sy, sz, dx, dy, z, mt, bev): box((sy, sx, sz) if along_y else (sx, sy, sz), (*p(dx, dy), z), mt, bev)
    b(0.95, 2.35, 0.85, -4.05, 0, 0.9, m['blk'], 0.05)
    b(0.1, 1.9, 0.2, -3.6, 0, 1.0, m['gold'], 0.0)
    tr = mat("trace", (0.07, 0.075, 0.085), 0.4, 0.5)
    for s in (-1, 1): b(7.2, 0.1, 0.04, 0.2, s * 1.1, 0.52, tr, 0.0)
    cyl(0.42, 0.46, (*p(4.0, 0), 0.72), m['gold'], 'Z', 0.04, 20)
    cyl(0.36, 0.2, (*p(4.0, 0), 1.2), m['sil'], 'Z', 0.04, 16)

def motherboard(name, W, H, ramslots, out, server=False):
    reset(); m = M()
    pcb = mat("pcbsrv" if server else "pcb", (0.015, 0.15, 0.05) if server else (0.012, 0.012, 0.016), 0.15, 0.45)
    snk = mat("snksrv", (0.55, 0.57, 0.6), 0.9, 0.33) if server else mat("snk", (0.07, 0.07, 0.08), 0.85, 0.33)
    if server: m['led'] = mat("srvled", (0.55, 0.57, 0.6), 0.9, 0.3)
    top = -H * 0.2
    box((W, H, 0.5), (0, 0, 0.25), pcb, 0.08)
    mb_traces(W, H, [(W * 0.7, 0.14, 0, H / 2 - 0.5 - k * 0.45) for k in range(3)] +
                    [(0.14, H * 0.3, W * 0.14 + k * 0.45, H * 0.16) for k in range(4)])
    Io = 2.3 if server else 3.6
    ix0, ix1 = -W / 2 + 0.2, -W / 2 + 0.2 + Io
    # I/O cover with a light strip, ports on the board edge
    box((Io, 15.2, 4.6), ((ix0 + ix1) / 2, top - 0.3, 2.5), m['blk2'], 0.45)
    box((0.7, 10.0, 0.14), (ix1 - 0.9, top - 0.3, 4.84), m['led'], 0.03)
    for k in range(4):
        for r in range(2):
            col = m['blue'] if k % 2 else m['sil']
            box((0.5, 1.45, 0.95), (-W / 2 - 0.02, top - 6.4 + k * 1.75, 1.3 + r * 2.1), col, 0.05)
            box((0.56, 1.15, 0.6), (-W / 2 - 0.02, top - 6.4 + k * 1.75, 1.3 + r * 2.1), m['blk'], 0.0)
    box((0.5, 1.9, 1.7), (-W / 2 - 0.02, top + 2.7, 1.8), m['sil'], 0.06)
    box((0.56, 1.45, 1.2), (-W / 2 - 0.02, top + 2.7, 1.8), m['blk'], 0.0)
    for k in range(3):
        cyl(0.42, 0.5, (-W / 2 - 0.02, top + 3.4 + k * 1.4, 3.8), (m['acc'], m['red'], m['blue'])[k], 'X', 0.02, 16)
    # VRM heatsinks: left of the socket and in front of it, with cooling ridges
    sw = 2.8 if W > 20 else 1.6
    sx = ix1 + sw / 2 + 0.05
    if not server:
        box((sw, 12.8, 2.6), (sx, top, 1.8), snk, 0.12)
        for k in range(9): box((sw, 0.62, 0.9), (sx, top - 5.6 + k * 1.4, 3.45), snk, 0.12)
        tx0 = sx + sw / 2 + 0.3
        tw = W * 0.42
        box((tw, 3.0, 2.2), (tx0 + tw / 2, top - 7.2, 1.6), snk, 0.12)
        nr = int(tw / 1.3)
        for k in range(nr): box((0.62, 3.0, 0.9), (tx0 + 0.6 + k * (tw - 1.2) / (nr - 1), top - 7.2, 3.05), snk, 0.12)
    if W > 20 and not server:
        for k in range(5): box((1.2, 1.2, 1.0), (sx + sw / 2 + 0.85, top - 4.0 + k * 2.0, 1.0), mat("choke", (0.2, 0.2, 0.22), 0.6, 0.45), 0.1)
    mb_socket(m, 0, top)
    for i in range(ramslots): mb_ramslot(m, W * 0.27 + i * 1.3, top, i)
    if server:
        # the second bank of memory, the other side of a much bigger socket
        for i in range(4): mb_ramslot(m, -5.2 - i * 1.25, top + 0.4, i)
        fr = box((8.6, 8.6, 0.7), (0, top, 0.85), mat("carrier", (0.95, 0.35, 0.02), 0.2, 0.4), 0.1)
        cut(fr, [box((6.3, 6.3, 3), (0, top, 0.85), m['blk'], 0)])
    # GPU slots: exactly one on mATX / ITX, two on ATX
    mb_x16(m, -6.4, 6.5)
    if H > 28: mb_x16(m, -6.4, 12.9)
    # M.2 slots: one above the first GPU slot, on ATX a second between the two GPU slots
    if server or W < 20:
        my = (top + 3.3 + 5.6) / 2
        mw = min(1.9, 5.6 - (top + 3.3) - 0.3)
        box((7.6, mw, 0.6), (-4.2 if W > 20 else -2.6, my, 0.8), snk, 0.15)
    else:
        mb_m2(m, -3.9, 1.7 if H > 28 else 2.9)
        if H > 28: mb_m2(m, -3.9, 9.7)
    # chipset heatsink
    cx, cy = W * 0.28, H * 0.33
    box((5.0, 5.0, 1.2), (cx, cy, 1.1), snk, 0.35)
    box((3.0, 3.0, 0.4), (cx, cy, 1.85), snk, 0.15, (0, 0, 45))
    box((1.7, 1.7, 0.1), (cx, cy, 2.09), m['led'], 0.02, (0, 0, 45))
    # 24-pin, SATA, front header, battery, mounting holes
    box((1.5, 6.4, 2.1), (W / 2 - 0.9, 1.0, 1.5), m['wht'], 0.1)
    boxes([((0.42, 0.34, 0.1), (W / 2 - 1.22 + i * 0.64, -1.75 + j * 0.5, 2.58)) for i in range(2) for j in range(12)], m['blk'])
    for k in range(4): box((0.9, 1.9, 1.0), (W / 2 - 6 + k * 1.1, H / 2 - 1.3, 0.9), m['blk2'], 0.05)
    box((5.0, 1.6, 2.0), (-W * 0.12, -H / 2 + 1.0, 1.3), m['blk'], 0.08)
    cyl(1.0, 0.75, (1.4, 3.7, 0.9), m['sil'], 'Z', 0.06, 28)
    for k in range(6):
        cyl(0.5, 0.12, ((1 if k % 2 else -1) * (W / 2 - 1.0), (k // 2 - 1) * (H / 2 - 1.3), 0.53), m['gold'], 'Z', 0.02, 16)
    finish_export(os.path.join(out, name + ".fbx"))

# open-rig mining board: CPU + 2 RAM slots at the -X end, then 8 GPU slots in a row
MINING = dict(W=52.0, H=18.5, socket=(-20.6, -3.7), ram_x=(-15.6, -14.1), ram_y=-1.2,
              slot_x=tuple(-9.9 + 4.55 * i for i in range(8)), slot_y=2.6)
def motherboard_mining(name, out):
    reset(); m = M(); C = MINING
    W, H = C['W'], C['H']
    pcb = mat("pcb", (0.012, 0.012, 0.016), 0.15, 0.45)
    snk = mat("snk", (0.07, 0.07, 0.08), 0.85, 0.33)
    box((W, H, 0.5), (0, 0, 0.25), pcb, 0.08)
    mb_traces(W, H, [(38.0, 0.14, 6.0, -4.6 - k * 0.5) for k in range(4)])
    sx, sy = C['socket']
    mb_socket(m, sx, sy)
    # VRM sink behind the socket, I/O block in the back corner
    box((8.0, 2.4, 2.2), (sx, 6.4, 1.6), snk, 0.12)
    for k in range(6): box((0.6, 2.4, 0.9), (sx - 3.3 + k * 1.32, 6.4, 3.05), snk, 0.12)
    box((2.6, 7.6, 3.2), (-W / 2 + 1.5, 4.2, 2.1), m['blk2'], 0.35)
    for k in range(4):
        box((0.5, 1.5, 1.1), (-W / 2 - 0.02, 1.7 + k * 1.75, 1.6), m['blue'] if k % 2 else m['sil'], 0.05)
    for i, x in enumerate(C['ram_x']): mb_ramslot(m, x, C['ram_y'], i)
    # the eight GPU slots, each on a light outline pad with its own status LED
    pad = mat("trace", (0.07, 0.075, 0.085), 0.4, 0.5)
    for x in C['slot_x']:
        box((2.9, 11.6, 0.06), (x, C['slot_y'], 0.52), pad, 0.0)
        mb_x16(m, x, C['slot_y'], along_y=True)
        box((1.2, 0.55, 0.3), (x, -4.0, 0.65), m['led'], 0.08)
    mb_m2(m, -12.2, 2.0, along_y=True)
    # power inputs along the front edge: one per pair of cards
    for k in range(4):
        x = -5.3 + k * 9.1
        box((4.2, 1.6, 1.9), (x, -H / 2 + 1.3, 1.4), mat("pwr", (0.85, 0.62, 0.05), 0.0, 0.45), 0.1)
        boxes([((0.55, 0.55, 0.1), (x - 1.35 + i * 0.9, -H / 2 + 0.95 + j * 0.7, 2.37)) for i in range(4) for j in range(2)], m['blk'])
    box((1.5, 6.4, 2.1), (W / 2 - 1.0, 2.6, 1.5), m['wht'], 0.1)
    box((3.6, 3.6, 1.1), (W / 2 - 3.0, -5.4, 1.05), snk, 0.3)
    cyl(1.0, 0.75, (-10.6, -7.4, 0.9), m['sil'], 'Z', 0.06, 28)
    for x in (-W / 2 + 0.9, -8.5, 9.5, W / 2 - 0.9):
        for y in (-H / 2 + 0.8, H / 2 - 0.8):
            cyl(0.45, 0.12, (x, y, 0.53), m['gold'], 'Z', 0.02, 16)
    finish_export(os.path.join(out, name + ".fbx"))

# ------------------------------------------------------------------ CPU
def cpu_amd(name, server, out):
    reset(); m = M()
    pcb = mat("pcb", (0.015, 0.13, 0.05), 0.15, 0.45)
    ihs = mat("ihs", (0.72, 0.73, 0.77), 0.9, 0.32)
    txt = mat("print", (0.12, 0.12, 0.13), 0.3, 0.6)
    cap = mat("cap", (0.55, 0.4, 0.12), 0.8, 0.4)
    if not server:
        box((4.0, 4.0, 0.2), (0, 0, 0.1), pcb, 0.04)
        box((3.25, 3.25, 0.36), (0, 0, 0.37), ihs, 0.16)
        boxes([((0.16, 0.26, 0.1), (x, s * 1.83, 0.25)) for x in (-1.0, -0.6, 0.6, 1.0) for s in (-1, 1)], cap)
        box((2.1, 0.24, 0.03), (0, 0.75, 0.565), txt, 0.0)
        box((1.5, 0.15, 0.03), (-0.3, 0.25, 0.565), txt, 0.0)
        box((1.8, 0.15, 0.03), (-0.15, -0.1, 0.565), txt, 0.0)
        box((2.1, 0.22, 0.03), (0, -0.75, 0.565), m['red'], 0.0)
        poly([(-1.95, -1.95), (-1.35, -1.95), (-1.95, -1.35)], 0.19, 0.25, m['gold'], 0.0)
    else:
        # EPYC: a big rectangular lid in its orange carrier
        car = mat("carrier", (0.95, 0.35, 0.02), 0.2, 0.4)
        fr = box((5.6, 6.6, 0.42), (0, 0, 0.21), car, 0.12)
        box((1.6, 0.9, 0.42), (0, 3.7, 0.21), car, 0.12)
        box((4.7, 5.7, 0.5), (0, 0, 0.27), pcb, 0.04)
        box((4.1, 5.0, 0.42), (0, 0, 0.66), ihs, 0.18)
        box((2.9, 0.32, 0.03), (0, 1.5, 0.885), txt, 0.0)
        box((2.2, 0.2, 0.03), (-0.35, 0.8, 0.885), txt, 0.0)
        box((2.6, 0.2, 0.03), (-0.15, 0.3, 0.885), txt, 0.0)
        box((2.9, 0.32, 0.03), (0, -1.5, 0.885), m['red'], 0.0)
    finish_export(os.path.join(out, name + ".fbx"))

def cpu(name, amd, out):
    reset(); m = M()
    pcb = mat("pcb", (0.02, 0.16, 0.07) if not amd else (0.015, 0.11, 0.05), 0.15, 0.45)
    base = box((4.0, 4.0, 0.2), (0, 0, 0.1), pcb, 0.04)
    ihs = mat("ihs", (0.72, 0.73, 0.77), 0.9, 0.32)
    cap = mat("cap", (0.55, 0.4, 0.12), 0.8, 0.4)
    if amd:
        a, n, d = 1.82, 0.42, 1.28
        pts = [(-d, -a), (-n, -a), (-n, -1.32), (n, -1.32), (n, -a), (d, -a), (a, -d), (a, -n), (1.32, -n), (1.32, n), (a, n), (a, d),
               (d, a), (n, a), (n, 1.32), (-n, 1.32), (-n, a), (-d, a), (-a, d), (-a, n), (-1.32, n), (-1.32, -n), (-a, -n), (-a, -d)]
        poly(pts, 0.2, 0.55, ihs, 0.05)
        boxes([((0.2, 0.28, 0.14), p) for p in ((-0.18, -1.6, 0.27), (0.18, -1.6, 0.27), (-0.18, 1.6, 0.27), (0.18, 1.6, 0.27))] +
              [((0.28, 0.2, 0.14), p) for p in ((-1.6, -0.18, 0.27), (-1.6, 0.18, 0.27), (1.6, -0.18, 0.27), (1.6, 0.18, 0.27))], cap)
    else:
        c = 0.35
        def oct_(h): return [(-h + c, -h), (h - c, -h), (h, -h + c), (h, h - c), (h - c, h), (-h + c, h), (-h, h - c), (-h, -h + c)]
        poly(oct_(1.72), 0.2, 0.33, ihs, 0.04)
        poly(oct_(1.42), 0.3, 0.55, ihs, 0.09)
    txt = mat("print", (0.12, 0.12, 0.13), 0.3, 0.6)
    box((1.9, 0.2, 0.03), (0, 0.55, 0.56), txt, 0.0)
    box((1.3, 0.14, 0.03), (-0.3, 0.1, 0.56), txt, 0.0)
    box((1.9, 0.18, 0.03), (0, -0.4, 0.56), m['red'] if amd else m['blue'], 0.0)
    poly([(-1.95, -1.95), (-1.35, -1.95), (-1.95, -1.35)], 0.19, 0.25, m['gold'], 0.0)
    finish_export(os.path.join(out, name + ".fbx"))

# ------------------------------------------------------------------ coolers
def cooler_stock(out):
    reset(); m = M()
    alu = mat("fin", (0.62, 0.64, 0.68), 0.9, 0.35)
    cyl(1.9, 2.0, (0, 0, 1.0), mat("cu", (0.8, 0.4, 0.2), 1.0, 0.25), 'Z', 0.08, 40)
    nf = 28
    for k in range(nf):
        outer, inner = [], []
        for i in range(6):
            t = i / 5
            r = 1.75 + t * 2.7
            ang = k * 2 * math.pi / nf + 0.55 * t * t
            hw = 0.085 / r
            outer.append((r * math.cos(ang - hw), r * math.sin(ang - hw)))
            inner.append((r * math.cos(ang + hw), r * math.sin(ang + hw)))
        poly(outer + inner[::-1], 0.15, 1.85, alu, 0.0)
    cyl(4.0, 0.14, (0, 0, 1.92), m['blk'], 'Z', 0.0, 56)
    fan((0, 0, 2.45), 3.85, 7, mat("blade", (0.13, 0.135, 0.15), 0, 0.42), m['blk2'], m['blk'], mt_led=m['led'], frame=False, depth=0.95)
    ring(4.5, 3.98, 1.05, (0, 0, 2.42), m['blk2'], 'Z', 64)
    for k in range(4):
        ang = 45 + k * 90
        c_, s_ = math.cos(math.radians(ang)), math.sin(math.radians(ang))
        box((1.5, 0.75, 0.55), (c_ * 4.85, s_ * 4.85, 2.55), m['blk2'], 0.1, (0, 0, ang))
        cyl(0.33, 2.7, (c_ * 5.35, s_ * 5.35, 1.35), m['wht'], 'Z', 0.05, 16)
        cyl(0.62, 0.55, (c_ * 5.35, s_ * 5.35, 2.72), m['blk'], 'Z', 0.1, 24)
    finish_export(os.path.join(out, "SM_COOL_STOCK.fbx"))

def square_fan(m, x0, x1, S, zc, blades=9):
    """120mm-style fan facing +X: open square frame, round opening, visible blades."""
    xc = (x0 + x1) / 2
    fr = box((x1 - x0, S, S), (xc, 0, zc), m['blk2'], 0.3)
    cut(fr, [cyl(S * 0.465, 20, (xc, 0, zc), m['blk2'], 'X', 0, 64)])
    fan((xc, 0, zc), S * 0.45, blades, mat("blade", (0.16, 0.165, 0.18), 0, 0.42), m['blk2'], m['blk'], axis='X', mt_led=m['led'], frame=False, depth=(x1 - x0) * 0.7)
    for sy in (-1, 1):
        for sz in (-1, 1):
            cyl(0.42, 0.14, (x1 + 0.02, sy * S * 0.43, zc + sz * S * 0.43), m['acc'], 'X', 0.03, 16)

def cooler_tower(name, dual, out):
    reset(); m = M()
    tall = 16.0 if dual else 14.5; wd = 12.0 if dual else 10.0
    finm = mat("fin", (0.65, 0.66, 0.7), 0.9, 0.35)
    cu = mat("cu", (0.85, 0.38, 0.15), 0.8, 0.3)
    box((6.6, 6.0, 1.2), (-0.3, 0, 0.6), m['sil'], 0.15)
    stacks = [(-2.9, 2.85), (-12.95, -5.9)] if dual else [(-6.0, 2.85)]
    z0 = 3.6
    for (a, b) in stacks:
        nz = int((tall - z0) / 0.46)
        boxes([((b - a, wd, 0.16), ((a + b) / 2, 0, z0 + k * 0.46)) for k in range(nz + 1)], finm)
        box((b - a + 0.1, wd + 0.1, 0.45), ((a + b) / 2, 0, tall + 0.25), m['blk2'], 0.12)
        box(((b - a) * 0.6, 0.55, 0.1), ((a + b) / 2, 0, tall + 0.5), m['led'], 0.02)
        for k in range(3):
            px = a + (b - a) * (k + 0.5) / 3
            bx = -2.3 + k * 2.0
            for s in (-1, 1):
                yo = s * wd * 0.33
                tube([(bx, 0, 0.75), (bx, s * 2.3, 0.85), ((bx + px) / 2, s * (wd * 0.33 + 0.5), 2.2), (px, yo, z0), (px, yo, tall * 0.6), (px, yo, tall + 0.5)], 0.38, cu)
                cyl(0.55, 0.3, (px, yo, tall + 0.6), m['sil'], 'Z', 0.1, 20)
    S = wd + 0.4
    square_fan(m, 3.0, 5.95, S, tall + 0.3 - S / 2)
    if dual: square_fan(m, -5.75, -3.05, S - 0.4, tall + 0.1 - S / 2)
    finish_export(os.path.join(out, name + ".fbx"))

def cooler_aio(out):
    reset(); m = M()
    box((7.8, 7.8, 0.4), (0, 0, 0.2), mat("cu", (0.75, 0.45, 0.2), 1.0, 0.25), 0.05)
    cyl(3.7, 4.2, (0, 0, 2.5), m['blk2'], 'Z', 0.45, 56)
    ring(3.78, 3.55, 0.35, (0, 0, 1.3), m['acc'], 'Z', 56)
    cyl(3.25, 0.14, (0, 0, 4.62), m['blk'], 'Z', 0.02, 56)
    ring(3.05, 2.45, 0.14, (0, 0, 4.7), m['led'], 'Z', 56)
    for k in range(3):   # water-drop style logo
        cyl(0.55 - k * 0.12, 0.12, (k * 0.75 - 0.6, 0, 4.72), m['led'], 'Z', 0.02, 28)
    for y in (-1.5, 1.5):
        cyl(0.88, 1.3, (-3.9, y, 2.2), m['sil'], 'X', 0.1, 6)
        cyl(0.68, 2.2, (-5.4, y, 2.2), m['blk'], 'X', 0.1, 20)
        for k in range(3): ring(0.76, 0.6, 0.18, (-4.9 - k * 0.6, y, 2.2), m['dsil'], 'X', 20)
    finish_export(os.path.join(out, "SM_COOL_AIO.fbx"))

def radiator(name, n, out):
    reset(); m = M()
    Ln = 14 * n
    finm = mat("fin", (0.5, 0.52, 0.56), 0.9, 0.4)
    for s in (-1, 1):
        box((1.3, 12.2, 2.8), (s * (Ln / 2 - 0.65), 0, 1.4), m['blk2'], 0.25)
    box((Ln - 2.4, 12.2, 0.3), (0, 0, 2.65), m['blk2'], 0.08)
    box((Ln - 2.4, 12.2, 0.3), (0, 0, 0.15), m['blk2'], 0.08)
    box((Ln - 2.5, 11.0, 2.3), (0, 0, 1.4), m['blk'], 0.0)
    nf = int((Ln - 2.8) / 0.42)
    boxes([((0.14, 12.0, 2.25), (-Ln / 2 + 1.5 + k * (Ln - 3.0) / (nf - 1), 0, 1.4)) for k in range(nf)], finm)
    for i in range(n):
        x = -Ln / 2 + 7 + i * 14
        S = 12.2
        fr = box((S, S, 1.2), (x, 0, 3.35), m['blk2'], 0.25)
        cut(fr, [cyl(5.75, 10, (x, 0, 3.35), m['blk2'], 'Z', 0, 64)])
        cyl(5.8, 0.1, (x, 0, 2.86), m['blk'], 'Z', 0, 64)
        fan((x, 0, 3.4), 5.6, 9, mat("blade", (0.15, 0.155, 0.17), 0, 0.42), m['blk2'], m['blk'], mt_led=m['led'], frame=False, depth=1.0)
        ring(5.95, 5.7, 0.14, (x, 0, 3.98), m['led'], 'Z', 64)
    finish_export(os.path.join(out, name + ".fbx"))

# ------------------------------------------------------------------ RAM
def dimm_pcb(m, pcb):
    notch = -1.3
    box((13.3, 2.75, 0.18), (0, 0.175, 0), pcb, 0.0)
    for a, b in ((-6.65, notch - 0.17), (notch + 0.17, 6.65)):
        box((b - a, 0.4, 0.18), ((a + b) / 2, -1.36, 0), pcb, 0.0)
        n = int((b - a - 0.2) / 0.3); st = (b - a - 0.2) / n
        boxes([((st * 0.6, 0.36, 0.24), (a + 0.1 + st * (k + 0.5), -1.37, 0)) for k in range(n)], m['gold'])

def ram(name, server, out):
    reset(); m = M()
    if server:
        pcb = mat("pcb", (0.015, 0.17, 0.055), 0.1, 0.5)
        dimm_pcb(m, pcb)
        for s in (-1, 1):
            for row in (-0.55, 0.8):
                for k in range(10):
                    if k in (4, 5) and row < 0: continue
                    box((1.02, 1.02, 0.12), (-5.55 + k * 1.234, row, s * 0.15), m['blk2'], 0.02)
            box((2.1, 1.15, 0.13), (0, -0.55, s * 0.155), m['sil'], 0.02)
        box((4.2, 0.75, 0.05), (2.6, 0.8, 0.235), m['wht'], 0.0)
        box((3.0, 0.16, 0.03), (2.6, 0.8, 0.27), m['blk'], 0.0)
    else:
        pcb = mat("pcb", (0.01, 0.07, 0.03), 0.1, 0.5)
        dimm_pcb(m, pcb)
        spr = mat("spr", (0.1, 0.1, 0.12), 0.85, 0.3)
        pts = [(-6.6, -0.95), (6.6, -0.95), (6.6, 1.05), (6.1, 1.5), (2.7, 1.5), (2.2, 1.15), (-2.2, 1.15), (-2.7, 1.5), (-6.1, 1.5), (-6.6, 1.05)]
        for s in (-1, 1):
            poly(pts, s * 0.09, s * 0.36, spr, 0.05)
            z = s * 0.385
            box((4.4, 0.55, 0.05), (0, 0.1, z), m['sil'], 0.0)
            for x in (-4.6, -3.85, 3.85, 4.6):
                box((0.28, 1.5, 0.05), (x, 0.15, z), m['sil'], 0.0, (0, 0, -32))
        poly([(-6.2, 1.1), (6.2, 1.1), (6.2, 1.7), (2.75, 1.7), (2.25, 1.36), (-2.25, 1.36), (-2.75, 1.7), (-6.2, 1.7)], -0.27, 0.27, m['led'], 0.06)
    finish_export(os.path.join(out, name + ".fbx"))

# ------------------------------------------------------------------ storage
def nvme(out):
    reset(); m = M()
    pcb = mat("pcb", (0.015, 0.13, 0.05), 0.1, 0.5)
    b = box((7.75, 2.2, 0.16), (0.125, 0, 0.08), pcb, 0.0)
    cut(b, [cyl(0.34, 2, (4.0, 0, 0.08), pcb, 'Z', 0, 24)])
    notch = 0.5
    for a, c in ((-1.1, notch - 0.13), (notch + 0.13, 1.1)):
        box((0.3, c - a, 0.16), (-3.9, (a + c) / 2, 0.08), pcb, 0.0)
        n = max(2, int((c - a) / 0.2)); st = (c - a) / n
        boxes([((0.42, st * 0.6, 0.21), (-3.83, a + st * (k + 0.5), 0.08)) for k in range(n)], m['gold'])
    box((1.25, 1.25, 0.14), (-2.55, 0, 0.23), m['sil'], 0.03)
    for x in (-0.55, 1.95):
        box((2.2, 1.75, 0.13), (x, 0, 0.225), m['blk2'], 0.03)
    box((1.9, 1.3, 0.03), (-0.55, 0, 0.305), m['wht'], 0.0)
    box((1.5, 0.28, 0.03), (-0.55, 0.28, 0.33), m['led'], 0.0)
    box((1.2, 0.14, 0.03), (-0.55, -0.28, 0.33), m['blk'], 0.0)
    finish_export(os.path.join(out, "SM_NVME.fbx"))

def sata(out):
    reset(); m = M()
    box((10.0, 7.0, 0.7), (0, 0, 0.35), mat("cas", (0.2, 0.21, 0.23), 0.8, 0.4), 0.14)
    box((7.6, 5.3, 0.05), (-0.4, 0, 0.72), m['wht'], 0.0)
    box((7.6, 1.5, 0.06), (-0.4, 1.9, 0.725), m['led'], 0.0)
    for y, w in ((-0.2, 4.6), (-1.0, 3.4), (-1.8, 5.4)): box((w, 0.28, 0.06), (-3.6 + w / 2, y, 0.73), m['blk'], 0.0)
    for x in (-4.45, 4.3):
        for y in (-3.0, 3.0): cyl(0.26, 0.08, (x, y, 0.72), m['sil'], 'Z', 0.02, 12)
    for y, w, n in ((1.6, 1.6, 7), (-1.4, 3.3, 15)):
        box((0.5, w, 0.45), (5.0, y, 0.35), m['blk'], 0.03)
        boxes([((0.42, w / n * 0.55, 0.1), (5.07, y - w / 2 + w / n * (k + 0.5), 0.58)) for k in range(n)], m['gold'])
    finish_export(os.path.join(out, "SM_SATA.fbx"))

def ssd_server(out):
    reset(); m = M()
    body = mat("cas2", (0.6, 0.62, 0.66), 0.9, 0.32)
    box((10.0, 7.0, 1.5), (0, 0, 0.75), body, 0.16)
    boxes([((6.4, 0.22, 0.14), (-1.2, -2.75 + k * 0.62, 1.55)) for k in range(10)], mat("cas", (0.3, 0.31, 0.34), 0.8, 0.45))
    box((2.0, 5.6, 0.06), (3.6, 0, 1.52), m['wht'], 0.0)
    box((0.45, 4.6, 0.05), (4.1, 0, 1.56), m['red'], 0.0)
    for k, w in enumerate((3.6, 2.6, 4.2)): box((0.2, w, 0.05), (3.4 - k * 0.42, 0, 1.56), m['blk'], 0.0)
    box((0.5, 5.0, 0.6), (5.1, 0, 0.6), m['blk'], 0.03)
    boxes([((0.42, 0.14, 0.1), (5.2, -2.3 + k * 0.242, 0.95)) for k in range(20)], m['gold'])
    finish_export(os.path.join(out, "SM_SSD_SRV.fbx"))

def psu_server(out):
    reset(); m = M()
    body = mat("psusrv", (0.58, 0.6, 0.64), 0.9, 0.34)
    b = box((17.0, 7.4, 4.1), (0, 0, 2.05), body, 0.15)
    # intake end: fan behind a honeycomb, pull handle, release tab
    box((0.4, 7.2, 3.9), (-8.6, 0, 2.05), m['blk2'], 0.08)
    for r in range(3):
        for c in range(4):
            cyl(0.46, 0.3, (-8.85, -3.0 + c * 1.1 + (r % 2) * 0.5, 0.95 + r * 1.1), m['blk'], 'X', 0.0, 6)
    box((0.5, 1.6, 2.2), (-8.8, 2.4, 2.05), m['blk'], 0.08)
    for z in (0.75, 3.35): box((2.4, 0.5, 0.45), (-9.9, 1.3, z), m['blk2'], 0.1)
    box((0.5, 0.5, 3.0), (-11.0, 1.3, 2.05), m['blk2'], 0.1)
    box((1.6, 0.6, 0.9), (-9.3, -3.1, 3.5), mat("tab", (0.95, 0.35, 0.02), 0.2, 0.4), 0.1)
    cyl(0.28, 0.3, (-8.9, 0.9, 3.55), mat("srvok", (0.1, 1.0, 0.3), 0, 0.3, 5.0), 'X', 0.02, 16)
    # label on the lid, gold edge connector out the back
    box((10.0, 5.6, 0.06), (0.8, 0, 4.12), m['wht'], 0.0)
    box((6.0, 1.2, 0.05), (-0.6, 1.3, 4.16), m['led'], 0.0)
    for k, w in enumerate((7.6, 5.4)): box((w, 0.3, 0.05), (0.2 - (7.6 - w) / 2, -0.6 - k * 0.8, 4.16), m['blk'], 0.0)
    cyl(1.0, 0.06, (4.6, 1.3, 4.16), m['gold'], 'Z', 0.01, 32)
    box((1.6, 5.6, 0.25), (9.2, 0, 1.1), mat("pcb", (0.015, 0.13, 0.05), 0.15, 0.45), 0.0)
    boxes([((1.1, 0.28, 0.34), (9.5, -2.5 + k * 0.5, 1.1)) for k in range(11)], m['gold'])
    finish_export(os.path.join(out, "SM_PSU_SRV.fbx"))

def hdd(out):
    reset(); m = M()
    cas = mat("cas", (0.3, 0.31, 0.34), 0.8, 0.45)
    lid = mat("cas2", (0.66, 0.67, 0.7), 0.8, 0.32)
    box((14.7, 10.1, 2.3), (0, 0, 1.15), cas, 0.2)
    poly([(-7.2, -4.9), (5.4, -4.9), (7.2, -3.0), (7.2, 3.0), (5.4, 4.9), (-7.2, 4.9)], 2.25, 2.55, lid, 0.08)
    ring(4.75, 4.3, 0.2, (-2.3, 0, 2.6), lid, 'Z', 64)
    cyl(1.25, 0.2, (-2.3, 0, 2.6), lid, 'Z', 0.06, 40)
    cyl(1.15, 0.2, (5.0, -2.6, 2.6), lid, 'Z', 0.06, 32)
    box((3.6, 5.0, 0.06), (4.5, 1.55, 2.57), m['wht'], 0.0)
    box((0.7, 4.4, 0.04), (5.6, 1.55, 2.61), m['led'], 0.0)
    for k, w in enumerate((3.6, 2.6, 4.0)): box((0.25, w, 0.04), (4.5 - k * 0.6, 1.55, 2.61), m['blk'], 0.0)
    for x, y in ((-6.6, -4.3), (-6.6, 4.3), (5.0, -4.35), (5.0, 4.45), (0.6, -4.45), (0.6, 4.45)):
        cyl(0.34, 0.1, (x, y, 2.58), m['dsil'], 'Z', 0.02, 6)
    for s in (-1, 1):
        for x in (-4.5, 0, 4.5): cyl(0.3, 0.1, (x, s * 5.06, 1.0), m['blk'], 'Y', 0.0, 16)
    for y, w, n in ((-1.1, 3.2, 15), (2.5, 1.6, 7)):
        box((0.3, w, 0.85), (7.3, y, 1.0), m['blk'], 0.03)
        boxes([((0.1, w / n * 0.55, 0.2), (7.47, y - w / 2 + w / n * (k + 0.5), 1.0)) for k in range(n)], m['gold'])
    finish_export(os.path.join(out, "SM_HDD.fbx"))

# ------------------------------------------------------------------ PSU
def psu(out):
    reset(); m = M()
    body = mat("psub", (0.035, 0.036, 0.042), 0.55, 0.45)
    b = box((15.0, 14.0, 8.6), (0, 0, 4.3), body, 0.3)
    cut(b, [cyl(6.35, 4.4, (1.0, 0, 8.6), body, 'Z', 0, 72)])
    cyl(6.3, 0.12, (1.0, 0, 6.48), m['blk'], 'Z', 0, 72)
    fan((1.0, 0, 7.4), 6.1, 9, mat("blade", (0.2, 0.205, 0.22), 0, 0.42), m['blk2'], m['blk'], mt_led=m['led'], frame=False, depth=1.4)
    for r in (6.25, 4.75, 3.25): ring(r + 0.09, r - 0.09, 0.14, (1.0, 0, 8.62), m['sil'], 'Z', 64)
    for a in (45, 135): box((12.8, 0.2, 0.12), (1.0, 0, 8.64), m['sil'], 0.0, (0, 0, a))
    # rear: honeycomb vent, AC inlet with prongs, rocker switch
    for r in range(4):
        for c in range(10):
            y = -6.0 + c * 1.25 + (r % 2) * 0.6
            cyl(0.56, 0.3, (-7.48, y, 1.05 + r * 1.08), m['blk'], 'X', 0.0, 6)
    box((0.5, 3.8, 2.6), (-7.5, 3.6, 6.6), m['blk'], 0.1)
    boxes([((0.2, 0.3, 0.9), (-7.78, 3.6 + dy, 6.6 + dz)) for dy, dz in ((-0.9, -0.3), (0.9, -0.3), (0, 0.55))], m['sil'])
    box((0.5, 2.0, 2.6), (-7.5, -3.6, 6.6), m['wht'], 0.1)
    box((0.4, 1.4, 1.1), (-7.68, -3.6, 7.2), m['red'], 0.08)
    # modular sockets on the front face
    pins = []
    for r in range(2):
        for c in range(5):
            y, z = -5.0 + c * 2.5, 2.4 + r * 3.0
            box((0.4, 2.1, 1.7), (7.5, y, z), m['dsil'], 0.06)
            pins += [((0.12, 0.38, 0.42), (7.72, y - 0.66 + i * 0.66, z - 0.36 + j * 0.72)) for i in range(3) for j in range(2)]
    boxes(pins, m['blk'])
    # side label with wattage stripe and efficiency badge
    for s in (-1, 1):
        box((11.0, 0.08, 5.0), (0, s * 7.04, 4.1), m['wht'], 0.0)
        box((6.0, 0.1, 1.3), (-1.8, s * 7.08, 5.2), m['led'], 0.0)
        box((6.0, 0.1, 0.4), (-1.8, s * 7.08, 3.4), m['blk'], 0.0)
        box((4.4, 0.1, 0.4), (-2.6, s * 7.08, 2.5), m['blk'], 0.0)
        cyl(1.25, 0.1, (3.6, s * 7.08, 3.6), m['gold'], 'Y', 0.01, 32)
    finish_export(os.path.join(out, "SM_PSU.fbx"))

# ------------------------------------------------------------------ cases
def case_interior(m, body):
    """What makes it read as a case: PSU basement, drive cage, standoffs, routing holes, slot covers, front-panel wiring."""
    steel = mat("cas", (0.20, 0.21, 0.23), 0.8, 0.4)
    brass = mat("gold", (0.85, 0.62, 0.14), 1.0, 0.25)
    rub = mat("blk", (0.012, 0.012, 0.014), 0.2, 0.6)
    hole = mat("hole", (0.004, 0.004, 0.005), 0, 0.7)
    # basement / PSU shroud, with a window on the open side for the PSU and one for the drives
    top = box((43.4, 19.6, 0.5), (0, 0.2, 10.4), body, 0.08)
    cut(top, [box((3.2, 6.5, 2), (1.0, -5.5, 10.4), body, 0)] +
             [box((9.0, 0.7, 2), (-13.5, 2.0 + k * 1.6, 10.4), body, 0) for k in range(4)])
    side = box((43.4, 0.5, 10.0), (0, 9.75, 5.4), body, 0.08)
    cut(side, [box((15.8, 2, 8.4), (-13.3, 9.75, 5.2), body, 0), box((13.4, 2, 8.6), (12.6, 9.75, 5.3), body, 0)])
    box((0.5, 19.0, 9.6), (-5.3, 0, 5.3), body, 0.08)
    # PSU bay: rubber feet it rests on
    for x in (-19.5, -7.5):
        for y in (-5.5, 5.5): box((1.8, 1.8, 0.35), (x, y, 1.05), rub, 0.1)
    # drive cage: two sleds, a 3.5 inch drive slides into each from the open side, its plugs towards the tray
    # (the numbers are the ones in DriveSlot() in TycoonActors.cpp)
    for x in (6.55, 18.65):
        pl = box((0.3, 15.4, 8.9), (x, 0, 5.4), steel, 0.05)
        cut(pl, [box((2, 2.6, 1.1), (x, y, z), steel, 0) for y in (-4.6, 0, 4.6) for z in (3.1, 7.4)])
    for z in (1.5, 5.8):
        box((11.7, 15.2, 0.22), (12.6, 0, z - 0.11), steel, 0.04)
        box((11.6, 0.45, 0.85), (12.6, 7.85, z + 0.2), rub, 0.1)
        box((3.0, 0.5, 0.45), (12.6, 8.1, z + 0.2), m['blue'], 0.08)
    # motherboard standoffs, brass
    for x in (-20.6, -9.5, 1.6):
        for z in (12.0, 26.0, 40.0):
            cyl(0.42, 0.75, (x, -9.2, z), brass, 'Y', 0.04, 6)
    # cable pass-throughs beside the board, with rubber grommets
    for z, h in ((15.5, 6.0), (25.0, 7.0), (35.0, 6.0)):
        box((2.9, 0.3, h + 0.9), (5.6, -9.42, z), rub, 0.12)
        box((1.6, 0.36, h - 0.5), (5.6, -9.40, z), hole, 0.05)
        box((0.14, 0.42, h - 0.9), (5.6, -9.38, z), rub, 0.02)
    for x in (-15.0, -3.0):
        box((5.6, 0.3, 1.7), (x, -9.42, 43.2), rub, 0.12)
        box((4.6, 0.36, 0.8), (x, -9.40, 43.2), hole, 0.05)
    # tie-down loops along the tray
    for z in (14, 20, 30, 38):
        box((0.5, 0.75, 1.5), (9.8, -9.2, z), steel, 0.08)
    # expansion slots: a bracket column inside the rear wall, each cover with its screw
    box((1.1, 14.4, 0.6), (-21.0, -2.0, 25.6), steel, 0.06)
    for k in range(7):
        z = 12.0 + k * 1.95
        cyl(0.28, 0.5, (-21.0, 4.3, z), m['sil'], 'X', 0.03, 6)
    # open-side flange with thumbscrew bosses, the lip the side panel closes onto
    box((44.0, 0.9, 1.1), (0, 9.95, 44.55), body, 0.08)
    box((1.1, 0.9, 34.0), (-21.0, 9.95, 27.5), body, 0.08)
    box((1.1, 0.9, 34.0), (21.0, 9.95, 27.5), body, 0.08)
    for z in (15, 39): cyl(0.6, 1.0, (-21.0, 10.0, z), m['sil'], 'Y', 0.06, 16)
    # roof rails for a radiator or top fans
    for y in (-3.5, 6.5):
        rail = box((30.0, 1.3, 0.35), (-3.0, y, 44.7), steel, 0.05)
        cut(rail, [box((2.6, 0.5, 2), (-15.0 + k * 3.6, y, 44.7), steel, 0) for k in range(8)])
    # front-panel wiring: buttons and USB run down the front and into the basement
    for i, c in enumerate(((0.012, 0.012, 0.014), (0.05, 0.2, 0.9), (0.6, 0.05, 0.03))):
        y = 6.3 - i * 0.55
        tube([(21.4, y, 43.4), (20.4, y, 39.0), (20.7, y - 0.4, 28.0), (20.2, y - 1.6, 17.0), (19.4, y - 2.6, 10.6)], 0.22,
             mat("wire%d" % i, c, 0, 0.7), 2)
    for z in (33.0, 21.0): box((1.3, 2.6, 0.5), (20.55, 5.5, z), rub, 0.1)

def case_tower(name, front, out):
    reset(); m = M()
    body = mat("body", (0.035, 0.037, 0.042), 0.3, 0.5)
    trim = mat("trim", (0.012, 0.012, 0.014), 0.3, 0.6)
    led = mat("led", (0.2, 0.7, 1.0), 0.0, 0.3, 4.0)
    dark = mat("hole", (0.004, 0.004, 0.005), 0, 0.7)
    # shell: floor, roof, back-wall (motherboard tray), rear, front
    box((45, 21, 0.9), (0, 0, 0.45), body, 0.1)
    box((45, 21, 0.9), (0, 0, 45.55), body, 0.1)
    case_interior(m, body)
    box((27, 15, 0.14), (-6, 0, 46.02), trim, 0.04)
    boxes([((0.55, 13.6, 0.1), (-18.3 + k * 1.3, 0, 46.1)) for k in range(20)], m['dsil'])
    box((45, 0.9, 46), (0, -10.05, 23), body, 0.1)
    box((44, 0.25, 45), (0, -9.55, 23), mat("tray", (0.02, 0.02, 0.024), 0.4, 0.5), 0.0)
    cutm = mat("cut", (0.004, 0.004, 0.005), 0, 0.7)
    box((8, 0.25, 8), (-9.5, -9.45, 26), cutm, 0.0)
    for z in (18, 25, 32): box((1.8, 0.25, 4.6), (13.5, -9.4, z), cutm, 0.0)
    rear = box((0.9, 21, 46), (-22.05, 0, 23), body, 0.1)
    cut(rear, [box((1.6, 8.0, 12.0), (-22.05, -5.0, 34.0), trim, 0),
               box((1.6, 13.6, 7.6), (-22.05, 0, 5.3), trim, 0)])
    for k in range(7): box((0.3, 12.0, 1.45), (-21.55, -2.0, 12.0 + k * 1.95), m['sil'], 0.04)
    fan((-20.3, 3.5, 36.0), 5.4, 7, mat("blade", (0.13, 0.135, 0.15), 0, 0.42), m['blk2'], m['blk'], axis='X', mt_led=led, frame=True, depth=2.2)
    fr = box((0.9, 21, 46), (22.05, 0, 23), body, 0.1)
    if front == 0:
        # classic office tower: two drive bays on top, slotted intake below
        for k in range(2):
            z = 39.2 - k * 4.7
            box((0.45, 16.6, 4.1), (22.6, 0, z), m['dsil'], 0.12)
            box((0.2, 14.4, 0.4), (22.86, 0, z + 0.5), dark, 0.0)
            box((0.3, 1.8, 0.6), (22.88, -6.0, z - 1.1), m['sil'], 0.04)
        box((0.3, 16.6, 25.5), (22.55, 0, 16.0), dark, 0.0)
        boxes([((0.3, 16.6, 0.75), (22.75, 0, 4.0 + k * 1.6)) for k in range(16)], m['dsil'])
    elif front == 1:
        box((0.55, 19, 40), (22.6, 0, 21.0), trim, 0.22)
        box((0.25, 0.7, 34), (22.95, 7.6, 21), led, 0.02)
        box((0.25, 5.0, 1.0), (22.95, -2.0, 36.0), m['sil'], 0.1)
    else:
        cut(fr, [cyl(5.7, 4, (22.05, 0, 9 + k * 12.3), body, 'X', 0, 64) for k in range(3)])
        for k in range(3):
            z = 9 + k * 12.3
            fan((20.9, 0, z), 5.5, 9, mat("blade", (0.16, 0.165, 0.18), 0, 0.42), m['blk2'], m['blk'], axis='X', mt_led=led, frame=False, depth=1.5)
            cyl(5.75, 0.15, (19.9, 0, z), dark, 'X', 0, 64)
            ring(5.95, 5.55, 0.25, (22.6, 0, z), led, 'X', 64)
    cyl(1.05, 0.5, (22.6, 6.5, 43.7), m['sil'], 'X', 0.08, 28)
    ring(0.75, 0.55, 0.2, (22.88, 6.5, 43.7), led, 'X', 28)
    box((0.5, 1.6, 0.65), (22.55, 1.6, 43.7), m['blue'], 0.05)
    box((0.5, 1.6, 0.65), (22.55, 3.6, 43.7), m['blue'], 0.05)
    cyl(0.42, 0.5, (22.55, -0.4, 43.7), m['blk'], 'X', 0.02, 16)
    box((0.3, 8.0, 0.5), (22.9, -6.0, 1.7), led, 0.02)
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
    box((43.4, 0.4, 10.0), (0, 10.5, 5.4), body, 0.1)
    box((0.3, 0.3, 8.0), (13.0, 10.75, 6.0), led, 0.02)
    box((24, 0.2, 0.3), (-2.0, 10.75, 10.3), led, 0.02)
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
    # raised GPU rails with one black clip per card position: the signature of a mining frame
    ncards = 8 if L > 90 else 6
    x0 = -L / 2 + 27.5
    for y in (-10.5, 10.5):
        box((L / 2 - 1 - x0, 1.6, 1.2), ((L / 2 - 1 + x0) / 2, y, 19.0), al, 0.1)
        for i in range(ncards):
            x = -L / 2 + 30.75 + i * 6.0
            box((0.7, 2.2, 2.1), (x - 1.0, y, 19.6), m['blk'], 0.12)
            box((0.7, 2.2, 2.1), (x + 1.0, y, 19.6), m['blk'], 0.12)
    box((2.0, 34, 1.2), (x0, 0, 19.0), al, 0.1)
    for sy in (-1, 1): box((2.0, 2.0, 16), (x0, sy * 15.5, 14), al, 0.12)
    h = box((2.2, 2.2, 0.14), (-L / 2 + 5, -10, 5.5), m['blk'], 0.0)
    ar = h.modifiers.new("a", 'ARRAY'); ar.count = int(L / 5) - 1; ar.relative_offset_displace[0] = 2.27
    ar2 = h.modifiers.new("b", 'ARRAY'); ar2.count = 5; ar2.relative_offset_displace[0] = 0; ar2.use_relative_offset = False; ar2.use_constant_offset = True; ar2.constant_offset_displace = (0, 5, 0)
    bpy.context.view_layer.objects.active = h; bpy.ops.object.modifier_apply(modifier="a"); bpy.ops.object.modifier_apply(modifier="b")
    finish_export(os.path.join(out, name + ".fbx"))

if __name__ == "__main__":
    out = sys.argv[sys.argv.index("--") + 1]
    only = sys.argv[sys.argv.index("--") + 2:] 
    jobs = {
        "rotor": lambda: [rotor("SM_ROTOR_%d" % n, n, out) for n in (7, 9, 11)],
        "mb": lambda: [motherboard("SM_MB_ATX", 24.4, 30.5, 4, out), motherboard("SM_MB_MATX", 24.4, 24.4, 4, out), motherboard("SM_MB_ITX", 17.0, 17.0, 2, out), motherboard_mining("SM_MB_MINING", out), motherboard("SM_MB_SERVER", 24.4, 30.5, 4, out, server=True)],
        "cpu": lambda: [cpu("SM_CPU_INTEL", False, out), cpu_amd("SM_CPU_AMD", False, out), cpu_amd("SM_CPU_EPYC", True, out)],
        "cool": lambda: [cooler_stock(out), cooler_tower("SM_COOL_TOWER", False, out), cooler_tower("SM_COOL_DUAL", True, out), cooler_aio(out), radiator("SM_RAD_2", 2, out), radiator("SM_RAD_3", 3, out)],
        "ram": lambda: [ram("SM_RAM", False, out), ram("SM_RAM_SRV", True, out)],
        "stor": lambda: [nvme(out), sata(out), hdd(out), ssd_server(out)],
        "psu": lambda: [psu(out), psu_server(out)],
        "case": lambda: [case_tower("SM_CASE_T0", 0, out), case_tower("SM_CASE_T1", 1, out), case_tower("SM_CASE_T2", 2, out), case_panel(out), case_frame(86, "SM_FRAME_6", out), case_frame(98, "SM_FRAME_8", out)],
    }
    for k, f in jobs.items():
        if not only or k in only:
            f()
    print("MISC_DONE")
