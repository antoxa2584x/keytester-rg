"""Render README screenshots with the host preview, framed in a DS shell.

Build the preview first (see README), then: python tools/make_screenshots.py
Writes docs/hero.png, docs/demo.gif, docs/exit.png, docs/3ds.png and docs/icon.png.
"""
import os
import subprocess
import tempfile
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = ".exe" if os.name == "nt" else ""
PREVIEW = os.path.join(ROOT, "build-host", "preview" + EXE)
PREVIEW_3DS = os.path.join(ROOT, "build-host", "preview3ds" + EXE)  # built with -D__3DS__
DOCS = os.path.join(ROOT, "docs")
SCR_W, SCR_H, GAP = 512, 384, 16  # preview output is 2x, screens stacked with a gap
SHELL, HINGE, PAD = (38, 42, 53), (26, 29, 37), 20


def render(frames, scenario, exe=PREVIEW, *extra):
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "f.ppm")
        subprocess.run([exe, path, str(frames), str(scenario), *extra], check=True)
        im = Image.open(path).convert("RGB")
        im.load()
    return im.crop((0, 0, SCR_W, SCR_H)), im.crop((0, SCR_H + GAP, SCR_W, 2 * SCR_H + GAP))


def framed(top, bottom):
    w, h = SCR_W + 2 * PAD, SCR_H + 2 * PAD
    out = Image.new("RGBA", (w, 2 * h + 14), (0, 0, 0, 0))
    d = ImageDraw.Draw(out)
    d.rounded_rectangle([0, 0, w - 1, h - 1], 26, fill=SHELL)
    d.rectangle([24, h, w - 25, h + 13], fill=HINGE)
    d.rounded_rectangle([0, h + 14, w - 1, 2 * h + 13], 26, fill=SHELL)
    out.paste(top, (PAD, PAD))
    out.paste(bottom, (PAD, h + 14 + PAD))
    return out


def framed_3ds(frames, scenario):
    """3DS layout: the UI centred 1:1 on 400x240 / 320x240 screens with the
    in-app bezel; the top screen as a red/cyan anaglyph of its two eyes."""
    def anaglyph(left, right):
        return Image.merge("RGB", (left.convert("L"), right.convert("L"), right.convert("L")))

    top = anaglyph(*render(frames, scenario, PREVIEW_3DS, "3d"))
    side = anaglyph(*render(frames, scenario, PREVIEW_3DS, "sides3d"))
    _, bottom = render(frames, scenario, PREVIEW_3DS, "sides")
    bg, bezel = (7, 11, 8), (33, 79, 47)

    def screen(img, w):
        out = Image.new("RGB", (w * 2, 480), bg)
        ox, oy = (w * 2 - SCR_W) // 2, (480 - SCR_H) // 2
        ImageDraw.Draw(out).rounded_rectangle([ox - 8, oy - 8, ox + SCR_W + 7, oy + SCR_H + 7], 4, outline=bezel, width=2)
        out.paste(img, (ox, oy))
        return out

    t, b = screen(top, 400), screen(bottom, 320)
    # stick panels, placed as source/3ds/main.c places them
    sw = 2 * 64
    t.paste(side.crop((0, 0, sw, SCR_H)), (2 * (72 - 6 - 64), 48))
    t.paste(side.crop((sw, 0, 2 * sw, SCR_H)), (2 * (72 + 256 + 6), 48))
    pad = 28
    w = t.width + 2 * pad
    out = Image.new("RGBA", (w, t.height + b.height + 4 * pad + 18), (0, 0, 0, 0))
    d = ImageDraw.Draw(out)
    d.rounded_rectangle([0, 0, w - 1, t.height + 2 * pad - 1], 34, fill=SHELL)
    y = t.height + 2 * pad
    d.rectangle([40, y, w - 41, y + 17], fill=HINGE)
    d.rounded_rectangle([0, y + 18, w - 1, out.height - 1], 34, fill=SHELL)
    out.paste(t, (pad, pad))
    out.paste(b, ((w - b.width) // 2, y + 18 + pad))
    return out


def main():
    os.makedirs(DOCS, exist_ok=True)

    shots = [framed(*render(120, 0)), framed(*render(90, 2)), framed(*render(80, 3))]
    gap = 40
    hero = Image.new("RGBA", (sum(s.width for s in shots) + gap * (len(shots) + 1), shots[0].height + 2 * gap), (17, 19, 26, 255))
    x = gap
    for s in shots:
        hero.alpha_composite(s, (x, gap))
        x += s.width + gap
    hero = hero.resize((hero.width // 2, hero.height // 2), Image.LANCZOS)
    hero.convert("RGB").save(os.path.join(DOCS, "hero.png"), optimize=True)

    shot = framed_3ds(104, 0)
    shot.resize((shot.width // 2, shot.height // 2), Image.LANCZOS).save(os.path.join(DOCS, "3ds.png"), optimize=True)

    framed(*render(70, 1)).save(os.path.join(DOCS, "exit.png"), optimize=True)

    frames = []
    for f in range(4, 132, 2):
        im = framed(*render(f, 0))
        bg = Image.new("RGB", im.size, (17, 19, 26))
        bg.paste(im, (0, 0), im)
        frames.append(bg.resize((im.width * 3 // 4, im.height * 3 // 4), Image.LANCZOS).quantize(64))
    frames[0].save(os.path.join(DOCS, "demo.gif"), save_all=True, append_images=frames[1:],
                   duration=33, loop=0, optimize=True)

    icon = Image.open(os.path.join(ROOT, "icon.bmp")).convert("RGBA")
    icon.putdata([(0, 0, 0, 0) if p[:3] == (255, 0, 255) else p for p in icon.getdata()])
    icon.resize((128, 128), Image.NEAREST).save(os.path.join(DOCS, "icon.png"))


if __name__ == "__main__":
    main()
