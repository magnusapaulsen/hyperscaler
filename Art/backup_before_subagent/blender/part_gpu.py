import sys, math, os
sys.path.insert(0, os.path.dirname(__file__))
from lib import *

def build_gpu(name, L, T, fans, dc=False, out_dir=None, prev=False):
    reset()
    HL = L / 2
    W = 10.6
    shr = mat("shr", (0.03, 0.03, 0.035), 0.3, 0.38)
    shr2 = mat("shr2", (0.07, 0.07, 0.08), 0.5, 0.3)
    metal = mat("sil", (0.55, 0.56, 0.6), 0.95, 0.25)
    dmetal = mat("dsil", (0.12, 0.12, 0.13), 0.9, 0.3)
    black = mat("blk", (0.01, 0.01, 0.012), 0.2, 0.6)
    acc = mat("acc", (0.4, 0.9, 0.05), 0.0, 0.35, 0.0)
    led = mat("led", (0.4, 0.9, 0.05), 0.0, 0.3, 5.0)
    pcb = mat("pcb", (0.01, 0.07, 0.03), 0.1, 0.5)
    gold = mat("gold", (0.85, 0.62, 0.14), 1.0, 0.25)
    blade = mat("blade", (0.04, 0.04, 0.045), 0.0, 0.5)
    back = mat("bpl", (0.09, 0.09, 0.1), 0.85, 0.3)
    # backplate
    box((L - 0.4, W - 0.3, 0.28), (0, 0, 0.14), back, 0.07)
    box((L * 0.28, 1.6, 0.30), (-L * 0.1, 0, 0.15), acc, 0.04)
    # PCB
    box((L - 2.2, W - 0.9, 0.2), (0.1, 0, 0.38), pcb, 0.02)
    # heatsink fins
    nf = int((L - 3) / 0.42)
    fin = box((0.1, W - 0.6, T - 1.0), (-HL + 1.6, 0, 0.5 + (T - 1.0) / 2), dmetal, 0.0)
    arr = fin.modifiers.new("a", 'ARRAY'); arr.count = nf; arr.relative_offset_displace[0] = 4.2
    bpy.context.view_layer.objects.active = fin; bpy.ops.object.modifier_apply(modifier="a")
    # shroud: rounded slab with fan openings
    sh = box((L - 0.2, W, T - 0.55), (0, 0, 0.55 + (T - 0.55) / 2), shr, 0.55, segs=4)
    if not dc:
        step = (L - 3.4) / fans
        R = min(4.55, step * 0.5 - 0.25)
        tools = []
        for i in range(fans):
            cx = -HL + 1.9 + step * (i + 0.5) + 0.4
            tools.append(cyl(R, 8, (cx, 0.1, T), shr, 'Z', 0, 64))
        cut(sh, tools)
        # slanted accent plates (angular "gaming" detailing)
        box((L * 0.18, 0.9, 0.18), (HL - 3.2, -W / 2 + 1.7, T + 0.02), shr2, 0.04, rot=(0, 0, 38))
        box((L * 0.18, 0.9, 0.18), (-HL + 3.4, W / 2 - 1.7, T + 0.02), shr2, 0.04, rot=(0, 0, -38))
        box((L - 1.0, 0.35, 0.22), (0, -W / 2 + 0.25, T + 0.03), acc, 0.05)
        for i in range(fans):
            cx = -HL + 1.9 + step * (i + 0.5) + 0.4
            fan((cx, 0.1, T - 0.75), R * 0.97, 11, blade, shr2, shr2, mt_led=led, frame=False)
            ring(R + 0.05, R - 0.1, 0.22, (cx, 0.1, T + 0.02), led, 'Z', 64)
    else:
        for k in range(14):
            box((0.4, W - 1.4, 0.3), (-HL + 3 + k * (L - 6) / 13, 0, T + 0.1), dmetal, 0.04)
        box((9, 3.4, 0.12), (0, 0, T + 0.25), mat("lbl", (0.9, 0.9, 0.88), 0, 0.5), 0.02)
    # edge LED strip
    box((L * 0.34, 0.12, 0.6), (-L * 0.05, W / 2 + 0.02, T * 0.6), led, 0.03)
    # I/O bracket
    br = box((0.28, 12.2, T + 0.8), (-HL - 0.05, 0.4, (T + 0.8) / 2 - 0.05), metal, 0.05)
    ports = []
    for y, w in ((4.2, 1.6), (2.4, 1.6), (0.6, 1.6), (-1.6, 2.1)):
        ports.append(box((2, w, 0.7), (-HL, y, 1.5), black, 0))
    cut(br, ports)
    slots = [box((2, 0.7, 1.7), (-HL, 5.2 - k * 1.25, T - 1.25), black, 0) for k in range(6)] if T > 3 else []
    if slots: cut(br, slots)
    for y, w in ((4.2, 1.5), (2.4, 1.5), (0.6, 1.5), (-1.6, 2.0)):
        box((0.9, w - 0.3, 0.45), (-HL + 0.5, y, 1.5), black, 0.05)
    # gold fingers + notch
    box((8.9, 0.24, 0.5), (-HL + 5.6, -W / 2 - 0.05, 0.55), gold, 0.03)
    # power connectors
    pw = 3 if T > 5 else 2 if T > 4 else 1
    for k in range(pw):
        x = HL - 3.4 - k * 4.4
        box((3.9, 1.5, 2.4), (x, W / 2 - 0.3, 1.3), black, 0.12)
    out = os.path.join(out_dir, name + ".fbx")
    if prev:
        for ang, nm in ((( 0, -32, 30), "a"), ((-26, -20, 34), "b")):
            pass
    o = finish_export(out)
    return o

if __name__ == "__main__":
    out_dir = sys.argv[sys.argv.index("--") + 1]
    prev = len(sys.argv) > sys.argv.index("--") + 2
    specs = [("SM_GPU_S", 18.5, 3.8, 1, False), ("SM_GPU_M", 23.0, 3.8, 2, False), ("SM_GPU_L", 27.0, 4.6, 3, False),
             ("SM_GPU_XL", 30.0, 5.4, 3, False), ("SM_GPU_DC", 30.0, 3.8, 0, True)]
    for n, L, T, f, dc in specs:
        o = build_gpu(n, L, T, f, dc, out_dir)
        if n == "SM_GPU_XL" and prev:
            preview(os.path.join(out_dir, "prev_gpu_xl.png"), (-16, -26, 22), (0, 0, 2))
