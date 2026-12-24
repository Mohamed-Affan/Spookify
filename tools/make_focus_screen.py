#!/usr/bin/env python3
"""Spookify Focus Mode screen design, 160x128 landscape (the 128x160 TFT is mounted sideways).
Layout follows the user's sketch: an orange digital clock that fills the WHOLE screen. Left panel = hour (one digit
sits on the right, the other slot is blank), right panel = minutes. "am" / "pm" labels sit in the left margin and a
small indicator dot in the left panel's top-left corner marks the active one. Original pixel art, redrawn from the
user's clock illustration (not a copy of it).
Firmware background (no digits): python3 tools/make_focus_screen.py x.png --header BuddyBot/spookify_main/focus_assets.h
Usage: python3 tools/make_focus_screen.py images/focus_screen_160x128.png [HOUR MINUTE am|pm]   e.g. ... 7 17 am"""
import sys, random
import numpy as np
from PIL import Image
W, H = 160, 128
args = sys.argv[1:]
HEADER = None
if "--header" in args:
    i = args.index("--header"); HEADER = args[i + 1]; del args[i:i + 2]
sys.argv = [sys.argv[0]] + args
out = sys.argv[1]
hh = int(sys.argv[2]) if len(sys.argv) > 2 else 7
mm = int(sys.argv[3]) if len(sys.argv) > 3 else 17
ap = sys.argv[4] if len(sys.argv) > 4 else "am"
HOUR_TXT, MIN_TXT = f"{hh:>2}", f"{mm:02d}"
cv = np.zeros((H, W, 3), np.uint8)
def put(x, y, c):
    if 0 <= x < W and 0 <= y < H: cv[y, x] = c
def get(x, y): return tuple(int(v) for v in cv[y, x])
def lerp(a, b, t): t = max(0.0, min(1.0, t)); return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))
BAYER = [[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]
def inside(x, y, x0, y0, x1, y1, r):
    if x < x0 or x > x1 or y < y0 or y > y1: return False
    cx = x0 + r if x < x0 + r else (x1 - r if x > x1 - r else x); cy = y0 + r if y < y0 + r else (y1 - r if y > y1 - r else y)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r + r * 0.6
def rrect(x0, y0, x1, y1, r, outline, fillfn):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            if inside(x, y, x0, y0, x1, y1, r):
                put(x, y, outline if not inside(x, y, x0 + 1, y0 + 1, x1 - 1, y1 - 1, max(0, r - 1)) else fillfn(x, y))
def vgrad(y0, y1, c0, c1):   # dithered vertical gradient (pixel-art look)
    return lambda x, y: lerp(c0, c1, ((y - y0) + (BAYER[y & 3][x & 3] - 7.5) / 16 * 2.2) / max(1, y1 - y0))

for y in range(H):                                   # background: only visible in the 4 rounded corners
    for x in range(W): put(x, y, (10, 8, 34))
OUT = (66, 32, 26)
# ---- casing fills the whole screen
rrect(0, 0, 159, 127, 9, OUT, vgrad(0, 127, (240, 176, 70), (196, 108, 40)))
for x in range(8, 152): put(x, 2, lerp(get(x, 2), (255, 232, 160), .5))
rn = random.Random(9)
for _ in range(60):                                  # mottled paint on the casing
    x, y = rn.randint(2, 157), rn.randint(2, 125)
    if x < 5 or x > 154 or y < 5 or y > 122: put(x, y, lerp(get(x, y), (150, 80, 30) if rn.random() < .6 else (255, 205, 110), .45))
# ---- dark glass
rrect(5, 5, 154, 122, 6, OUT, vgrad(5, 122, (62, 66, 98), (40, 44, 72)))
for x in range(12, 148): put(x, 7, lerp(get(x, 7), (110, 116, 160), .35))

# ---- 7-segment digits with pointed (hexagon) segments
SEG = {'0': "abcdef", '1': "bc", '2': "abged", '3': "abgcd", '4': "fgbc", '5': "afgcd", '6': "afgedc", '7': "abc", '8': "abcdefg", '9': "abcdfg", ' ': ""}
DARK, BEV = (54, 24, 14), (96, 46, 24)
def hseg(x, y, L, t):       # horizontal hexagon segment
    for r in range(t):
        trim = (t - 1) // 2 - min(r, t - 1 - r)
        for xx in range(x + trim, x + L - trim): put(xx, y + r, DARK if r else BEV)
def vseg(x, y, L, t):       # vertical hexagon segment
    for c in range(t):
        trim = (t - 1) // 2 - min(c, t - 1 - c)
        for yy in range(y + trim, y + L - trim): put(x + c, yy, DARK)
def digit(dx, dy, ch, w=24, h=76, t=7):
    yc = dy + h // 2; Lh = w - 2; Lv = h // 2 - 1
    S = {'a': ('h', dx + 1, dy), 'g': ('h', dx + 1, yc - t // 2), 'd': ('h', dx + 1, dy + h - t),
         'f': ('v', dx, dy + 1), 'b': ('v', dx + w - t, dy + 1), 'e': ('v', dx, yc), 'c': ('v', dx + w - t, yc)}
    for sg in SEG[ch]:
        k, x, y = S[sg]
        hseg(x, y, Lh, t) if k == 'h' else vseg(x, y, Lv, t)
PY0, PY1 = 12, 115
def panel(x0, text, dot_y=None):
    rrect(x0, PY0, x0 + 60, PY1, 6, OUT, vgrad(PY0, PY1, (236, 140, 58), (190, 96, 38)))
    for x in range(x0 + 5, x0 + 56): put(x, PY0 + 1, lerp(get(x, PY0 + 1), (255, 220, 150), .45))
    r = random.Random(x0)
    for _ in range(26): put(r.randint(x0 + 3, x0 + 57), r.randint(PY0 + 3, PY1 - 3), (244, 172, 96))      # speckles
    if HEADER is None:
        for n, ch in enumerate(text): digit(x0 + 4 + n * 29, PY0 + 14, ch)
    if dot_y is not None and HEADER is None:                           # am/pm indicator dot, top-left of the panel
        for dy in range(-2, 3):
            for dx in range(-2, 3):
                if dx * dx + dy * dy <= 5: put(x0 + 7 + dx, dot_y + dy, DARK)
LBL_AM_Y, LBL_PM_Y = 22, 36
panel(23, HOUR_TXT, dot_y=LBL_AM_Y + 3 if ap == "am" else LBL_PM_Y + 3)
panel(89, MIN_TXT)
# ---- am / pm labels in the left margin
F = {'a': [0,0,0b01110,0b00001,0b01111,0b10001,0b01111], 'm': [0,0,0b11010,0b10101,0b10101,0b10101,0b10101],
     'p': [0,0,0b11110,0b10001,0b11110,0b10000,0b10000]}
def text(s, x, y, col):
    for p in range(1, 2):          # no outline: the glass is dark enough and the outline blurs the tiny letters
        for n, ch in enumerate(s):
            for r_, row in enumerate(F[ch]):
                for k in range(5):
                    if row & (1 << (4 - k)):
                        if p == 0:
                            for dx in (-1, 0, 1):
                                for dy in (-1, 0, 1): put(x + n * 6 + k + dx, y + r_ + dy, (14, 12, 40))
                        else: put(x + n * 6 + k, y + r_, col)
if HEADER is None: text("am", 8, LBL_AM_Y, (255, 190, 100) if ap == "am" else (120, 112, 165))
if HEADER is None: text("pm", 8, LBL_PM_Y, (255, 190, 100) if ap == "pm" else (120, 112, 165))

cv = ((cv.astype(np.uint16) >> 3 << 3) | (cv.astype(np.uint16) >> 5)).astype(np.uint8)   # RGB565-exact
if HEADER:
    a = cv.astype(np.uint16); v = ((a[..., 0] >> 3) << 11) | ((a[..., 1] >> 2) << 5) | (a[..., 2] >> 3)
    flat = [int(t) for t in v.flatten()]
    with open(HEADER, "w") as f:
        f.write("// GENERATED by tools/make_focus_screen.py --header - do not edit by hand, regenerate instead.\n#pragma once\n#include <stdint.h>\n#include <pgmspace.h>\n\n")
        f.write("// Focus Mode clock background (casing, glass, two orange panels). Digits, labels and the dot are drawn by the firmware.\n")
        f.write(f"constexpr int FOCUS_BG_W = {W}, FOCUS_BG_H = {H};\nconst uint16_t FOCUS_BG[{W * H}] PROGMEM = {{\n")
        f.write(",\n".join("  " + ",".join("0x%04X" % t for t in flat[i:i + 16]) for i in range(0, len(flat), 16)) + "\n};\n")
    print("wrote", HEADER); sys.exit(0)
Image.fromarray(cv).save(out); Image.fromarray(cv).resize((800, 640), Image.NEAREST).save(out.replace("160x128", "preview_800x640"))
print("saved", out)
