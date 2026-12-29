#!/usr/bin/env python3
from PIL import Image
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
walk_colors = [tuple(raw[i:i+3]) for i in range(0, 45, 3)]
# Reserve five extra hardware palette entries for the blue/cyan Rasengan.
chakra_colors = [
    (18, 52, 145),   # deep blue shadow
    (20, 91, 220),   # saturated blue
    (38, 145, 255),  # bright blue
    (92, 205, 255),  # cyan highlight
    (220, 247, 255), # pale chakra glow
]
colors = walk_colors + chakra_colors
palette = [0]
for r, g, b in colors:
    palette.append((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10))

pixels = [[0 for _ in range(96)] for _ in range(128)]
for y in range(128):
    for x in range(96):
        r, g, b, a = im.getpixel((x, y))
        if a >= 128:
            best, best_distance = 0, None
            for i, (pr, pg, pb) in enumerate(walk_colors):
                distance = (r-pr)**2 + (g-pg)**2 + (b-pb)**2
                if best_distance is None or distance < best_distance:
                    best, best_distance = i, distance
            pixels[y][x] = best + 1

lines = [
    "#ifndef NARUTO_SPRITE_H", "#define NARUTO_SPRITE_H", "#include <gba.h>", "",
    "// 12 32x32 frames. Atlas rows: down, left, right, up.",
    "// Right-facing row is mirrored horizontally to correct its orientation.",
    f"static const u16 narutoPalette[{len(palette)}] = {{"
]
for i in range(0, len(palette), 8):
    lines.append("    " + ", ".join(f"0x{v:04X}" for v in palette[i:i+8]) + ",")
lines += ["};", "", "static const u8 narutoFrames[12][32 * 32] = {"]
for row in range(4):
    for col in range(3):
        frame = [pixels[y][x] for y in range(row*32, (row+1)*32)
                 for x in range(col*32, (col+1)*32)]
        if row == 2:
            frame = [frame[y*32 + (31-x)] for y in range(32) for x in range(32)]
        lines.append("    {")
        for i in range(0, 1024, 32):
            lines.append("        " + ", ".join(str(v) for v in frame[i:i+32]) + ",")
        lines.append("    },")
# Read eight dedicated 32x32 action frames: four punch frames, then four Rasengan frames.
attack_sheet = Image.open(Path("assets/naruto_attack_sprites_32x32.png")).convert("RGBA")
if attack_sheet.size != (128, 64):
    raise SystemExit(f"Expected 128x64 attack sprite sheet, got {attack_sheet.size}")

lines += ["};", "", "static const u8 narutoAttackFrames[8][32 * 32] = {"]
for frame_index in range(8):
    pose = attack_sheet.crop(((frame_index % 4) * 32, (frame_index // 4) * 32,
                              (frame_index % 4 + 1) * 32, (frame_index // 4 + 1) * 32))
    pose_pixels = []
    for y in range(32):
        for x in range(32):
            r, g, b, a = pose.getpixel((x, y))
            if a < 128:
                pose_pixels.append(0)
            else:
                # Keep Naruto's clothing/skin on the exact walk-cycle palette,
                # but route blue-dominant pixels to dedicated chakra colors.
                if b > r * 1.12 and b > g * 1.08:
                    match_colors = chakra_colors
                    palette_offset = len(walk_colors)
                else:
                    match_colors = walk_colors
                    palette_offset = 0
                best, best_distance = 0, None
                for i, (pr, pg, pb) in enumerate(match_colors):
                    distance = (r-pr)**2 + (g-pg)**2 + (b-pb)**2
                    if best_distance is None or distance < best_distance:
                        best, best_distance = i, distance
                pose_pixels.append(best + palette_offset + 1)
    lines.append("    {")
    for i in range(0, 1024, 32):
        lines.append("        " + ", ".join(str(v) for v in pose_pixels[i:i+32]) + ",")
    lines.append("    },")
lines += ["};", "", "#endif"]
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text("\n".join(lines) + "\n")
print(f"Generated {out} from {source}")
