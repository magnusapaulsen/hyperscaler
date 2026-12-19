"""Full colour pictures for M_Picture: TC_<Name>.png is the colour, TN_<Name>.png the matching normal map.
Run with Blender's python (it has numpy). Args: names to make, default all."""
import os, sys, zlib, struct, math, numpy as np
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pictures')
rng = np.random.default_rng(11)
def noise(h, w, beta=2.0, sx=1.0, sy=1.0):
    fx = np.fft.fftfreq(w)[None, :] * sx * w / max(h, w); fy = np.fft.fftfreq(h)[:, None] * sy * h / max(h, w)
    f = np.sqrt(fx * fx + fy * fy); f[0, 0] = 1
    s = np.fft.fft2(rng.standard_normal((h, w))) * f ** (-beta / 2); s[0, 0] = 0
    a = np.real(np.fft.ifft2(s)); return a / a.std()
def png(path, im):
    im = (np.clip(im, 0, 1) * 255 + 0.5).astype(np.uint8); h, w = im.shape[:2]
    raw = b''.join(b'\0' + im[y].tobytes() for y in range(h))
    ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw, 6)) + ch(b'IEND', b''))
def save(name, rgb, height=None, k=2.0):
    png(os.path.join(out, 'TC_%s.png' % name), rgb)
    if height is not None:
        dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * k; dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * k
        n = np.stack([-dx, -dy, np.ones_like(dx)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True)
        png(os.path.join(out, 'TN_%s.png' % name), n * 0.5 + 0.5)
    print('PICTURE', name)
def mix(a, b, t): return np.asarray(a, float) + (np.asarray(b, float) - np.asarray(a, float)) * np.clip(t, 0, 1)[..., None]
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def wood():
    """flat sawn board: growth rings are the contour lines of a smooth field stretched along the grain. 160 x 64 cm, grain along u"""
    H, W = 1024, 2048
    f = noise(H, W, 4.2, 9.0, 1.0) * 5.2 + noise(H, W, 3.0, 14.0, 1.0) * 0.8
    y, x = np.mgrid[0:H, 0:W].astype(float)
    for i in range(3):   # a few knots the grain bends around
        cx, cy = rng.integers(0, W), rng.integers(0, H)
        dx = (x - cx + W / 2) % W - W / 2; dy = (y - cy + H / 2) % H - H / 2
        f += 2.6 * np.exp(-((dx / 80) ** 2 + (dy / 26) ** 2))
    p = f % 1.0
    late = sm(0.35, 0.93, p) * (1 - sm(0.95, 1.0, p))        # slow darkening, then a sharp edge
    fib = noise(H, W, 1.0, 60.0, 1.0)
    pores = np.zeros((H, W))
    n = 26000; px = rng.integers(0, W, n); py = rng.integers(0, H, n); L = rng.integers(8, 46, n)
    for k in range(46):
        m = L > k; np.add.at(pores, (py[m], (px[m] + k) % W), 1.0)
    pores = np.clip(pores, 0, 1) * (0.35 + 0.65 * late)
    tone = noise(H, W, 3.4, 3.0, 1.0)
    c = mix((0.80, 0.60, 0.39), (0.54, 0.34, 0.185), late * 0.85 + fib * 0.07)
    c = c * (1 + tone * 0.05 + fib * 0.035)[..., None]
    c = mix(c, (0.30, 0.175, 0.09), pores * 0.55)
    save('Wood', c, -pores * 0.5 - late * 0.25 + fib * 0.05, 1.1)

def rug():
    """a hand knotted rug, 190 x 120 cm: the pattern is drawn one colour per knot, then every knot gets its own bump"""
    kw, kh, S = 380, 240, 6
    y, x = np.mgrid[0:kh, 0:kw].astype(float)
    X, Y = np.abs(x - (kw - 1) / 2), np.abs(y - (kh - 1) / 2)
    edge = np.minimum(kw / 2 - X, kh / 2 - Y)
    navy, rust, cream, gold, sky, dark = (0.085, 0.13, 0.25), (0.50, 0.135, 0.09), (0.80, 0.72, 0.57), (0.70, 0.47, 0.19), (0.30, 0.42, 0.52), (0.05, 0.05, 0.08)
    c = np.zeros((kh, kw, 3)); c[:] = navy
    def put(m, col): c[m] = col
    def flower(cx, cy, r, a, b, pet=8):
        for sx in (-1, 1):
            for sy in (-1, 1):
                dx, dy = x - (kw - 1) / 2 - sx * cx, y - (kh - 1) / 2 - sy * cy
                d = np.hypot(dx, dy); t = np.arctan2(dy, dx); e = r * (0.78 + 0.22 * np.cos(t * pet))
                put(d < e + 1.3, dark); put(d < e, a); put(d < r * 0.5, b); put(d < r * 0.22, cream)
    # vines and small flowers over the field
    v = np.sin(X * 0.115 + 1.7 * np.sin(Y * 0.085)) + np.sin(Y * 0.13 + 1.4 * np.sin(X * 0.07))
    put(np.abs(v) < 0.10, sky)
    for i in range(5):
        for j in range(3): flower(14 + i * 33 + (j % 2) * 16, 16 + j * 27, 6.5 if (i + j) % 2 else 5, gold if (i + j) % 3 else cream, rust, 5 + (i + j) % 2 * 3)
    # corners
    q = np.hypot((160 - X) / 1.15, (92 - Y)) + 4 * np.cos(np.arctan2(92 - Y, 160 - X) * 12)
    put(q < 52, cream); put(q < 49, rust); put((np.abs(q - 38) < 1.6), gold); put(q < 24, sky); put(q < 21, navy); put(q < 9, gold)
    # medallion
    t = np.arctan2(Y * 1.25, X); d = np.hypot(X / 1.28, Y * 1.08); lobes = np.abs(np.cos(t * 8)) ** 0.7
    for r, col in ((69, dark), (67, cream), (64, rust), (50, gold), (48, navy), (34, cream), (32, sky), (20, dark), (18.5, rust), (8, gold), (4, cream)):
        put(d < r * (0.86 + 0.14 * lobes), col)
    for k in range(12):
        a = k * math.tau / 12; dx, dy = x - (kw - 1) / 2 - 56 * 1.28 * math.cos(a), y - (kh - 1) / 2 - 56 / 1.08 * math.sin(a)
        put(np.hypot(dx, dy) < 4.6, cream); put(np.hypot(dx, dy) < 2.6, navy)
        dx, dy = x - (kw - 1) / 2 - 41 * 1.28 * math.cos(a), y - (kh - 1) / 2 - 41 / 1.08 * math.sin(a)
        put(np.hypot(dx, dy) < 3.4, rust)
    # borders, from the outside in: the pattern runs along whichever side is nearest
    along = np.where(kw / 2 - X < kh / 2 - Y, y - (kh - 1) / 2, x - (kw - 1) / 2)
    put(edge < 33, dark); put(edge < 32, cream)
    put((edge > 27) & (edge < 32) & (np.abs((along % 8) - 4) + np.abs(edge - 29.5) < 2.6), rust)
    put(edge < 27, dark); put(edge < 26, rust)
    w = edge - 17 - 4 * np.sin(along * math.tau / 40); put((np.abs(w) < 1.1) & (edge < 26), gold)
    for off, col, r in ((10, cream, 5.2), (30, sky, 5.2)):
        dd = np.hypot((along - off + 20) % 40 - 20, edge - 17 + (3.2 if off == 10 else -3.2)); aa = np.arctan2(edge - 17, (along - off + 20) % 40 - 20)
        e = r * (0.8 + 0.2 * np.cos(aa * 6)); m = edge < 26; put((dd < e + 1.2) & m, dark); put((dd < e) & m, col); put((dd < 2) & m, gold)
    put(edge < 8, dark); put(edge < 7, cream); put((edge > 2.5) & (edge < 7) & ((along % 8) < 4), navy); put(edge < 2.5, navy)
    # wool takes dye unevenly, row by row
    c *= (1 + rng.normal(0, 0.055, (kh, kw)) + np.repeat(rng.normal(0, 0.03, (kh, 1)), kw, 1) + noise(kh, kw, 2.6) * 0.035)[..., None]
    big = np.repeat(np.repeat(c, S, 0), S, 1)
    yy, xx = np.mgrid[0:kh * S, 0:kw * S]
    jx = np.repeat(np.repeat(rng.uniform(-1, 1, (kh, kw)), S, 0), S, 1); tall = np.repeat(np.repeat(rng.uniform(0.75, 1, (kh, kw)), S, 0), S, 1)
    u, v = (xx % S + 0.5) / S - 0.5 + jx * 0.1, (yy % S + 0.5) / S - 0.5
    knot = np.clip(1 - (np.abs(u) * 1.75) ** 2.4 - (np.abs(v) * 1.8) ** 2.4, 0, 1) * tall
    fuzz = noise(kh * S, kw * S, 0.5)
    save('Rug', big * (0.62 + 0.46 * knot + fuzz * 0.05)[..., None], knot + fuzz * 0.1, 0.9)

def painting():
    """an oil landscape: a picture is composed first, then repainted with brush strokes from big to small, which also build up the paint"""
    H, W = 1152, 1728
    y, x = np.mgrid[0:H, 0:W].astype(float); y /= H; x /= W
    hor = 0.56
    sky = mix((0.20, 0.32, 0.52), (0.55, 0.60, 0.66), sm(0, 0.26, y)); sky = mix(sky, (0.98, 0.74, 0.42), sm(0.2, 0.50, y))
    sx, sy_ = 0.64, 0.43; sd = np.hypot((x - sx) * 1.5, y - sy_)
    sky = mix(sky, (1.0, 0.86, 0.52), np.exp(-(sd / 0.22) ** 2) * 0.9)
    cl = noise(H, W, 3.3, 3.4, 1.0); cm = sm(0.15, 1.3, cl) * sm(0.48, 0.2, y)
    sky = mix(sky, mix((0.93, 0.56, 0.42), (0.98, 0.83, 0.66), sm(0.4, 2, cl)), cm * 0.85)
    sky = mix(sky, (1.0, 0.95, 0.78), sm(0.036, 0.030, sd))
    im = sky
    def ridge(base, amp, seed, beta):
        r = np.random.default_rng(seed); f = np.fft.rfftfreq(W); f[0] = 1
        s = np.fft.rfft(r.standard_normal(W)) * f ** (-beta / 2); s[0] = 0; a = np.fft.irfft(s, W); return base - amp * (a - a.min()) / (a.max() - a.min())
    for base, amp, seed, near, far in ((0.50, 0.20, 3, (0.47, 0.47, 0.60), (0.80, 0.66, 0.60)), (0.54, 0.22, 8, (0.28, 0.33, 0.46), (0.58, 0.52, 0.52)), (0.565, 0.10, 21, (0.17, 0.25, 0.26), (0.30, 0.33, 0.28))):
        r = ridge(base, amp, seed, 2.5)[None, :]
        m = sm(r - 0.001, r + 0.001, y); rock = noise(H, W, 2.4, 1.0, 0.7)
        im = mix(im, mix(near, far, sm(0, 0.16, y - r) * 0.9 + rock * 0.10), m)
        if base < 0.55: im = mix(im, (0.96, 0.86, 0.80), m * sm(0.055, 0.0, y - r + rock * 0.012) * sm(0.40, 0.31, y) * 0.9)
    # the lake mirrors it all, broken up by ripples
    iy = np.clip(((2 * hor - y) * H + noise(H, W, 1.8, 9.0, 1.0) * 5 * sm(hor, 1, y) * 3).astype(int), 0, H - 1); ix = np.clip((x * W + noise(H, W, 2.2, 6.0, 1.0) * 7).astype(int), 0, W - 1)
    wat = im[iy, ix] * np.array([0.80, 0.84, 0.90]); rip = noise(H, W, 1.6, 14.0, 1.0)
    wat = mix(wat, (1.0, 0.80, 0.48), sm(0.6, 1.8, rip) * np.exp(-((x - sx) / (0.035 + 0.16 * (y - hor))) ** 2))
    wat = mix(wat, (0.11, 0.20, 0.27), sm(hor, 1.0, y) * 0.55 + rip * 0.05)
    im = mix(im, wat, sm(hor - 0.001, hor + 0.001, y))
    # near bank with grass
    bank = ridge(0.95, 0.10, 5, 2.8)[None, :] + 0.10 * sm(0.25, 0.75, x) - 0.10 * sm(0.75, 1.0, x)
    g = noise(H, W, 1.5, 0.5, 3.0)
    im = mix(im, mix((0.13, 0.17, 0.07), (0.52, 0.45, 0.16), 0.35 + g * 0.22), sm(bank - 0.002, bank + 0.006, y + g * 0.003))
    # pines
    def pine(cx, foot, h, dark):
        nonlocal im
        t = (y - (foot - h)) / h; lay = (t * 11) % 1.0
        wd = h * 0.20 * (t * 0.95 + 0.04) * (0.50 + 0.62 * lay) * (1 + 0.16 * g); dx = (x - cx) * W / H
        m = ((np.abs(dx) < wd) & (t > 0) & (t < 0.94)) | ((np.abs(dx) < h * 0.012) & (t > 0) & (t < 1.02))
        lit = sm(-0.2, 1.1, dx / np.maximum(wd, 1e-4)) * (1 - lay) * 0.8
        im = mix(im, mix(dark, (0.50, 0.42, 0.16), lit + g * 0.07), m.astype(float))
    for k in range(34): pine(rng.uniform(-0.02, 0.42) if k % 3 else rng.uniform(0.86, 1.02), hor + 0.004, rng.uniform(0.035, 0.085), (0.11, 0.18, 0.15))
    for cx, h in ((0.215, 0.44), (0.02, 0.66), (0.135, 0.78), (0.965, 0.58), (0.885, 0.36)): pine(cx, 0.94 if cx < 0.2 else 0.90, h, (0.055, 0.105, 0.075))
    # strokes
    ref = np.clip(im, 0, 1); canvas = np.ones((H, W, 3)) * (0.42, 0.30, 0.20); relief = np.zeros((H, W))
    def blur(a, r):
        fy, fx = np.fft.fftfreq(H)[:, None], np.fft.fftfreq(W)[None, :]; k = np.exp(-2 * (math.pi * r) ** 2 * (fx * fx + fy * fy))
        return np.real(np.fft.ifft2(np.fft.fft2(a) * k))
    lum0 = ref.mean(-1)
    for size, step in ((34, 15), (17, 9), (9, 6), (4.5, 3.6)):
        src = np.stack([blur(ref[..., i], size * 0.30) for i in range(3)], -1); lum = blur(lum0, size * 0.7)
        gx, gy = np.gradient(lum, axis=1), np.gradient(lum, axis=0); tx, ty = blur(gx * gx - gy * gy, size), blur(2 * gx * gy, size)
        ang = 0.5 * np.arctan2(ty, tx) + math.pi / 2
        gy_, gx_ = np.mgrid[0:H:step, 0:W:step]; pts = np.stack([gy_.ravel(), gx_.ravel()], 1) + rng.uniform(-step / 2, step / 2, (gy_.size, 2)); rng.shuffle(pts)
        L, B = int(size * 2.1), max(2, int(size * 0.5)); R = int(math.hypot(L, B)) + 1
        oy, ox = np.mgrid[-R:R + 1, -R:R + 1].astype(float)
        bristle = noise(64, 256, 1.0, 0.1, 1.0)
        for py, px in pts:
            py, px = int(py), int(px)
            if not (0 <= py < H and 0 <= px < W): continue
            if size < 30 and np.abs(canvas[py, px] - src[py, px]).sum() < (0.10 if size > 5 else 0.14): continue
            a = ang[py, px] + rng.normal(0, 0.16); ca, sa = math.cos(a), math.sin(a)
            y0, y1, x0, x1 = max(0, py - R), min(H, py + R + 1), max(0, px - R), min(W, px + R + 1)
            lo_y, lo_x = oy[y0 - py + R:y1 - py + R, x0 - px + R:x1 - px + R], ox[y0 - py + R:y1 - py + R, x0 - px + R:x1 - px + R]
            al, ac = lo_x * ca + lo_y * sa, -lo_x * sa + lo_y * ca
            hair = bristle[int(rng.integers(64)), ((ac / B * 40).astype(int) + int(rng.integers(256))) % 256]
            m = sm(1.0, 0.82, np.abs(ac) / B + 0.0) * sm(1.0, 0.80, np.abs(al) / L + hair * 0.09)
            col = np.clip(src[py, px] * (1 + rng.normal(0, 0.035)) + rng.normal(0, 0.014, 3), 0, 1)
            c = canvas[y0:y1, x0:x1]; c += (col * (1 + hair[..., None] * 0.025) - c) * (m * 0.93)[..., None]
            r = relief[y0:y1, x0:x1]; r += ((0.5 + hair * 0.28 + 0.5 * (np.abs(ac) / B) ** 4) * min(1, size / 14 + 0.35) - r) * m
    yy, xx = np.mgrid[0:H, 0:W]; weave = np.sin(xx * 1.3) * np.sin(yy * 1.3)
    save('Painting', canvas * (1 + weave * 0.012)[..., None], relief + weave * 0.05, 1.5)

def grass():
    H = W = 1024
    n = noise(H, W, 1.0) * 0.5 + noise(H, W, 2.6) * 0.6
    c = mix((0.16, 0.30, 0.07), (0.44, 0.60, 0.19), 0.5 + n * 0.2); m = rng.random((H, W)) > 0.9985
    for k in range(7): c[np.roll(m, k, 0)] = (0.62, 0.70, 0.30)
    save('Grass', c)
def asphalt():
    H = W = 1024
    n = noise(H, W, 0.4) * 0.6 + noise(H, W, 2.8) * 0.45
    c = np.repeat((0.36 + n * 0.035)[..., None], 3, 2); s = rng.random((H, W)); c[s > 0.985] += 0.16; c[s < 0.02] -= 0.12
    save('Asphalt', c)

def sky():
    """the whole sky as seen from the ground: u goes round, v from straight up to the horizon"""
    H, W = 1024, 4096
    el = (1 - (np.arange(H) + 0.5) / H)[:, None] * math.pi / 2; az = (np.arange(W)[None, :] + 0.5) / W * math.tau
    c = np.ones((H, W, 3)) * mix((0.74, 0.86, 0.95), (0.22, 0.47, 0.82), np.sqrt(np.sin(el)) * np.ones((H, W)))
    N = 2048; big = noise(N, N, 3.1); fine = noise(N, N, 1.9)
    d = np.minimum(1 / np.tan(np.maximum(el, 0.02)), 14) * 190      # clouds lie on a flat layer overhead
    def at(a, s): return a[(d * np.sin(az) * s).astype(int) % N, (d * np.cos(az) * s).astype(int) % N]
    n = at(big, 1.0) + at(fine, 1.0) * 0.16 + at(big, 2.0) * 0.25
    m = sm(0.1, 1.2, n) * sm(0.05, 0.22, el)
    under = at(big, 1.0) * 0.5 + at(fine, 2.0) * 0.2
    c = mix(c, mix((1, 1, 1), (0.78, 0.83, 0.90), sm(0.5, 1.8, under)), m * 0.92)
    c = mix(c, (0.86, 0.92, 0.96), sm(0.22, 0.0, el) * 0.6 * np.ones((H, W)))
    def line(base, amp, beta, seed):
        r = np.random.default_rng(seed); f = np.fft.rfftfreq(W); f[0] = 1; s = np.fft.rfft(r.standard_normal(W)) * f ** (-beta / 2); s[:2] = 0
        a = np.fft.irfft(s, W); return (base + amp * a / a.std())[None, :]
    t = noise(H, W, 1.4)
    for r, col in ((line(0.075, 0.016, 3.0, 4), (0.55, 0.69, 0.76)), (line(0.052, 0.006, 1.5, 9), (0.33, 0.49, 0.33)), (line(0.032, 0.005, 1.0, 14), (0.23, 0.38, 0.17))):
        c = mix(c, np.array(col) * (1 + t * 0.05)[..., None], sm(r + 0.002, r - 0.002, el * np.ones((H, W))))
    save('Sky', c)

todo = {'wood': wood, 'rug': rug, 'painting': painting, 'grass': grass, 'asphalt': asphalt, 'sky': sky}
for n in sys.argv[1:] or todo: todo[n]()
