#!/usr/bin/env python3
"""Generate BuddyBot/home_screen_v1/home_assets.h.

Inputs
  --bg      reference background picture (sea + grass), any size, portrait
  --sprite  images/mascot_77x96_transparent.png (true-resolution sprite)
Output
  --out     C header with indexed PROGMEM arrays (land layer, clouds, mascot)

The sky is NOT stored: the firmware draws it per time of day. Only the land
layer (sea + grass, rows LAND_Y0..159) is stored as palette indices, so the
firmware can re-tint the 40-ish palette entries for morning/evening/night.

Usage: python3 tools/make_home_assets.py --bg ref.jpg --sprite images/mascot_77x96_transparent.png \
           --out BuddyBot/home_screen_v1/home_assets.h
"""
import argparse, random
import numpy as np
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument("--bg", required=True)
ap.add_argument("--sprite", required=True)
ap.add_argument("--out", required=True)
a = ap.parse_args()

W, H, Y0 = 128, 160, 78            # screen size, first land row (horizon highlight)
GROUND = (126, 171, 112)

# ---------------------------------------------------------------- land layer
bg = Image.open(a.bg).convert("RGB")
scale = W / bg.width
gy = next(y for y in range(int(bg.height * .6), bg.height)
          if (lambda p: p[1] > p[0] + 30 and p[1] > p[2] + 30)(bg.getpixel((bg.width // 2, y))))
y0 = int(round(gy - 93 / scale))                       # put grass line at screen row 93
canvas = Image.new("RGB", (bg.width, y0 + int(H / scale)), GROUND); canvas.paste(bg, (0, 0))
crop = canvas.crop((0, y0, bg.width, y0 + int(H / scale))).resize((W, H), Image.BOX)
q = crop.quantize(colors=28, method=Image.MEDIANCUT, dither=Image.Dither.NONE).convert("RGB")
px = q.load()
g_ref = q.getpixel((60, 150))
close = lambda p, c, t: sum(abs(x - y) for x, y in zip(p, c)) <= t

bands = [(152,200,114),(140,188,110),(128,176,106),(115,163,102),(102,150,98),(89,137,93),(76,124,88)]
bayer = [[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]
GTOP = 100
ground = {(x, y) for y in range(GTOP, H) for x in range(W) if close(px[x, y], g_ref, 14)}
def band(x, y):
    lv = (y - GTOP) / (H - 1 - GTOP) * (len(bands) - 1); i = int(lv); f = lv - i
    if i >= len(bands) - 1: return bands[-1]
    return bands[i + 1] if (bayer[y % 4][x % 4] + .5) / 16 < f else bands[i]
for (x, y) in ground: px[x, y] = band(x, y)
TEMP_BOX = (2, 133, 64, 156)                           # keep text area clean
blocked = lambda x, y: TEMP_BOX[0] <= x <= TEMP_BOX[2] and TEMP_BOX[1] <= y <= TEMP_BOX[3]
rnd = random.Random(7); placed = []; tries = 0
while len(placed) < 26 and tries < 2000:
    tries += 1; x = rnd.randint(3, 124); y = rnd.randint(104, 157)
    if blocked(x, y) or any(abs(x-a_)<8 and abs(y-b_)<5 for a_, b_ in placed): continue
    if not all(p in ground for p in [(x,y),(x-1,y-1),(x+1,y-1),(x,y-2)]): continue
    placed.append((x, y)); b = band(x, y)
    dark = tuple(max(0, v - 26) for v in b); light = tuple(min(255, v + 22) for v in b)
    for p in [(x,y),(x-1,y-1),(x+1,y-1)]: px[p] = dark
    px[(x, y-2)] = dark if rnd.random() < .5 else light; px[(x, y-1)] = light
flowers = []; tries = 0
while len(flowers) < 6 and tries < 3000:
    tries += 1; x = rnd.randint(5, 122); y = rnd.randint(110, 155)
    if blocked(x-2,y-2) or blocked(x+2,y+2) or any(abs(x-a_)<14 and abs(y-b_)<10 for a_, b_ in flowers): continue
    if not all(p in ground for p in [(x,y),(x-1,y),(x+1,y),(x,y-1),(x,y+1)]): continue
    flowers.append((x, y)); pet = (255,255,255) if len(flowers) % 2 else (255,176,196)
    for p in [(x-1,y),(x+1,y),(x,y-1),(x,y+1)]: px[p] = pet
    px[(x, y)] = (255, 214, 90)
land = q.crop((0, Y0, W, H))
lq = land.quantize(colors=64, method=Image.MEDIANCUT, dither=Image.Dither.NONE)
pal = lq.getpalette()[:64 * 3]
used = sorted(set(lq.getdata())); remap = {o: i for i, o in enumerate(used)}
land_pal = [tuple(pal[o*3:o*3+3]) for o in used]
land_idx = [remap[v] for v in lq.getdata()]

# ---------------------------------------------------------------- clouds
CLOUD_PAL = [(0,0,0), (255,255,255), (232,237,252), (192,201,238)]   # 0 = transparent
def cloud(w, h, circles):
    m = np.zeros((h, w), bool)
    for cx, cy, r in circles:
        for y in range(h):
            for x in range(w):
                if (x-cx)**2 + (y-cy)**2 <= r*r: m[y, x] = True
    m[h-2:, :] = m[h-3:h-2, :].repeat(2, axis=0)       # flat bottom
    out = np.zeros((h, w), np.uint8)
    ys, xs = np.where(m); top, bot = ys.min(), ys.max()
    for y, x in zip(ys, xs):
        t = (y - top) / max(1, bot - top)
        out[y, x] = 1 if t < .30 else (2 if t < .72 else 3)
    return out
clouds = [
    cloud(34, 14, [(9,9,5),(17,6,6),(26,8,6),(14,10,5),(22,10,5),(30,10,4)]),
    cloud(22, 10, [(6,6,4),(12,4,4),(17,6,4),(10,7,4)]),
    cloud(28, 12, [(7,8,4),(14,5,5),(21,7,5),(12,8,4),(25,9,3)]),
]

# ---------------------------------------------------------------- mascot 39x48
sp = np.array(Image.open(a.sprite).convert("RGBA"))
MPAL = [(0,0,0), (240,235,187), (0,0,0), (199,196,151), (116,100,77), (93,95,97), (207,129,5)]
# index 0 = transparent, 1 = body, 2 = outline, 3 = shade, 4 = tail, 5 = ears/feet, 6 = cheeks
look = {(240,235,187):1, (0,0,0):2, (199,196,151):3, (116,100,77):4, (93,95,97):5, (207,129,5):6}
mim = np.zeros((48, 39), np.uint8)
for y in range(48):
    for x in range(39):
        r, g, b, al = sp[min(95, 2*y), min(76, 2*x + 1)]
        if al: mim[y, x] = look.get((int(r), int(g), int(b)), 1)

# ---------------------------------------------------------------- write header
def arr(name, data, per=24, typ="uint8_t"):
    s = f"const {typ} {name}[{len(data)}] PROGMEM = {{\n"
    for i in range(0, len(data), per): s += "  " + ",".join(str(int(v)) for v in data[i:i+per]) + ",\n"
    return s + "};\n"
with open(a.out, "w") as f:
    f.write("// AUTO-GENERATED by tools/make_home_assets.py - do not edit by hand.\n#pragma once\n#include <Arduino.h>\n\n")
    f.write(f"#define LAND_Y0 {Y0}\n#define LAND_H {H-Y0}\n#define LAND_COLORS {len(land_pal)}\n")
    f.write("// land layer: sea + grass (rows LAND_Y0..159), palette indices, RGB palette re-tinted at runtime\n")
    f.write(arr("LAND_PAL", [c for p in land_pal for c in p]))
    f.write(arr("LAND_IDX", land_idx, 32))
    f.write("\n// clouds: index 0 transparent, 1 light, 2 body, 3 shadow\n")
    f.write(arr("CLOUD_PAL", [c for p in CLOUD_PAL for c in p]))
    for i, c in enumerate(clouds):
        f.write(f"#define CLOUD{i}_W {c.shape[1]}\n#define CLOUD{i}_H {c.shape[0]}\n")
        f.write(arr(f"CLOUD{i}_IDX", c.flatten(), 34))
    f.write("\n// mascot 39x48: 0 transparent, 1 body, 2 outline, 3 shade, 4 tail, 5 ears/feet, 6 cheeks\n")
    f.write("#define MIMI_W 39\n#define MIMI_H 48\n")
    f.write(arr("MIMI_PAL", [c for p in MPAL for c in p]))
    f.write(arr("MIMI_IDX", mim.flatten(), 39))
print("land colors", len(land_pal), "| land bytes", len(land_idx), "| mascot px", int((mim > 0).sum()))
