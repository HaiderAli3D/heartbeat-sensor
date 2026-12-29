"""Makes the documentation images in docs/images/ (needs Pillow, g++ and ffmpeg on PATH).

    python tools/make_images.py screens   # screen stills + screen-demo.gif, from the real renderer
    blender -b --factory-startup -P case/render.py      # the 3D renders
    python tools/make_images.py finish    # numbers the exploded view, makes the social preview, PNG -> JPEG
"""
import json
import os
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(REPO, "docs", "images")
FONTS = ["C:/Windows/Fonts/seguisb.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
         "/System/Library/Fonts/Helvetica.ttc"]
ACCENT = (255, 122, 47)


def font(size):
    for f in FONTS:
        if os.path.exists(f):
            return ImageFont.truetype(f, size)
    return ImageFont.load_default(size)


def screens():
    with tempfile.TemporaryDirectory() as t:
        exe = os.path.join(t, "preview.exe")
        subprocess.run(["g++", "-O2", "-std=c++17", "-Iinclude", "-Isrc", "tools/host_preview/preview.cpp",
                        "src/renderer.cpp", "src/scene.cpp", "-o", exe], cwd=REPO, check=True)
        subprocess.run([exe, t], check=True, stderr=subprocess.DEVNULL)
        for src, dst in (("f_0106", "screen-contact"), ("still_splash", "screen-splash"),
                         ("still_noradar", "screen-noradar")):
            with Image.open(os.path.join(t, src + ".ppm")) as im:
                im.resize((640, 480), Image.NEAREST).save(os.path.join(OUT, dst + ".png"), optimize=True)
        # five whole pulses (25 frames each), so the scan wave loops cleanly
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", "25", "-start_number", "25",
                        "-i", os.path.join(t, "f_%04d.ppm"), "-frames:v", "125", "-vf",
                        "scale=640:480:flags=neighbor,split[a][b];[a]palettegen=max_colors=128[p];"
                        "[b][p]paletteuse=dither=none:diff_mode=rectangle",
                        os.path.join(OUT, "screen-demo.gif")], check=True)


# number, name, object in case/render.py, where the line touches it (0..1 of its outline), side
PARTS = [(1, "M3 x 8 screws (4)", "scr32", (.9, .3), "R"), (2, "Lid", "lid", (.94, .65), "R"),
         (3, "Button", "switch", (.9, .5), "R"), (4, "2.0\" LCD", "lcd pcb", (.97, .52), "R"),
         (5, "Screen screws (4)", "lcdscr2", (.9, .5), "R"), (6, "LD2450 radar", "radar pcb", (.05, .5), "L"),
         (7, "M2 x 5 screws (2)", "scr21", (.1, .5), "L"), (8, "ESP32-C5 board", "esp pcb", (.03, .27), "L"),
         (9, "MAX98357A amp", "amp pcb", (.95, .5), "R"), (10, "Speaker", "spk frame", (.05, .5), "L"),
         (11, "Heat-set inserts (4 + 2)", "ins32", (.9, .5), "R"), (12, "Box", "box", (.05, .5), "L")]


def finish():
    if not os.path.exists(os.path.join(OUT, "exploded-raw.json")):
        return to_jpeg()                 # exploded and social weren't rendered this time
    raw = os.path.join(OUT, "exploded-raw.png")
    with open(os.path.join(OUT, "exploded-raw.json")) as f:
        pos = json.load(f)
    im = Image.open(raw).convert("RGB")
    d = ImageDraw.Draw(im)
    f, fn = font(30), font(26)
    W = im.width
    for side in "LR":
        at = {}
        for num, name, key, (fx, fy), sd in PARTS:
            if sd == side:
                x0, y0, x1, y1 = pos[key]
                at[num] = (x0 + (x1 - x0) * fx, y0 + (y1 - y0) * fy, name)
        last = -1e9
        for num, (ax, y, name) in sorted(at.items(), key=lambda kv: kv[1][1]):
            last = ly = max(y, last + 62)
            bx = W - 365 if side == "R" else 365
            d.line([(ax, y), (bx, ly)], fill=(150, 156, 165), width=2)
            d.ellipse([ax - 5, y - 5, ax + 5, y + 5], fill=ACCENT)
            d.ellipse([bx - 22, ly - 22, bx + 22, ly + 22], fill=ACCENT)
            d.text((bx, ly), str(num), font=fn, fill=(15, 16, 18), anchor="mm")
            d.text((bx + (34 if side == "R" else -34), ly), name, font=f, fill=(236, 238, 242),
                   anchor="lm" if side == "R" else "rm")
    im.save(os.path.join(OUT, "exploded.png"), optimize=True)
    s = Image.open(os.path.join(OUT, "social-raw.png")).convert("RGB")
    d = ImageDraw.Draw(s)
    d.text((64, 232), "Heartbeat Sensor", font=font(58), fill=(240, 242, 245))
    d.text((66, 312), "Handheld 24 GHz radar motion tracker", font=font(26), fill=(178, 186, 196))
    d.text((66, 352), "ESP32-C5  +  HLK-LD2450", font=font(26), fill=ACCENT)
    s.save(os.path.join(OUT, "social-preview.png"), optimize=True)
    for n in ("exploded-raw.png", "exploded-raw.json", "social-raw.png"):
        os.remove(os.path.join(OUT, n))
    to_jpeg()


def to_jpeg():
    for n in ["hero", "front", "rear", "exploded"] + [f"step-{i}" for i in range(1, 8)]:
        p = os.path.join(OUT, n + ".png")
        if os.path.exists(p):
            Image.open(p).convert("RGB").save(p[:-4] + ".jpg", quality=90, optimize=True, progressive=True)
            os.remove(p)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for a in sys.argv[1:] or sys.exit(__doc__):
        {"screens": screens, "finish": finish}[a]()
