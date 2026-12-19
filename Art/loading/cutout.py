"""Turns pictures in Art/loading/raw into loading screen art in Data/UI/loading.

raw/<name>_bg.(png|jpg|webp)  the scene, cropped to 16:9
raw/<name>_fg.(png|jpg|webp)  the character on plain green, or already transparent.
                              Several versions are fine: <name>_fg1, <name>_fg2. The game takes turns.
Run:  python Art/loading/cutout.py
"""
import re
from pathlib import Path
from PIL import Image, ImageChops, ImageFilter, ImageOps

ROOT = Path(__file__).resolve().parents[2]
RAW, OUT = ROOT / "Art/loading/raw", ROOT / "Data/UI/loading"


def cut(im):
    im = im.convert("RGBA")
    if im.getchannel("A").getextrema()[0] < 10:  # has real transparency already
        return im
    r, g, b, _ = im.split()
    other = ImageChops.lighter(r, b)
    green = ImageChops.subtract(g, other)  # how much greener than anything else
    w, h = im.size
    edge = sorted(green.getpixel((x, y)) for x in range(0, w, 8) for y in (2, h // 8))
    key = edge[len(edge) // 2]  # strength of this picture's own backdrop
    if key < 50:
        raise SystemExit("no plain green background found")
    lo, hi = key * 0.25, key * 0.7
    alpha = green.point(lambda v: 255 - round(255 * min(1, max(0, (v - lo) / (hi - lo)))))
    alpha = alpha.filter(ImageFilter.MinFilter(3)).filter(ImageFilter.GaussianBlur(0.7))
    return Image.merge("RGBA", (r, ImageChops.darker(g, other), b, alpha))  # takes the green rim off too


def run_off_left(im):
    """For a subject cut off at both sides: pushes it past the left of the screen and softens the cut on the right."""
    w, h = im.size
    fade = round(w * 0.16)
    mask = Image.new("L", (w, 1), 255)
    for i in range(fade):
        mask.putpixel((w - 1 - i, 0), round(255 * i / fade))
    im.putalpha(ImageChops.multiply(im.getchannel("A"), mask.resize((w, h))))
    wide = Image.new("RGBA", (round(h * 2.36), h))
    wide.paste(im, (0, 0))
    return wide


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    found = {p.stem: p for p in RAW.iterdir() if p.suffix.lower() in (".png", ".jpg", ".jpeg", ".webp")}
    for old in OUT.glob("*.png"):  # pictures taken out of raw leave the game too
        if found and old.stem not in found:
            old.unlink()
            print("removed", old.stem)
    for stem, path in sorted(found.items()):
        im = Image.open(path)
        if stem.endswith("_bg"):
            im = ImageOps.fit(im.convert("RGB"), (1920, 1080), Image.LANCZOS)
        elif re.search(r"_fg\d*$", stem):
            im = cut(im)
            box = im.getchannel("A").point(lambda v: 255 if v > 24 else 0).getbbox()
            both = box[0] <= 2 and box[2] >= im.width - 2
            im = im.crop(box)
            im = im.resize((round(im.width * 1300 / im.height), 1300), Image.LANCZOS)
            if both:
                im = run_off_left(im)
        else:
            print("skipped (name must end in _bg or _fg):", path.name)
            continue
        im.save(OUT / f"{stem}.png")
        print("made", stem, im.size)
    people = {k.rsplit("_", 1)[0] for k in found if "_" in k}
    for who in sorted(people):
        kinds = {k.rsplit("_", 1)[1][:2] for k in found if k.rsplit("_", 1)[0] == who}
        if kinds != {"bg", "fg"}:
            print(who, "is missing a picture, so it won't show in the game yet")


if __name__ == "__main__":
    main()
