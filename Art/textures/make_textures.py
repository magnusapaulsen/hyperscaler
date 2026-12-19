"""Tileable surface textures for M_Master. R = colour detail, G = roughness variation, B = large blotches/wear; 0.5 is neutral.
Run with Blender's python (it has numpy): python.exe make_textures.py"""
import os, zlib, struct, numpy as np
N = 512
rng = np.random.default_rng(7)
out = os.path.dirname(os.path.abspath(__file__))
def noise(beta=2.0, sx=1.0, sy=1.0):
    fx = np.fft.fftfreq(N)[None, :] * sx; fy = np.fft.fftfreq(N)[:, None] * sy
    f = np.sqrt(fx * fx + fy * fy); f[0, 0] = 1
    spec = np.fft.fft2(rng.standard_normal((N, N))) * f ** (-beta / 2); spec[0, 0] = 0
    a = np.real(np.fft.ifft2(spec)); return a / a.std()
def to01(a, amp=0.17): return np.clip(0.5 + a * amp, 0, 1)
def save(name, r, g, b):
    im = (np.stack([r, g, b], -1) * 255 + 0.5).astype(np.uint8)
    raw = b''.join(b'\0' + row.tobytes() for row in im)
    ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(os.path.join(out, 'T_%s.png' % name), 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', N, N, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b''))
y, x = np.mgrid[0:N, 0:N] / N
blot = lambda: to01(noise(3.0))
# concrete: mottling, dark pits, pale aggregate
c = noise(2.2) * 0.75 + noise(0.6) * 0.55
sp = rng.random((N, N)); c[sp > 0.992] -= 3.5; c[sp < 0.006] += 2.6
save('Concrete', to01(c, 0.19), to01(noise(1.6)), blot())
save('Plaster', to01(noise(1.3) * 0.8 + noise(2.6) * 0.5), to01(noise(1.5)), blot())
w = y * 26 + noise(3.2, 4.0, 1.0) * 1.9
grain = np.sin(w * 2 * np.pi) * 0.75 + np.sin(w * 6 * np.pi) * 0.3 + noise(1.2, 16.0, 1.0) * 0.8
save('Wood', to01(grain, 0.23), to01(grain, 0.14), blot())
fib = noise(1.2, 8.0, 1.0) * 0.8 + noise(0.8) * 0.5 + np.sin(y * 2 * np.pi * 40) * 0.3
save('Cardboard', to01(fib, 0.2), to01(noise(1.2)), blot())
p = noise(2.4) * 0.55 + noise(0.8) * 0.3
for i in range(90):
    x0, y0 = rng.integers(0, N, 2); a = rng.random() * np.pi; L = rng.integers(8, 55); t = np.arange(L)
    p[(y0 + (t * np.sin(a)).astype(int)) % N, (x0 + (t * np.cos(a)).astype(int)) % N] += rng.choice([1.8, -1.8])
save('Paint', to01(p, 0.16), to01(noise(1.8), 0.2), blot())
s = noise(1.4, 60.0, 1.0) + noise(2.5) * 0.3
save('Steel', to01(s, 0.2), to01(s, 0.2), blot())
save('Plastic', to01(noise(0.5), 0.13), to01(noise(0.9)), blot())
save('Rubber', to01(noise(0.9), 0.19), to01(noise(0.9)), blot())
weave = np.sin(x * 2 * np.pi * 96) * np.sin(y * 2 * np.pi * 96) * 1.4 + noise(0.7) * 0.7
save('Fabric', to01(weave, 0.21), to01(noise(1.0)), blot())
t = noise(0.3) * 0.55 + noise(2.6) * 0.35
sp = rng.random((N, N)); t[sp > 0.975] -= 1.8; t[sp < 0.025] += 1.5
save('Tile', to01(t, 0.14), to01(noise(1.5)), to01(noise(3.0), 0.1))
b = noise(1.5) * 0.25
for i in range(130):
    x0, y0 = rng.integers(0, N // 8, 2) * 8; L = int(rng.integers(3, 18)) * 8; t2 = np.arange(L)
    for k in range(3):
        if i % 2: b[(y0 + k) % N, (x0 + t2) % N] = 1.7
        else: b[(y0 + t2) % N, (x0 + k) % N] = 1.7
save('PCB', to01(b, 0.2), to01(b, -0.1), blot())
print('ok')
