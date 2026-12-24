#!/usr/bin/env python3
from PIL import Image
import numpy as np
from pathlib import Path

source = Path("assets/naruto_war_arc_32x32_walk_atlas.png")
out = Path("include/naruto_sprite.h")
im = Image.open(source).convert("RGBA")
if im.size != (96, 128):
    raise SystemExit(f"Expected 96x128 sprite atlas, got {im.size}")

opaque = [im.getpixel((x, y))[:3] for y in range(128) for x in range(96)
          if im.getpixel((x, y))[3] >= 128]
sample = Image.new("RGB", (len(opaque), 1))
sample.putdata(opaque)
quantized = sample.quantize(colors=15, method=Image.Quantize.MEDIANCUT)
raw = quantized.getpalette()[:45]
colors = [tuple(raw[i:i+3]) for i in range(0, 45, 3)]
palette = [0]
for r, g, b in colors:
    palette.append((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10))

color_array = np.asarray(colors, dtype=np.int16)
pixels = np.zeros((128, 96), dtype=np.uint8)
for y in range(128):
    for x in range(96):
        r, g, b, a = im.getpixel((x, y))
        if a >= 128:
            distances = ((color_array - np.array([r, g, b])) ** 2).sum(axis=1)
            pixels[y, x] = int(distances.argmin()) + 1

lines = [
    "#ifndef NARUTO_SPRITE_H", "#define NARUTO_SPRITE_H", "#include <gba.h>", "",
    "// 12 32x32 frames. Atlas rows: down, left, right, up.",
    "static const u16 narutoPalette[16] = {"
]
for i in range(0, 16, 8):
    lines.append("    " + ", ".join(f"0x{v:04X}" for v in palette[i:i+8]) + ",")
lines += ["};", "", "static const u8 narutoFrames[12][32 * 32] = {"]
for row in range(4):
    for col in range(3):
        frame = pixels[row*32:(row+1)*32, col*32:(col+1)*32].flatten()
        lines.append("    {")
        for i in range(0, 1024, 32):
            lines.append("        " + ", ".join(str(int(v)) for v in frame[i:i+32]) + ",")
        lines.append("    },")
lines += ["};", "", "#endif"]
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text("\n".join(lines) + "\n")
print(f"Generated {out} from {source}")
