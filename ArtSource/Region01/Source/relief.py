"""Bake a chart from the exact elevation grid used for collision. Heights in metres."""
from pathlib import Path
import json
import sys
import numpy as np
from PIL import Image

cache = Path(sys.argv[1])
height = np.array(json.loads((cache / 'dem.json').read_bytes()), dtype=np.float32)[:, :, 0] * .01
assert height.shape == (513, 513)
# Four metre posts sampled at two metre pixel centres. The terrain runs from -1024 to +1024.
s = np.arange(1024) * .5 + .25
i = s.astype(int)
f = (s-i).astype(np.float32)
z = height[:, i]*(1-f) + height[:, i+1]*f
z = z[i, :]*(1-f[:, None]) + z[i+1, :]*f[:, None]
dy, dx = np.gradient(z, 2)
norm = np.sqrt(1 + dx*dx + dy*dy)
shade = (.58 + dx*.66 + dy*.48) / norm
slope = np.hypot(dx, dy)
# Two line weights at 5 and 20 metres. Suppress edges on flat, graded pads.
def isolines(interval):
    dist = abs((z + interval*.5) % interval - interval*.5)
    width = (.12 + .67*slope).clip(.1, 1.7)
    return (1 - dist/width).clip(0, 1) * (slope*10).clip(0, 1)
value = 19 * np.tanh(z/18) + 26*(shade-.58) + 17*isolines(5) + 14*isolines(20)
rgb = np.stack([37 + value*.68, 72 + value, 82 + value*1.05], axis=2)
Image.fromarray(rgb.clip(0,255).astype('uint8')).save(cache / 'Survey.png')
