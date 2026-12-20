#!/usr/bin/env python3
"""Turn the .raw RGB565 frames written by driver.cpp into PNGs (3x) and one contact sheet.
Usage: python3 render.py <folder with *.raw>"""
import sys, glob, os, numpy as np
from PIL import Image
d = sys.argv[1] if len(sys.argv) > 1 else "."
land = "--landscape" in sys.argv   # 160x128 (song test) instead of 128x160
files = sorted(glob.glob(os.path.join(d, "*.raw")))
ims = []
for f in files:
    a = np.fromfile(f, dtype=np.uint16).reshape((128, 160) if land else (160, 128))
    rgb = np.stack([((a >> 11) & 31) * 255 // 31, ((a >> 5) & 63) * 255 // 63, (a & 31) * 255 // 31], -1).astype(np.uint8)
    im = Image.fromarray(rgb).resize((480, 384) if land else (384, 480), Image.NEAREST); im.save(f[:-4] + ".png"); ims.append(im)
if ims:
    cols = min(2 if land else 4, len(ims)); rows = (len(ims) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * 488, rows * 392) if land else (cols * 392, rows * 488), (30, 30, 30))
    for i, im in enumerate(ims): sheet.paste(im, ((i % cols) * (488 if land else 392), (i // cols) * (392 if land else 488)))
    sheet.save(os.path.join(d, "sheet.png")); print("wrote", len(ims), "frames + sheet.png")
