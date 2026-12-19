import sys, math, os
sys.path.insert(0, os.path.dirname(__file__))
from lib import *

def build_gpu(name, L, T, fans, style, shroud, shroud2, accent, out_dir=None):
    """style: plain, stripes, flat, frame (gaming cards); ribbed, vents, fins, band (passive datacenter cards)"""
    reset()
    dc = fans == 0
    HL = L / 2
    W = 10.6
    Y0, Y1 = -4.85, W / 2          # shroud extent in Y; the PCIe tab sticks out below Y0
    YC = (Y0 + Y1) / 2
    shr = mat("shr", shroud, 0.75 if dc or style == 'frame' else 0.3, 0.38)
    shr2 = mat("shr2", shroud2, 0.8, 0.3)
    metal = mat("sil", (0.55, 0.56, 0.6), 0.95, 0.25)
    fin = mat("fin", (0.5, 0.52, 0.56), 0.9, 0.35)
    cu = mat("cu", (0.8, 0.4, 0.2), 1.0, 0.25)
    black = mat("blk", (0.01, 0.01, 0.012), 0.2, 0.6)
    acc = mat("acc", accent, 0.0, 0.35, 0.0)
    led = mat("led", accent, 0.0, 0.3, 5.0)
    pcb = mat("pcb", (0.01, 0.07, 0.03), 0.1, 0.5)
    gold = mat("gold", (0.85, 0.62, 0.14), 1.0, 0.25)
    blade = mat("blade", (0.13, 0.135, 0.15), 0.0, 0.42)
    back = mat("bpl", tuple(c * 0.8 for c in shroud), 0.85, 0.3)

    # backplate + PCB
    box((L - 0.4, Y1 - Y0 - 0.1, 0.28), (0, YC, 0.14), back, 0.07)
    box((L * 0.28, 1.6, 0.30), (-L * 0.1, YC, 0.15), acc, 0.04)
    box((L - 1.0, Y1 - Y0 - 0.3, 0.22), (0.1, YC, 0.39), pcb, 0.02)
    # PCIe edge connector: a PCB tongue with separate gold fingers and the key notch
    x0 = -HL + 1.15
    ty0 = -5.72
    notch = x0 + 2.15
    for a, b in ((x0, notch - 0.14), (notch + 0.14, x0 + 8.9)):
        box((b - a, Y0 - ty0 + 0.5, 0.22), ((a + b) / 2, (ty0 + Y0 + 0.5) / 2, 0.39), pcb, 0.02)
        n = int((b - a - 0.1) / 0.36)
        st = (b - a) / n
        boxes([((st * 0.6, 0.72, 0.3), (a + st * (k + 0.5), ty0 + 0.42, 0.39)) for k in range(n)], gold)

    # heatsink: bright fin stack, visible through the open sides of the shroud
    fz0, fz1 = 0.5, (T - 0.55 if dc else T - 1.3)
    nf = int((L - 2.0) / 0.42)
    boxes([((0.13, Y1 - Y0 - 0.5, fz1 - fz0), (-HL + 1.0 + k * (L - 2.0) / (nf - 1), YC, (fz0 + fz1) / 2)) for k in range(nf)], fin)
    if not dc:
        for z in (1.05, fz1 - 0.55):
            cyl(0.24, L - 2.6, (0.1, Y1 - 0.2, z), cu, 'X', 0.04, 14)
            cyl(0.24, L - 2.6, (0.1, Y0 + 0.2, z), cu, 'X', 0.04, 14)

    zt0, zt1 = T - 0.7, T
    if not dc:
        step = (L - 2.6) / fans
        R = min(4.62, step * 0.5 - 0.2)
        cxs = [-HL + 1.3 + step * (i + 0.5) for i in range(fans)]
        if fans == 1: cxs = [HL - 1.0 - R - 0.9]
        c = 0.35 if style == 'flat' else 1.1
        a, b = -HL + 0.1, HL - 0.1
        top = poly([(a + c, Y0), (b - c, Y0), (b, Y0 + c), (b, Y1 - c), (b - c, Y1), (a + c, Y1), (a, Y1 - c), (a, Y0 + c)],
                   zt0, zt1, shr, 0.14)
        cut(top, [cyl(R, 8, (cx, YC, T), shr, 'Z', 0, 64) for cx in cxs])
        box((0.9, Y1 - Y0, T - 0.45), (a + 0.45, YC, 0.3 + (T - 0.45) / 2), shr, 0.15)
        box((1.3, Y1 - Y0, T - 0.45), (b - 0.65, YC, 0.3 + (T - 0.45) / 2), shr, 0.2)
        for i in range(fans - 1):
            mx = (cxs[i] + cxs[i + 1]) / 2
            for y in (Y0 + 0.2, Y1 - 0.2):
                poly([(mx - 1.7, T - 0.3), (mx + 1.7, T - 0.3), (mx + 0.7, 0.55), (mx - 0.7, 0.55)],
                     y - 0.22, y + 0.22, shr2 if style == 'frame' else shr, 0.06, axis='Y')
        for i, cx in enumerate(cxs):
            cyl(R + 0.05, 0.2, (cx, YC, T - 1.2), black, 'Z', 0, 64)      # dark fan well
            fan((cx, YC, T - 0.66), R * 0.97, 7 if style == 'flat' else 9 if style != 'frame' else 11, blade, shr2, shr2, mt_led=led, frame=False, depth=0.95)
            if style == 'frame':
                ring(R + 0.3, R - 0.02, 0.2, (cx, YC, T + 0.03), shr2, 'Z', 64)
                ring(R + 0.12, R - 0.04, 0.3, (cx, YC, T + 0.03), led, 'Z', 64)
            elif style != 'flat': ring(R + 0.16, R - 0.04, 0.14, (cx, YC, T + 0.02), led, 'Z', 64)
        Z1 = T + 0.16
        if style == 'plain':
            for i in range(fans - 1):
                mx = (cxs[i] + cxs[i + 1]) / 2
                for s in (-1, 1):
                    yo = YC + s * (Y1 - YC - 0.05)
                    yi = YC + s * (Y1 - YC - 1.9)
                    poly([(mx - 2.0, yo), (mx + 2.0, yo), (mx + 0.35, yi), (mx - 0.35, yi)], T - 0.05, Z1, shr2, 0.05)
                    box((1.5, 0.2, 0.12), (mx, YC + s * (Y1 - YC - 0.6), T + 0.2), acc, 0.03)
        elif style == 'stripes':
            # long coloured racing stripes down both edges
            for s in (-1, 1):
                box((L - 3.0, 0.42, 0.2), (0, YC + s * (Y1 - YC - 0.32), T + 0.07), acc, 0.05)
            for i in range(fans - 1):
                mx = (cxs[i] + cxs[i + 1]) / 2
                for s in (-1, 1):
                    for q in (-0.55, 0.55):
                        box((0.38, 2.0, 0.2), (mx + q, YC + s * (Y1 - YC - 1.5), T + 0.07), acc, 0.04, rot=(0, 0, s * 28))
        elif style == 'flat':
            # plain slab with one thin light line
            box((L * 0.42, 0.22, 0.14), (0, Y0 + 0.42, T + 0.04), led, 0.03)
        elif style == 'frame':
            # bright metal V / X frame between the fans
            for i in range(fans - 1):
                mx = (cxs[i] + cxs[i + 1]) / 2
                for s in (-1, 1):
                    yo = YC + s * (Y1 - YC)
                    poly([(mx - 2.5, yo), (mx - 1.5, yo), (mx + 0.25, YC), (mx - 0.75, YC)], T - 0.05, Z1 + 0.04, shr2, 0.05)
                    poly([(mx + 2.5, yo), (mx + 1.5, yo), (mx - 0.25, YC), (mx + 0.75, YC)], T - 0.05, Z1 + 0.04, shr2, 0.05)
            for x in (a + 0.55, b - 0.6):
                box((0.55, Y1 - Y0 - 2.2, 0.22), (x, YC, T + 0.06), shr2, 0.06)
        if fans == 1:
            fx = (a + cxs[0] - R) / 2
            w = (cxs[0] - R - a) / 2 - 0.25
            poly([(fx - w, Y0 + 0.5), (fx + w * 0.3, Y0 + 0.5), (fx + w, YC), (fx + w * 0.3, Y1 - 0.5), (fx - w, Y1 - 0.5)], T - 0.05, Z1, shr2, 0.05)
            for k in range(3):
                box((0.28, 4.6, 0.12), (fx - w + 0.5 + k * 0.75, YC, T + 0.2), acc, 0.03)
    else:
        # passive datacenter cards: no fans, the server blows air through them
        for y in (Y0 + 0.2, Y1 - 0.2):
            box((L - 0.2, 0.4, T - 0.5), (0, y, 0.3 + (T - 0.5) / 2), shr, 0.1)
        lbl = mat("lbl", (0.9, 0.9, 0.88), 0, 0.5)
        if style == 'ribbed':
            box((L - 0.2, Y1 - Y0, 0.6), (0, YC, T - 0.3), shr, 0.15)
            for k in range(5):
                box((L - 7.0, 0.55, 0.3), (0, YC - 3.2 + k * 1.6, T + 0.08), shr2, 0.1)
            box((2.6, Y1 - Y0 - 1.2, 0.18), (HL - 2.0, YC, T + 0.06), lbl, 0.02)
            box((0.6, Y1 - Y0 - 0.6, 0.22), (-HL + 2.0, YC, T + 0.07), acc, 0.04)
        elif style == 'vents':
            lid = box((L - 0.2, Y1 - Y0, 0.6), (0, YC, T - 0.3), shr, 0.15)
            cut(lid, [box((0.55, 3.3, 3), (-HL + 5.0 + k * 1.3, YC + s * 2.4, T), black, 0) for k in range(int((L - 14) / 1.3)) for s in (-1, 1)])
            for q in lid.data.polygons: q.use_smooth = False
            box((5.6, Y1 - Y0 - 2.4, 0.2), (HL - 4.2, YC, T + 0.06), shr2, 0.06)
            box((3.6, 1.2, 0.24), (HL - 4.2, YC + 1.2, T + 0.1), acc, 0.04)
        elif style == 'fins':
            # open top: a wall of fins with two clamp bars
            boxes([((L - 3.0, 0.2, 0.75), (0, Y0 + 0.75 + k * (Y1 - Y0 - 1.5) / 17, T - 0.36)) for k in range(18)], fin)
            for x in (-HL + 0.95, HL - 0.95):
                box((1.8, Y1 - Y0, 0.75), (x, YC, T - 0.37), shr, 0.12)
            for x in (-L * 0.17, L * 0.17):
                box((2.3, Y1 - Y0, 0.3), (x, YC, T + 0.1), shr, 0.08)
                box((0.55, Y1 - Y0 - 1.0, 0.14), (x, YC, T + 0.3), acc, 0.03)
        elif style == 'band':
            box((L - 0.2, Y1 - Y0, 0.6), (0, YC, T - 0.3), shr, 0.15)
            box((L * 0.3, Y1 - Y0 + 0.1, 0.24), (-L * 0.08, YC, T + 0.06), acc, 0.04)
            boxes([((0.34, Y1 - Y0 - 2.6, 0.22), (L * 0.14 + k * 0.95, YC, T + 0.07)) for k in range(8)], shr2)
            box((2.4, 3.2, 0.2), (HL - 1.9, YC, T + 0.07), lbl, 0.03)

    # edge LED logo strip
    box((L * 0.3, 0.16, 0.42), (-L * 0.05, Y1 + 0.02, T - 0.38), led, 0.03)
    # I/O bracket with ports and vent slots
    br = box((0.28, 12.2, T + 0.8), (-HL - 0.05, 0.4, (T + 0.8) / 2 - 0.05), metal, 0.05)
    ports = []
    for y, w in ((4.2, 1.6), (2.4, 1.6), (0.6, 1.6), (-1.6, 2.1)):
        ports.append(box((2, w, 0.7), (-HL, y, 1.5), black, 0))
    cut(br, ports)
    slots = [box((2, 0.55, T - 2.6), (-HL, 4.9 - k * 1.25, (T + 2.3) / 2), black, 0) for k in range(8)]
    cut(br, slots)
    for y, w in ((4.2, 1.5), (2.4, 1.5), (0.6, 1.5), (-1.6, 2.0)):
        box((0.9, w - 0.1, 0.62), (-HL + 0.4, y, 1.5), black, 0.05)
    # power connectors on the top (+Y) edge, with visible pin holes
    pw = 3 if T > 5 else 2 if T > 4 else 1
    pins = []
    for k in range(pw):
        x = HL - 3.4 - k * 4.4
        box((3.9, 1.6, 2.2), (x, Y1 - 0.05, T - 1.0), black, 0.12)
        for i in range(4):
            for j in range(2):
                pins.append(((0.58, 0.12, 0.58), (x - 1.35 + i * 0.9, Y1 + 0.78, T - 1.5 + j * 0.95)))
    boxes(pins, gold)
    return finish_export(os.path.join(out_dir, name + ".fbx"))

if __name__ == "__main__":
    out_dir = sys.argv[sys.argv.index("--") + 1]
    D = (0.022, 0.024, 0.028)
    NV, AMD, INTEL = (0.13, 0.52, 0.0), (0.92, 0.015, 0.02), (0.0, 0.09, 1.0)
    G, S = (0.09, 0.095, 0.1), (0.50, 0.52, 0.56)
    specs = [
        # id               length thick fans style      shroud                 second colour          accent (always the brand colour)
        ("nv_gtx1660s",    19.0, 3.8, 1, 'plain',   D,                     G,                     NV),
        ("nv_rtx3060",     23.5, 3.8, 2, 'plain',   (0.36, 0.38, 0.41),    (0.12, 0.13, 0.14),    NV),
        ("nv_rtx5060ti",   23.0, 3.8, 2, 'stripes', D,                     G,                     NV),
        ("nv_rtx3070",     24.0, 4.0, 2, 'frame',   (0.035, 0.037, 0.042), S,                     NV),
        ("nv_rtx5070",     24.5, 4.0, 2, 'frame',   (0.05, 0.052, 0.058),  (0.20, 0.21, 0.23),    NV),
        ("nv_rtx5070ti",   29.0, 4.6, 3, 'plain',   D,                     G,                     NV),
        ("nv_rtx5080",     30.0, 4.6, 2, 'frame',   (0.02, 0.021, 0.024),  (0.30, 0.31, 0.34),    NV),
        ("nv_rtx3090",     30.0, 5.4, 3, 'frame',   (0.015, 0.016, 0.018), S,                     NV),
        ("nv_rtx4090",     30.0, 5.4, 3, 'plain',   (0.74, 0.75, 0.77),    (0.42, 0.44, 0.48),    NV),
        ("nv_rtx5090",     30.5, 4.6, 2, 'frame',   (0.012, 0.012, 0.014), (0.42, 0.43, 0.46),    NV),
        ("nv_pro6000",     30.5, 4.6, 2, 'flat',    (0.015, 0.016, 0.018), (0.06, 0.065, 0.07),   NV),
        ("amd_rx580",      24.0, 3.8, 2, 'stripes', D,                     (0.07, 0.07, 0.075),   AMD),
        ("amd_rx9060xt",   24.0, 3.8, 2, 'plain',   (0.06, 0.062, 0.066),  (0.16, 0.165, 0.175),  AMD),
        ("amd_rx9070",     28.0, 4.6, 3, 'stripes', (0.62, 0.63, 0.65),    (0.30, 0.31, 0.33),    AMD),
        ("amd_rx6800xt",   27.0, 5.0, 3, 'stripes', (0.05, 0.05, 0.055),   (0.3, 0.31, 0.33),     AMD),
        ("amd_rx9070xt",   30.0, 5.0, 3, 'plain',   D,                     G,                     AMD),
        ("intel_b570",     23.0, 3.8, 2, 'plain',   D,                     G,                     INTEL),
        ("intel_b580",     27.0, 4.2, 2, 'flat',    (0.012, 0.03, 0.10),   (0.04, 0.07, 0.18),    INTEL),
        ("intel_b70",      27.0, 4.0, 2, 'stripes', (0.04, 0.043, 0.05),   (0.12, 0.125, 0.135),  INTEL),
        ("nv_l40s",        27.0, 3.8, 0, 'ribbed',  (0.10, 0.11, 0.12),    (0.24, 0.25, 0.27),    NV),
        ("nv_h100",        27.0, 3.8, 0, 'vents',   (0.72, 0.53, 0.19),    (0.45, 0.33, 0.11),    NV),
        ("nv_h200",        27.0, 3.8, 0, 'vents',   (0.42, 0.44, 0.47),    (0.20, 0.21, 0.23),    NV),
        ("nv_b200",        30.0, 3.8, 0, 'fins',    (0.03, 0.032, 0.036),  (0.1, 0.1, 0.11),      NV),
        ("nv_b300",        30.0, 3.8, 0, 'ribbed',  (0.025, 0.027, 0.03),  (0.12, 0.125, 0.135),  NV),
        ("nv_rubin",       30.0, 3.8, 0, 'band',    (0.015, 0.016, 0.018), (0.45, 0.47, 0.5),     NV),
        ("amd_mi300x",     30.0, 3.8, 0, 'fins',    (0.02, 0.02, 0.024),   (0.1, 0.1, 0.11),      AMD),
        ("amd_mi355x",     30.0, 3.8, 0, 'ribbed',  (0.12, 0.125, 0.135),  (0.03, 0.03, 0.034),   AMD),
        ("amd_mi455x",     30.0, 3.8, 0, 'band',    (0.02, 0.02, 0.024),   (0.45, 0.46, 0.49),    AMD),
        ("intel_gaudi3",   30.0, 3.8, 0, 'band',    (0.55, 0.57, 0.6),     (0.2, 0.21, 0.23),     INTEL),
    ]
    for i, L, T, f, st, a, b, c in specs:
        build_gpu("SM_GPU_" + i, L, T, f, st, a, b, c, out_dir)
    print("GPU_DONE")
