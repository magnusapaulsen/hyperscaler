"""Draws the cel-shaded H from the Hyperscaler logo and saves it as a Windows icon."""
from pathlib import Path
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
INK, LIGHT, SHADE = (11, 11, 13, 255), (255, 255, 255, 255), (195, 200, 210, 255)
N = 1024


def draw(outline, shadow):
    edge = outline + 6
    x0, y0, x1, y1 = edge, edge, N - edge - shadow, N - edge - shadow
    w, h = x1 - x0, y1 - y0
    stem, bar = round(w * 0.335), round(h * 0.245)  # the proportions of the H in the logo
    top = y0 + round(h * 0.37)
    bars = ((x0, y0, x0 + stem, y1), (x1 - stem, y0, x1, y1), (x0 + stem - 4, top, x1 - stem + 4, top + bar))
    out = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ink = ImageDraw.Draw(out)
    for s in range(0, shadow + 1, 2):
        for l, t, r, b in bars:
            ink.rectangle((l - outline + s, t - outline + s, r + outline + s, b + outline + s), fill=INK)
    face = Image.new("L", (N, N), 0)
    for box in bars:
        ImageDraw.Draw(face).rectangle(box, fill=255)
    fill = Image.new("RGBA", (N, N), LIGHT)
    cut = y0 + h * 0.70
    ImageDraw.Draw(fill).polygon([(0, cut + 55), (N, cut - 55), (N, N), (0, N)], fill=SHADE)
    out.paste(fill, (0, 0), face)
    return out


full, small = draw(58, 62), draw(80, 20)  # small sizes get a heavier outline and hardly any shadow
full.resize((512, 512), Image.LANCZOS).save(HERE / "hyperscaler.png")
sizes = [256, 128, 64, 48, 32, 24, 16]
pics = [(full if s >= 48 else small).resize((s, s), Image.LANCZOS) for s in sizes]
pics[0].save(HERE / "hyperscaler.ico", sizes=[(s, s) for s in sizes], append_images=pics[1:])
# how it looks on light, dark and mid backgrounds
sheet = Image.new("RGB", (900, 300))
for k, c in enumerate([(235, 235, 235), (30, 40, 60), (70, 130, 180)]):
    ImageDraw.Draw(sheet).rectangle((k * 300, 0, k * 300 + 300, 300), fill=c)
    px = 8
    for p in pics[1:]:
        sheet.paste(p, (k * 300 + px % 290, 20 if p.width > 48 else 180), p)
        px = px + p.width + 14 if p.width != 64 else 8
sheet.save(HERE.parents[1] / "Saved/Shots/icon_check.png")
