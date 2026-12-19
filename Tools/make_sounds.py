"""Synthesizes every sound effect in the game into Art/audio/*.wav. Re-run after tweaking, then run import_sounds.py."""
import os, wave
import numpy as np

SR = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Art', 'audio')
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(7)


def t(d): return np.arange(int(d * SR)) / SR
def silence(d): return np.zeros(int(d * SR))
def decay(x, k): return x * np.exp(-np.arange(len(x)) / SR * k)
def noise(d): return rng.uniform(-1, 1, int(d * SR))
def sine(f, d): return np.sin(2 * np.pi * f * t(d))


def band(x, lo, hi):
    s = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    s *= 1 / (1 + (f / hi) ** 6)
    if lo > 0:
        s *= 1 - 1 / (1 + (f / lo) ** 6)
    return np.fft.irfft(s, len(x))


def mix(*parts):
    """parts: (start_seconds, signal, gain)"""
    n = max(int(a * SR) + len(s) for a, s, _ in parts)
    o = np.zeros(n)
    for a, s, g in parts:
        i = int(a * SR)
        o[i:i + len(s)] += s * g
    return o


def note(f, d, k=7):
    return decay(sine(f, d) + 0.3 * sine(2 * f, d) + 0.1 * sine(3 * f, d), k)


def thump(f, d, k):
    x = t(d)
    return decay(np.sin(2 * np.pi * f * x * np.exp(-x * 6)), k)


def click(lo=1500, hi=7000, k=260):
    x = decay(band(noise(0.05), lo, hi), k)
    return x / np.abs(x).max()


def save(name, x, peak=0.6, loop=False):
    x = x / (np.abs(x).max() + 1e-9) * peak
    if not loop:
        a, r = 64, min(600, len(x) // 4)
        x[:a] *= np.linspace(0, 1, a)
        x[-r:] *= np.linspace(1, 0, r)
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((x * 32767).astype('<i2').tobytes())
    print(f'{name:14s} {len(x)/SR:5.2f}s peak {np.abs(x).max():.2f}')


def seamless(x, fade=0.15):
    n = int(fade * SR)
    body = x[:-n].copy()
    r = np.linspace(0, 1, n)
    body[:n] = body[:n] * np.sqrt(r) + x[-n:] * np.sqrt(1 - r)
    return body


# hands
save('pickup', mix((0, decay(band(noise(.18), 300, 2500), 22), 1), (0, note(520, .15, 28), .25)), .35)
save('putdown', mix((0, thump(130, .25, 24), 1), (0, decay(band(noise(.12), 200, 1800), 50), .5)), .55)
tear = band(noise(.55), 900, 6500) * (0.55 + 0.45 * np.sign(sine(31, .55))) * np.sin(np.pi * t(.55) / .55)
save('unbox', mix((0, tear, 1), (.5, thump(160, .2, 28), .8)), .45)
for i, f in enumerate((95, 110, 102)):
    save(f'step{i+1}', mix((0, thump(f, .16, 38), 1), (0, decay(band(noise(.1), 300, 2200), 60), .35)), .2)

# building
def ring_(freqs, d, k):
    """a struck object: a few decaying resonances"""
    return sum(g * decay(sine(f, d), k * kk) for f, g, kk in freqs)

def clack(body=900, bright=3400, d=.09):
    return mix((0, click(1200, 6500, 420), .55), (0, ring_([(body, 1, 1), (bright, .35, 1.8), (body * 1.63, .4, 1.3)], d, 85), .8))

save('snap', mix((0, clack(820, 3100), 1), (.034, clack(1050, 3900, .07), .6), (.034, thump(190, .09, 60), .5)), .5)
save('install', mix((0, clack(), .5), (.05, note(587, .4, 9), .45), (.15, note(880, .55, 7), .45)), .38)
save('error', mix((0, band(np.sign(sine(196, .16)), 80, 1800), 1), (.19, band(np.sign(sine(147, .27)), 80, 1500), 1)), .28)

# screwdriver: pawl ticks over a quiet scrape, exactly periodic so it loops with no seam
period, ticks = 0.105, 8
drill = np.zeros(int(period * SR) * ticks)
n = len(drill) // ticks
for i in range(ticks):
    tick = mix((0, click(1500, 5200, 520), .7), (0, ring_([(2150, .5, 1), (3480, .22, 1.5), (640, .45, .8)], .06, 120), 1))
    g = float(rng.uniform(.75, 1.0))
    off = i * n + int(rng.uniform(0, .006) * SR)
    drill[off:off + len(tick)] += tick[:len(drill) - off] * g
scrape = band(noise(len(drill) / SR), 500, 2600)
swell = 0.5 - 0.5 * np.cos(2 * np.pi * (np.arange(len(drill)) % n) / n)
drill += scrape[:len(drill)] * swell * .16
save('drill', drill, .3, loop=True)

save('screw_done', mix((0, clack(720, 2700, .1), .9), (.055, clack(610, 2300, .12), 1), (.055, thump(150, .14, 42), .8)), .5)

# paste: soft wet noise with little bubble pops
d = 1.6
squish = band(noise(d), 180, 700) * .35
for _ in range(26):
    f0 = rng.uniform(280, 620); L = rng.uniform(.035, .075)
    xx = t(L)
    pop = np.sin(2 * np.pi * np.cumsum(f0 * (1 + 2.2 * xx / L)) / SR) * np.sin(np.pi * xx / L) ** 2
    i0 = int(rng.uniform(0, d - .1) * SR)
    squish[i0:i0 + len(pop)] += pop * rng.uniform(.25, .7)
save('paste', seamless(squish), .22, loop=True)

# machines and power
x = t(1.6)
spin = np.sin(2 * np.pi * np.cumsum(60 + 240 * (1 - np.exp(-x * 2.2))) / SR) * (1 - np.exp(-x * 3))
air = band(noise(1.6), 200, 2400) * (1 - np.exp(-x * 2))
save('boot', mix((0, spin * np.exp(-np.maximum(x - 1.1, 0) * 5), .35), (0, air * np.exp(-np.maximum(x - 1.1, 0) * 5), .5), (.75, note(1000, .22, 6), .7)), .5)
x = t(4.0)
fan = band(noise(4.0), 120, 1500) + .12 * np.sin(2 * np.pi * 118 * x) + .06 * np.sin(2 * np.pi * 236 * x)
save('fan', seamless(fan, .5), .3, loop=True)
save('plug', mix((0, clack(680, 2500), .7), (.1, clack(940, 3300), 1), (.1, thump(180, .16, 38), .9)), .48)
save('trip', mix((0, click(500, 8000, 120), 1), (.02, thump(70, .6, 8), 1), (.05, decay(np.sin(2 * np.pi * np.cumsum(np.linspace(320, 35, int(1.1 * SR))) / SR), 3), .55)), .65)
save('reset', mix((0, thump(150, .2, 30), 1), (0, click(), .7), (.12, decay(np.sin(2 * np.pi * np.cumsum(np.linspace(80, 420, int(.7 * SR))) / SR), 4), .5)), .5)
zap = band(noise(.6), 2000, 9000) * (rng.uniform(0, 1, int(.6 * SR)) > .35)
save('zap', mix((0, decay(zap, 6), .6), (.35, note(784, .5, 7), .7)), .4)

# laptop and business
save('laptop_open', mix((0, note(523, .35, 9), .6), (.09, note(784, .5, 7), .6)), .3)
save('laptop_close', mix((0, note(659, .3, 11), .6), (.09, note(440, .4, 9), .6)), .25)
save('key', click(1800, 6000, 300), .25)
save('move_door', decay(band(noise(.55), 500, 2600), 5) + decay(sine(180, .55), 7) * .25, .18)
save('click', mix((0, click(900, 3200, 420), 1), (0, decay(sine(520, .05), 160), .35)), .16)
save('order', mix((0, click(), .6), (.03, note(880, .3, 10), .6), (.13, note(1318, .55, 7), .6)), .4)
save('coins', mix(*[(i * .065, note(f, .35, 14), .6) for i, f in enumerate((1568, 2093, 1760, 2637, 2349))]), .35)
save('delivery', mix((0, note(659, 1.0, 3.5), 1), (.45, note(523, 1.4, 2.8), 1)), .45)
save('hire', mix(*[(i * .11, note(f, .6, 6), .7) for i, f in enumerate((523, 659, 784))]), .4)
save('move', mix(*[(i * .15, note(f, 1.2, 3.2), .6) for i, f in enumerate((392, 523, 659, 784, 1047))]), .5)
