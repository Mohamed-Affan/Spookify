#!/usr/bin/env python3
"""Spookify Focus Mode screen design, 160x128 landscape (the 128x160 TFT is mounted sideways).
Original pixel-art redraw of the user's reference (an orange digital clock with two flip-style digit panels).
Usage: python3 tools/make_focus_screen.py images/focus_screen_160x128.png [MM SS]   e.g. ... 24 59"""
import sys, random
import numpy as np
from PIL import Image
W, H = 160, 128
out = sys.argv[1]; MM = sys.argv[2] if len(sys.argv) > 2 else "24"; SS = sys.argv[3] if len(sys.argv) > 3 else "59"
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

# ---- background: dark purple gradient + a few stars
for y in range(H):
    for x in range(W): put(x, y, lerp((10, 8, 34), (38, 20, 74), ((y + (BAYER[y & 3][x & 3] - 7.5) / 4) / H)))
rnd = random.Random(3)
for _ in range(30):
    x, y = rnd.randint(1, W - 2), rnd.randint(1, 22 if rnd.random() < .7 else 120)
    put(x, y, rnd.choice([(255, 235, 130), (255, 150, 210), (130, 235, 255), (230, 230, 255)]))
# soft shadow on the "desk"
for y in range(100, 112):
    for x in range(10, 150):
        e = ((x - 80) / 74.0) ** 2 + ((y - 103) / 8.0) ** 2
        if e <= 1: put(x, y, lerp(get(x, y), (4, 2, 18), .55 * (1 - e * .6)))

OUT = (66, 32, 26)                      # dark brown outline
AMB_T, AMB_B = (240, 176, 70), (196, 108, 40)
# ---- top button + base slab (behind the body)
rrect(108, 21, 129, 30, 2, OUT, vgrad(21, 30, (226, 150, 62), (190, 100, 38)))
rrect(14, 94, 146, 102, 3, OUT, vgrad(94, 102, (200, 116, 44), (150, 76, 32)))
# ---- body (amber casing)
rrect(6, 28, 153, 98, 8, OUT, vgrad(28, 98, AMB_T, AMB_B))
for x in range(12, 148): put(x, 30, lerp(get(x, 30), (255, 232, 160), .5))        # casing top highlight
rn = random.Random(9)
for _ in range(34):                                                              # mottled paint blotches (darker + lighter)
    x, y = rn.randint(9, 150), rn.choice([rn.randint(30, 33), rn.randint(93, 96), rn.randint(31, 95)])
    if (x < 11 or x > 148 or y < 33 or y > 93): put(x, y, lerp(get(x, y), (150, 80, 30) if rn.random() < .6 else (255, 205, 110), .45))
# ---- screen (dark navy glass)
rrect(11, 33, 148, 93, 5, OUT, vgrad(33, 93, (62, 66, 98), (40, 44, 72)))
for x in range(16, 143): put(x, 35, lerp(get(x, 35), (110, 116, 160), .35))
for dx in range(-5, 6):                                                          # glossy highlight, top-right
    for dy in range(-4, 5):
        if (dx / 5.0) ** 2 + (dy / 4.0) ** 2 <= 1: put(136 + dx, 46 + dy, lerp((140, 130, 188), (176, 166, 214), (dy + 4) / 8))
# ---- two orange digit panels
def panel(x0, text):
    y0, y1 = 42, 82
    rrect(x0, y0, x0 + 40, y1, 4, OUT, vgrad(y0, y1, (236, 140, 58), (190, 96, 38)))
    for x in range(x0 + 3, x0 + 38): put(x, y0 + 1, lerp(get(x, y0 + 1), (255, 220, 150), .45))
    r = random.Random(x0)
    for _ in range(9): put(r.randint(x0 + 3, x0 + 37), r.randint(y0 + 3, y1 - 3), (244, 172, 96))   # speckles
    SEG = {'0': "abcdef", '1': "bc", '2': "abged", '3': "abgcd", '4': "fgbc", '5': "afgcd", '6': "afgedc", '7': "abc", '8': "abcdefg", '9': "abcdfg"}
    for n, ch in enumerate(text):
        dx, dy, w, h, t = x0 + 4 + n * 18, 48, 15, 28, 3
        mid = dy + h // 2 - 1
        rects = {'a': (dx + 2, dy, w - 4, t), 'g': (dx + 2, mid, w - 4, t), 'd': (dx + 2, dy + h - t, w - 4, t),
                 'f': (dx, dy + 2, t, h // 2 - 2), 'b': (dx + w - t, dy + 2, t, h // 2 - 2),
                 'e': (dx, mid + 2, t, h // 2 - 2), 'c': (dx + w - t, mid + 2, t, h // 2 - 2)}
        for s in SEG[ch]:
            rx, ry, rw, rh = rects[s]
            for yy in range(ry, ry + rh):
                for xx in range(rx, rx + rw): put(xx, yy, (54, 24, 14))
            for xx in range(rx, rx + rw): put(xx, ry, (92, 44, 24))        # tiny top bevel
panel(20, MM); panel(70, SS)
# ---- small label
F = {'f':[0b00110,0b01001,0b01000,0b11100,0b01000,0b01000,0b01000], 'o':[0,0,0b01110,0b10001,0b10001,0b10001,0b01110],
     'c':[0,0,0b01110,0b10000,0b10000,0b10001,0b01110], 'u':[0,0,0b10001,0b10001,0b10001,0b10011,0b01101],
     's':[0,0,0b01111,0b10000,0b01110,0b00001,0b11110]}
def text(s, x, y, col):
    for p in range(2):
        for n, ch in enumerate(s):
            for r, row in enumerate(F[ch]):
                for k in range(5):
                    if row & (1 << (4 - k)):
                        if p == 0:
                            for dx in (-1, 0, 1):
                                for dy in (-1, 0, 1): put(x + n * 6 + k + dx, y + r + dy, (6, 4, 26))
                        else: put(x + n * 6 + k, y + r, col)
text("focus", 65, 113, (190, 180, 235))
cv = ((cv.astype(np.uint16) >> 3 << 3) | (cv.astype(np.uint16) >> 5)).astype(np.uint8)   # RGB565-exact
Image.fromarray(cv).save(out); Image.fromarray(cv).resize((800, 640), Image.NEAREST).save(out.replace("160x128", "preview_800x640"))
print("saved", out)
