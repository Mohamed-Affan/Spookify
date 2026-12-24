#!/usr/bin/env python3
"""Turns the *_WxH.raw dumps of driver_main into PNGs (3x) and one contact sheet per prefix.  python3 render_main.py [dir]"""
import sys, glob, re, os
import numpy as np
from PIL import Image
d = sys.argv[1] if len(sys.argv) > 1 else "."
for f in sorted(glob.glob(os.path.join(d, "*_*x*.raw"))):
    m = re.search(r"_(\d+)x(\d+)\.raw$", f); w, h = int(m.group(1)), int(m.group(2))
    a = np.fromfile(f, dtype=np.uint16)[:w * h].reshape(h, w)
    rgb = np.dstack([((a >> 11) & 31) << 3, ((a >> 5) & 63) << 2, (a & 31) << 3]).astype(np.uint8)
    Image.fromarray(rgb).resize((w * 3, h * 3), Image.NEAREST).save(f[:-4] + ".png")
print("rendered", len(glob.glob(os.path.join(d, '*_*x*.png'))), "frames")
