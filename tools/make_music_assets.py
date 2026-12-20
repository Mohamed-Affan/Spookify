#!/usr/bin/env python3
"""Spookify music screen: design mockup (160x128 landscape, the TFT is mounted sideways) AND firmware assets.
Draws an original neon night-city background; the mascot is the user's sprite with pink headphones drawn on top.
Outputs:
  <out.png>        the full mockup (background + bars + mascot + UI), exact TFT size
  --header <h>     song_assets.h for BuddyBot/song_testv1: background layer (RGB565, no UI/bars/mascot)
                   + mascot-with-headphones as an indexed sprite
Usage: python3 tools/make_music_assets.py images/music_screen_160x128.png --header BuddyBot/song_testv1/song_assets.h
       [--sprite images/mascot_77x96_transparent.png]
Lyrics in the mockup are original placeholder text."""
import sys, random, math
import numpy as np
from PIL import Image

W, H = 160, 128
import os
args = sys.argv[1:]
def opt(name, default=None):
    if name in args: i = args.index(name); v = args[i + 1]; del args[i:i + 2]; return v
    return default
header_path = opt("--header")
sprite_path = opt("--sprite", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "images", "mascot_77x96_transparent.png"))
out_path = args[0]
cv = np.zeros((H, W, 3), np.uint8)
def put(x, y, c):
    if 0 <= x < W and 0 <= y < H: cv[y, x] = c
def get(x, y): return tuple(int(v) for v in cv[y, x])
def lerp(a, b, t): t = max(0.0, min(1.0, t)); return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))
def rect(x0, y0, x1, y1, c):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1): put(x, y, c)
BAYER = [[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]
def dgrad(y, stops):   # vertical gradient, ordered-dithered between 24 bands (pixel-art look)
    return None

# ---------------------------------------------------------------- sky (dithered gradient)
SKY = [(0, (8,6,34)), (50, (40,20,92)), (80, (130,44,140)), (96, (226,80,150))]
def sky_color(y):
    for (y0, c0), (y1, c1) in zip(SKY, SKY[1:]):
        if y <= y1: return lerp(c0, c1, (y - y0) / (y1 - y0))
    return SKY[-1][1]
LEVELS = 28
for y in range(0, 97):
    for x in range(W):
        lv = y / 96 * (LEVELS - 1); i = int(lv); f = lv - i
        j = i + 1 if (BAYER[y & 3][x & 3] + .5) / 16 < f else i
        put(x, y, sky_color(min(96, j * 96 / (LEVELS - 1))))
rnd = random.Random(11)
for _ in range(46):                                     # stars
    x, y = rnd.randint(1, W - 2), rnd.randint(1, 52)
    c = rnd.choice([(255,235,130), (255,150,210), (130,235,255), (255,255,255)])
    put(x, y, c)
    if rnd.random() < .22:
        for dx, dy in ((1,0),(-1,0),(0,1),(0,-1)): put(x + dx, y + dy, lerp(get(x + dx, y + dy), c, .55))

# ---------------------------------------------------------------- retro moon-sun behind the mascot
cx, cy, R = 126, 40, 16
for y in range(cy - R, cy + R + 1):
    for x in range(cx - R, cx + R + 1):
        if (x - cx) ** 2 + (y - cy) ** 2 <= R * R:
            dy = y - cy
            if dy > 2 and ((dy - 3) % 4) >= 3: continue      # stripe cuts in the lower half
            put(x, y, lerp((255,226,120), (255,70,170), (y - (cy - R)) / (2 * R)))

# ---------------------------------------------------------------- skyline (two layers)
SHORE = 96
def building(x0, w, h, top, dark, windows, seed):
    r = random.Random(seed); y0 = SHORE - h
    for y in range(y0, SHORE):
        t = (y - y0) / h
        base = lerp(top, dark, t * 1.5)
        for x in range(x0, x0 + w): put(x, y, base)
    for x in range(x0, x0 + w): put(x, y0, lerp(top, (255,255,255), .35))
    if windows:
        for wy in range(y0 + 4, SHORE - 3, 4):
            for wx in range(x0 + 2, x0 + w - 2, 3):
                if r.random() < .38 - (wy - y0) / h * .12:
                    c = r.choice([(255,214,120), (255,214,120), (120,232,255), (255,130,205)])
                    put(wx, wy, c); put(wx + 1, wy, c); put(wx, wy + 1, c); put(wx + 1, wy + 1, c)
    if w > 11 and h > 40:                                              # antenna + blinking red dot
        put(x0 + w // 2, y0 - 1, (255,255,255)); put(x0 + w // 2, y0 - 2, (255,255,255)); put(x0 + w // 2, y0 - 3, (255,60,80))
x = -4; r = random.Random(5)
while x < W:                                                           # far layer
    w = r.randint(10, 17); h = r.randint(16, 40)
    building(x, w, h, (110, 60, 170), (36, 18, 84), False, x + 1000); x += w + r.randint(0, 2)
tops = [(255,92,200), (255,150,92), (92,224,255), (186,112,255), (255,92,200)]
x = 2; r = random.Random(8); k = 0
while x < W:                                                           # near layer
    w = r.randint(11, 19); h = r.choice([26, 34, 42, 50, 58, 66]) if k % 4 != 3 else 24
    building(x, w, h, tops[k % len(tops)], (24, 12, 62), True, x); x += w + r.randint(0, 1); k += 1

# ---------------------------------------------------------------- promenade, water, reflection
rect(0, SHORE, W - 1, 107, (22, 14, 56))
rect(0, SHORE, W - 1, SHORE, (92, 240, 255)); rect(0, SHORE + 1, W - 1, SHORE + 1, (255, 90, 190))
for lx in range(8, W, 24):                                             # lamp posts with a small glow
    rect(lx, SHORE - 5, lx, SHORE - 1, (60, 50, 110)); put(lx, SHORE - 6, (255, 240, 170))
    for dx, dy in ((1,0),(-1,0),(0,-1)): put(lx + dx, SHORE - 6 + dy, lerp(get(lx + dx, SHORE - 6 + dy), (255,240,170), .5))
for y in range(108, H):
    base = lerp((34, 16, 86), (12, 8, 44), (y - 108) / 20)
    for x in range(W):
        sx = x + (1 if (y // 2) % 2 else -1); src = SHORE - 1 - (y - 108) * 1
        sc = get(max(0, min(W - 1, sx)), max(0, src))
        put(x, y, lerp(base, sc, .22))
for y in range(110, H, 3):                                             # ripple streaks
    for x in range(((y * 7) % 11), W, 17):
        for dx in range(3): put(x + dx, y, lerp(get(min(W - 1, x + dx), y), (160, 190, 255), .22))

BG = cv.copy()   # static layer for the firmware (no bars / mascot / UI)
# ---------------------------------------------------------------- equalizer bars (bottom)
HEIGHTS = [5,9,14,8,17,11,6,15,19,10,7,13,18,12,5,9,16,11,8,14,19,10,6,12,7]
for i, h in enumerate(HEIGHTS):
    x0 = 5 + i * 6
    for yy in range(h):
        y = H - 2 - yy
        c = lerp((255, 70, 170), (90, 236, 255), yy / 19)
        for x in range(x0, x0 + 5): put(x, y, c)
    for x in range(x0, x0 + 5): put(x, H - 2 - h, (255, 255, 255))        # bright cap
for i, h in enumerate(HEIGHTS):                                        # dark gap lines so bars read as separate blocks
    pass

# ---------------------------------------------------------------- mascot (user's sprite, re-sampled to 39x48) + headphones
sp = np.array(Image.open(sprite_path).convert("RGBA"))
PADX, PADY = 4, 4
msk = np.zeros((48 + PADY, 39 + 2 * PADX, 3), np.uint8); mal = np.zeros(msk.shape[:2], bool)
for y in range(48):
    for x in range(39):
        r_, g_, b_, a_ = sp[min(95, 2 * y), min(76, 2 * x + 1)]
        if a_: msk[y + PADY, x + PADX] = (r_, g_, b_); mal[y + PADY, x + PADX] = True
def mput(x, y, c): x += PADX; y += PADY; msk[y, x] = c; mal[y, x] = True
BLK, PINK, PINK_D, PINK_L = (0,0,0), (255,70,160), (170,24,98), (255,170,215)
def cup(x0, y0):                      # ear cup 5x8 with outline
    for y in range(y0 - 1, y0 + 9):
        for x in range(x0 - 1, x0 + 6): mput(x, y, BLK)
    for y in range(y0, y0 + 8):
        for x in range(x0, x0 + 5): mput(x, y, PINK)
    for y in range(y0, y0 + 8): mput(x0 + 4, y, PINK_D)
    mput(x0 + 1, y0 + 1, PINK_L); mput(x0 + 1, y0 + 2, PINK_L)
# headband: arc over the head from cup to cup (2 px thick, black outline)
def band():
    pts = []
    for s in range(0, 61):
        t = s / 60; x = (1 - t) ** 2 * 2 + 2 * (1 - t) * t * 12 + t * t * 22; y = (1 - t) ** 2 * 16 + 2 * (1 - t) * t * 0 + t * t * 14
        pts.append((int(round(x)), int(round(y))))
    pts = list(dict.fromkeys(pts))
    for (x, y) in pts:
        for dx in range(-2, 3):
            for dy in range(-2, 3):
                if abs(dx) + abs(dy) <= 2: mput(x + dx, y + dy, BLK)
    for (x, y) in pts:
        for dx in (0, 1):
            for dy in (0, 1): mput(x + dx, y + dy, PINK)
    for (x, y) in pts[::3]: mput(x, y, PINK_L)
band(); cup(-1, 15); cup(21, 13)
mimg = Image.fromarray(np.dstack([msk, (mal * 255).astype(np.uint8)]), "RGBA")
MX, MY = 108, 105 - 47 - PADY + 4 - 2                                  # feet on the promenade (y~105)
# soft shadow
for dy in range(-2, 3):
    for dx in range(-14, 15):
        if (dx * dx) / 196 + (dy * dy) / 5 <= 1:
            c = get(MX + PADX + 19 + dx, 104 + dy); put(MX + PADX + 19 + dx, 104 + dy, lerp(c, (4, 2, 20), .6))
for y in range(mimg.height):
    for x in range(mimg.width):
        if mimg.getpixel((x, y))[3]: put(MX + x, MY + y, mimg.getpixel((x, y))[:3])

# ---------------------------------------------------------------- tiny font (5x7)
F = {
 'a':[0,0,0b01110,0b00001,0b01111,0b10001,0b01111], 'b':[0b10000,0b10000,0b10110,0b11001,0b10001,0b10001,0b11110],
 'c':[0,0,0b01110,0b10000,0b10000,0b10001,0b01110], 'd':[0b00001,0b00001,0b01101,0b10011,0b10001,0b10001,0b01111],
 'e':[0,0,0b01110,0b10001,0b11111,0b10000,0b01110], 'h':[0b10000,0b10000,0b10110,0b11001,0b10001,0b10001,0b10001],
 'i':[0b00100,0,0b01100,0b00100,0b00100,0b00100,0b01110], 'l':[0b01100,0b00100,0b00100,0b00100,0b00100,0b00100,0b01110],
 'n':[0,0,0b10110,0b11001,0b10001,0b10001,0b10001], 'o':[0,0,0b01110,0b10001,0b10001,0b10001,0b01110],
 't':[0b01000,0b01000,0b11100,0b01000,0b01000,0b01001,0b00110], 'w':[0,0,0b10001,0b10001,0b10101,0b10101,0b01010],
 'y':[0,0,0b10001,0b10001,0b01111,0b00001,0b01110], 'f':[0b00110,0b01001,0b01000,0b11100,0b01000,0b01000,0b01000], 'g':[0,0,0b01111,0b10001,0b01111,0b00001,0b01110], ' ':[0]*7,
 '0':[0b01110,0b10001,0b10001,0b10001,0b10001,0b10001,0b01110], '1':[0b00100,0b01100,0b00100,0b00100,0b00100,0b00100,0b01110],
 '2':[0b01110,0b10001,0b00001,0b00010,0b00100,0b01000,0b11111], '3':[0b01110,0b10001,0b00001,0b00110,0b00001,0b10001,0b01110],
 '4':[0b00010,0b00110,0b01010,0b10010,0b11111,0b00010,0b00010], ':':[0,0b00100,0,0,0b00100,0,0],
}
OUTL = (6, 4, 26)
def text(s, x, y, c, adv=6, colors=None, outline=True):
    if outline:
        for n, ch in enumerate(s):
            for r, row in enumerate(F[ch]):
                for k in range(5):
                    if row & (1 << (4 - k)):
                        for dx in (-1, 0, 1):
                            for dy in (-1, 0, 1):
                                if (dx or dy): put(x + n * adv + k + dx, y + r + dy, OUTL)
    for n, ch in enumerate(s):
        col = colors[n] if colors else c
        for r, row in enumerate(F[ch]):
            for k in range(5):
                if row & (1 << (4 - k)): put(x + n * adv + k, y + r, col)

# ---------------------------------------------------------------- UI panel (translucent) + borders
for y in range(0, SHORE):
    for x in range(0, 116):
        f = min(1.0, (116 - x) / 34.0)
        put(x, y, lerp(get(x, y), (6, 4, 28), .66 * f))

CREAM = (255, 250, 224)
# controls row  (back / play-pause / next)
def tri_left(cx, cy, c):   # 7 wide, 9 tall triangle pointing left
    for i in range(5):
        for j in range(-i, i + 1): put(cx - 3 + (4 - i) - 0, cy + j, c) if False else None
    for col in range(5):
        half = col; 
        for j in range(-(4 - col), 4 - col + 1): put(cx - 3 + col, cy + j, c)
def back(cx, cy, c):
    for col in range(5):
        for j in range(-(col), col + 1): put(cx - 2 + (4 - col), cy + j, c) if False else None
    # triangle pointing left (wide at right)
    for col in range(6):
        for j in range(-col, col + 1): put(cx - 5 + (5 - col) + 0, cy + j, c) if False else None
def tri(cx, cy, c, left):  # pointing left or right, 5 wide 9 tall
    for col in range(5):
        h = col if left else 4 - col
        x = cx - 2 + (4 - col if left else col)
        for j in range(-(4 - h) if False else -h, h + 1): pass
    for col in range(5):
        half = 4 - col if not left else col      # right-pointing: tall at left
        x = cx - 2 + col
        for j in range(-half, half + 1): put(x, cy + j, c)
def skip_icon(cx, cy, c, left):
    # two triangles-ish: [bar][triangle]
    if left:
        for yy in range(-4, 5): put(cx - 5, cy + yy, c); put(cx - 4, cy + yy, c)
        for col in range(6):
            half = 4 - (5 - col) * 4 // 5 if False else (col * 4) // 5
            for j in range(-half, half + 1): put(cx - 2 + col, cy + j, c)
    else:
        for yy in range(-4, 5): put(cx + 5, cy + yy, c); put(cx + 4, cy + yy, c)
        for col in range(6):
            half = ((5 - col) * 4) // 5
            for j in range(-half, half + 1): put(cx - 3 + col, cy + j, c)
skip_icon(23, 17, CREAM, True); skip_icon(79, 17, CREAM, False)
# play/pause button: pink disc + two pause bars
for y in range(-8, 9):
    for x in range(-8, 9):
        d = x * x + y * y
        if d <= 64: put(51 + x, 17 + y, (255,70,160) if d <= 56 else (255, 140, 205))
rect(48, 12, 49, 21, (255, 255, 255)); rect(53, 12, 54, 21, (255, 255, 255))
# progress bar
rect(10, 31, 92, 32, (70, 56, 130)); rect(10, 31, 41, 32, (255,70,160))
for y in range(-2, 3):
    for x in range(-2, 3):
        if x * x + y * y <= 5: put(42 + x, 31 + y, (255, 255, 255))
text("0:42", 10, 37, (160, 150, 215), adv=6); text("2:30", 92 - 4 * 6 + 1, 37, (160, 150, 215), adv=6)
# lyrics: previous line dim, current line karaoke-highlighted, next line dim
DIM = (128, 116, 190)
text("neon bay", 10, 52, DIM)
cols = [(255, 120, 200)] * 8 + [(255, 255, 255)] * 5     # "feel the" already sung, "beat" still to come
text("feel the beat", 10, 64, None, colors=cols)
rect(10, 73, 10 + 8 * 6 - 2, 73, (255, 120, 200))        # underline = sung part
text("hold on tight", 10, 78, DIM)

# floating notes around the mascot
NOTE = [0b00110, 0b00101, 0b00101, 0b00100, 0b01100, 0b11100, 0b01000]
def note(x, y, c):
    for r, row in enumerate(NOTE):
        for k in range(5):
            if row & (1 << (4 - k)): put(x + k, y + r, c)
note(103, 56, (255, 230, 130)); note(150, 47, (130, 235, 255)); note(143, 70, (255, 150, 210))


def to565(a): a = a.astype(np.uint16); return ((a[..., 0] >> 3) << 11) | ((a[..., 1] >> 2) << 5) | (a[..., 2] >> 3)
if header_path:
    bg = BG.copy()
    def blend(x, y, c, a):
        if 0 <= x < W and 0 <= y < H: bg[y, x] = lerp(tuple(int(v) for v in bg[y, x]), c, a)
    for dy in range(-2, 3):                      # mascot shadow (static: the mascot stays on this spot)
        for dx in range(-14, 15):
            if (dx * dx) / 196 + (dy * dy) / 5 <= 1: blend(MX + PADX + 19 + dx, 104 + dy, (4, 2, 20), .6)
    for y in range(0, SHORE):                    # soft dark fade behind the text (no box)
        for x in range(0, 116): blend(x, y, (6, 4, 28), .66 * min(1.0, (116 - x) / 34.0))
    bg565 = to565(bg)
    # mascot: indexed, 0 = transparent
    pal = [(0, 0, 0)]; idx = np.zeros(mal.shape, np.uint8)
    for y in range(mal.shape[0]):
        for x in range(mal.shape[1]):
            if mal[y, x]:
                c = tuple(int(v) & 0xF8 if i != 1 else int(v) & 0xFC for i, v in enumerate(msk[y, x]))
                if c not in pal: pal.append(c)
                idx[y, x] = pal.index(c)
    assert len(pal) < 256
    def rows(a, per): 
        flat = [int(v) for v in a.flatten()]
        return ",\n".join("  " + ",".join(f"0x{v:04X}" if per == 4 else f"{v}" for v in flat[i:i + 16]) for i in range(0, len(flat), 16))
    ph, pw = mal.shape
    with open(header_path, "w") as f:
        f.write("// GENERATED by tools/make_music_assets.py - do not edit by hand, regenerate instead.\n#pragma once\n#include <stdint.h>\n#include <pgmspace.h>\n\n")
        f.write(f"constexpr int SONG_BG_W = {W}, SONG_BG_H = {H};\n// static background layer, native RGB565 (use with setSwapBytes(true) + pushImage)\n")
        f.write(f"const uint16_t SONG_BG[{W * H}] PROGMEM = {{\n{rows(bg565, 4)}\n}};\n\n")
        f.write(f"// mascot with pink headphones, {pw}x{ph} px incl. padding. index 0 = transparent.\nconstexpr int SONG_MIMI_W = {pw}, SONG_MIMI_H = {ph};\n")
        f.write(f"constexpr int SONG_MIMI_X = {MX}, SONG_MIMI_Y = {MY};   // top-left where it stands on the promenade\n")
        f.write(f"const uint16_t SONG_MIMI_PAL[{len(pal)}] PROGMEM = {{{','.join('0x%04X' % int(to565(np.array([[c]], np.uint8))[0, 0]) for c in pal)}}};\n")
        f.write(f"const uint8_t SONG_MIMI_IDX[{pw * ph}] PROGMEM = {{\n{rows(idx, 2)}\n}};\n")
    print("wrote", header_path, "palette", len(pal), "colours; sprite", pw, "x", ph, "at", MX, MY)

cv = ((cv.astype(np.uint16) >> 3 << 3) | (cv.astype(np.uint16) >> 5)).astype(np.uint8)
cv[...,1] = ((np.array(cv[...,1], dtype=np.uint16)))
Image.fromarray(cv).save(out_path)
print("saved", out_path, cv.shape)
