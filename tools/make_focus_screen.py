#!/usr/bin/env python3
"""Spookify Focus Mode screen design, 160x128 landscape (the 128x160 TFT is mounted sideways).
Original pixel-art redraw of the user's reference (an orange digital clock with two flip-style digit panels). The clock fills the WHOLE screen.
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

# ---- background: only visible in the 4 rounded corners
for y in range(H):
    for x in range(W): put(x, y, (10, 8, 34))

OUT = (66, 32, 26)                      # dark brown outline
AMB_T, AMB_B = (240, 176, 70), (196, 108, 40)
# ---- top button + base slab (behind the body)
rrect(104, 0, 130, 9, 2, OUT, vgrad(0, 9, (226, 150, 62), (190, 100, 38)))
rrect(10, 116, 149, 127, 3, OUT, vgrad(116, 127, (200, 116, 44), (150, 76, 32)))
# ---- body (amber casing) fills the whole screen
rrect(0, 5, 159, 122, 10, OUT, vgrad(5, 122, AMB_T, AMB_B))
for x in range(8, 152): put(x, 7, lerp(get(x, 7), (255, 232, 160), .5))           # casing top highlight
rn = random.Random(9)
for _ in range(70):                                                              # mottled paint blotches on the casing
    x, y = rn.randint(2, 157), rn.randint(7, 120)
    if x < 6 or x > 153 or y < 11 or y > 115: put(x, y, lerp(get(x, y), (150, 80, 30) if rn.random() < .6 else (255, 205, 110), .45))
# ---- screen (dark navy glass)
rrect(6, 11, 153, 115, 7, OUT, vgrad(11, 115, (62, 66, 98), (40, 44, 72)))
for x in range(14, 146): put(x, 13, lerp(get(x, 13), (110, 116, 160), .35))
for dx in range(-7, 8):                                                          # glossy highlight, right side
    for dy in range(-5, 6):
        if (dx / 7.0) ** 2 + (dy / 5.0) ** 2 <= 1: put(137 + dx, 34 + dy, lerp((140, 130, 188), (176, 166, 214), (dy + 5) / 10))
# ---- two orange digit panels
SEG = {'0': "abcdef", '1': "bc", '2': "abged", '3': "abgcd", '4': "fgbc", '5': "afgcd", '6': "afgedc", '7': "abc", '8': "abcdefg", '9': "abcdfg"}
def panel(x0, text):
    y0, y1 = 30, 98
    rrect(x0, y0, x0 + 50, y1, 5, OUT, vgrad(y0, y1, (236, 140, 58), (190, 96, 38)))
    for x in range(x0 + 4, x0 + 47): put(x, y0 + 1, lerp(get(x, y0 + 1), (255, 220, 150), .45))
    r = random.Random(x0)
    for _ in range(16): put(r.randint(x0 + 3, x0 + 47), r.randint(y0 + 3, y1 - 3), (244, 172, 96))   # speckles
    for n, ch in enumerate(text):
        dx, dy, w, h, t = x0 + 4 + n * 24, y0 + 11, 18, 46, 4
        mid = dy + h // 2 - t // 2
        rects = {'a': (dx + t - 1, dy, w - 2 * t + 2, t), 'g': (dx + t - 1, mid, w - 2 * t + 2, t), 'd': (dx + t - 1, dy + h - t, w - 2 * t + 2, t),
                 'f': (dx, dy + t - 1, t, mid - dy - t + 3), 'b': (dx + w - t, dy + t - 1, t, mid - dy - t + 3),
                 'e': (dx, mid + t - 1, t, dy + h - t - mid - t + 3), 'c': (dx + w - t, mid + t - 1, t, dy + h - t - mid - t + 3)}
        for sg in SEG[ch]:
            rx, ry, rw, rh = rects[sg]
            for yy in range(ry, ry + rh):
                for xx in range(rx, rx + rw): put(xx, yy, (54, 24, 14))
            for xx in range(rx, rx + rw): put(xx, ry, (92, 44, 24))        # tiny top bevel
panel(14, MM); panel(71, SS)
cv = ((cv.astype(np.uint16) >> 3 << 3) | (cv.astype(np.uint16) >> 5)).astype(np.uint8)   # RGB565-exact
Image.fromarray(cv).save(out); Image.fromarray(cv).resize((800, 640), Image.NEAREST).save(out.replace("160x128", "preview_800x640"))
print("saved", out)
