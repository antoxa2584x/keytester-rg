"""Draw the 32x32 menu icon (icon.bmp): a tiny DS whose top screen glows with
a press counter and whose bottom screen shows the buttons, A lit up.

Hand-placed pixels on a fixed 16-colour palette; index 0 (magenta) is
transparent.

Usage: python tools/gen_icon.py [--preview]   (--preview also writes an 8x icon_preview.png)
"""
import os
import struct
import sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

PALETTE = [
    (255, 0, 255),   # 0 transparent
    (17, 19, 26),    # 1 outline
    (38, 42, 53),    # 2 shell
    (58, 64, 80),    # 3 shell highlight
    (26, 29, 37),    # 4 hinge / shell shade
    (7, 11, 8),      # 5 screen black
    (5, 8, 6),       # 6 screen scanline
    (107, 255, 143), # 7 phosphor
    (70, 170, 95),   # 8 phosphor mid
    (32, 80, 45),    # 9 phosphor glow
    (20, 48, 28),    # 10 glow on scanline
    (200, 255, 215), # 11 hot white-green
]
T, OUT, SHELL, HI, SHADE, BLK, SCAN, PH, MID, GLOW, GLOW_S, HOT = range(12)

# 3x5 digits
DIGITS = {
    "0": ["###", "#.#", "#.#", "#.#", "###"],
    "4": ["#.#", "#.#", "###", "..#", "..#"],
    "2": ["###", "..#", "###", "#..", "###"],
}

px = [[T] * 32 for _ in range(32)]


def put(x, y, c):
    if 0 <= x < 32 and 0 <= y < 32:
        px[y][x] = c


def rect(x0, y0, x1, y1, c):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            put(x, y, c)


def shell(x0, y0, x1, y1):
    """Rounded shell half with outline, top highlight and bottom shade."""
    rect(x0 + 1, y0, x1 - 1, y1, OUT)
    rect(x0, y0 + 1, x1, y1 - 1, OUT)
    rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, SHELL)
    for x in range(x0 + 2, x1 - 1):
        put(x, y0 + 1, HI)
    for x in range(x0 + 2, x1 - 1):
        put(x, y1 - 1, SHADE)


def screen(x0, y0, x1, y1):
    for y in range(y0, y1 + 1):
        rect(x0, y, x1, y, SCAN if (y - y0) % 2 else BLK)


def glow_pixel(x, y):
    """Lit pixel with a halo on its dark neighbours."""
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        c = px[y + dy][x + dx]
        if c == BLK:
            put(x + dx, y + dy, GLOW)
        elif c == SCAN:
            put(x + dx, y + dy, GLOW_S)


# top lid and bottom base, joined by the hinge
shell(3, 1, 28, 15)
rect(5, 15, 26, 16, SHADE)
shell(2, 16, 29, 30)
rect(5, 16, 26, 16, SHADE)

# top screen: "042" counter with a prompt line under it
screen(6, 3, 25, 13)
lit = []
for i, ch in enumerate("042"):
    for r, row in enumerate(DIGITS[ch]):
        for c, on in enumerate(row):
            if on == "#":
                lit.append((9 + i * 5 + c, 4 + r, PH))
for x in range(8, 11):
    lit.append((x, 11, MID))  # "> _" cursor line
lit.append((12, 11, PH))
for x, y, c in lit:
    glow_pixel(x, y)
for x, y, c in lit:
    put(x, y, c)

# bottom screen: d-pad outline left, ABXY right with A pressed
screen(6, 18, 25, 28)
for d in range(-2, 3):  # d-pad
    put(10 + d, 23, MID)
    put(10, 23 + d, MID)
put(10, 23, GLOW)
for x, y in [(19, 19), (16, 22), (19, 25)]:  # X, Y, B as 2x2 dots
    rect(x, y, x + 1, y + 1, MID)
a = [(22, 22), (23, 22), (22, 23), (23, 23)]  # A, pressed
for x, y in a:
    glow_pixel(x, y)
for x, y in a:
    put(x, y, PH)
put(22, 22, HOT)
for x in (12, 13, 15, 16):  # SELECT / START
    put(x, 27, GLOW)

def write_bmp4(path):
    """4-bit BMP, which ndstool takes as the banner icon directly (index 0 is
    transparent). Going through grit's GRF instead leaves chunk headers in
    the banner with this ndstool, scrambling the icon."""
    pal = PALETTE + [(0, 0, 0)] * (16 - len(PALETTE))
    rows = b"".join(
        bytes((px[y][x] << 4) | px[y][x + 1] for x in range(0, 32, 2)) for y in range(31, -1, -1)
    )
    pal_bytes = b"".join(bytes((b, g, r, 0)) for r, g, b in pal)
    off = 14 + 40 + len(pal_bytes)
    header = b"BM" + struct.pack("<IHHI", off + len(rows), 0, 0, off)
    info = struct.pack("<IiiHHIIiiII", 40, 32, 32, 1, 4, 0, len(rows), 2835, 2835, 16, 16)
    with open(path, "wb") as f:
        f.write(header + info + pal_bytes + rows)


write_bmp4(os.path.join(ROOT, "icon.bmp"))
img = Image.new("P", (32, 32))
flat = [v for rgb in PALETTE for v in rgb]
img.putpalette(flat + [0] * (768 - len(flat)))
img.putdata([c for row in px for c in row])

# 3DS: 48x48 with real alpha. Doubling the pixel art first keeps its edges
# from smearing when it is brought down to 1.5x.
rgba = img.convert("RGBA")
rgba.putdata([(0, 0, 0, 0) if p[:3] == PALETTE[T] else p for p in rgba.getdata()])
rgba.resize((64, 64), Image.NEAREST).resize((48, 48), Image.LANCZOS).save(os.path.join(ROOT, "3ds", "icon.png"))

if "--preview" in sys.argv:
    img.convert("RGB").resize((256, 256), Image.NEAREST).save(os.path.join(ROOT, "build-host", "icon_preview.png"))
