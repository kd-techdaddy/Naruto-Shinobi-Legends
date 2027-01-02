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
chakra_colors = [
    (18, 52, 145), (20, 91, 220), (38, 145, 255),
    (92, 205, 255), (220, 247, 255),
]
palette = [0]
for r, g, b in walk_colors + chakra_colors:
    palette.append((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10))

pixels = [[0 for _ in range(96)] for _ in range(128)]
for y in range(128):
    for x in range(96):
        r, g, b, a = im.getpixel((x, y))
        if a >= 128:
            best = min(range(len(walk_colors)),
                       key=lambda i: (r-walk_colors[i][0])**2 +
                                     (g-walk_colors[i][1])**2 +
                                     (b-walk_colors[i][2])**2)
            pixels[y][x] = best + 1

lines = [
    "#ifndef NARUTO_SPRITE_H", "#define NARUTO_SPRITE_H", "#include <gba.h>", "",
    "// 12 32x32 frames. Atlas rows: down, left, right, up.",
    "// Right-facing row is mirrored horizontally to correct its orientation.",
    f"static const u16 narutoPalette[{len(palette)}] = {{"
]
for i in range(0, len(palette), 8):
    lines.append("    " + ", ".join(f"0x{v:04X}" for v in palette[i:i+8]) + ",")
lines += ["};", "", "static const u16* narutoBattlePalette = narutoPalette;", "", "static const u8 narutoFrames[12][32 * 32] = {"]
for row in range(4):
    for col in range(3):
        # Mirroring a left-facing cycle reverses its apparent travel direction.
        # Reverse the source frame order as well as flipping each frame so the
        # right-facing feet continue moving forward instead of moonwalking.
        source_col = 2 - col if row == 2 else col
        frame = [pixels[y][x] for y in range(row*32, (row+1)*32)
                 for x in range(source_col*32, (source_col+1)*32)]
        if row == 2:
            frame = [frame[y*32 + (31-x)] for y in range(32) for x in range(32)]
        lines.append("    {")
        for i in range(0, 1024, 32):
            lines.append("        " + ", ".join(str(v) for v in frame[i:i+32]) + ",")
        lines.append("    },")

attack_sheet = Image.open(Path("assets/naruto_attack_sprites_32x32.png")).convert("RGBA")
if attack_sheet.size != (128, 64):
    raise SystemExit(f"Expected 128x64 attack sprite sheet, got {attack_sheet.size}")

lines += ["};", "", "static const u8 narutoAttackFrames[8][32 * 32] = {"]
attack_frames = []
for frame_index in range(8):
    pose = attack_sheet.crop(((frame_index % 4) * 32, (frame_index // 4) * 32,
                              (frame_index % 4 + 1) * 32, (frame_index // 4 + 1) * 32))
    # Match the compact visible footprint of the walk-cycle sprite.
    bbox = pose.getbbox()
    if bbox:
        pose = pose.crop(bbox)
        pose.thumbnail((21, 27), Image.Resampling.NEAREST)
        fitted = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
        fitted.alpha_composite(pose, ((32-pose.width)//2, (32-pose.height)//2))
        pose = fitted

    pose_pixels = []
    for y in range(32):
        for x in range(32):
            r, g, b, a = pose.getpixel((x, y))
            if a < 128:
                pose_pixels.append(0)
                continue

            # The Rasengan is the orb at the extended, right-hand side of
            # each action pose. Force that orb to the reserved blue palette.
            is_rasengan_orb = (frame_index >= 4 and x >= 23 and 8 <= y <= 25)
            if is_rasengan_orb:
                pose_pixels.append(1 + len(walk_colors) + 2)
                continue

            match_colors = chakra_colors if (frame_index >= 4 and b > r * 1.12 and b > g * 1.08) else walk_colors
            offset = len(walk_colors) if match_colors is chakra_colors else 0
            best = min(range(len(match_colors)),
                       key=lambda i: (r-match_colors[i][0])**2 +
                                     (g-match_colors[i][1])**2 +
                                     (b-match_colors[i][2])**2)
            pose_pixels.append(best + offset + 1)

    attack_frames.append(pose_pixels)
    lines.append("    {")
    for i in range(0, 1024, 32):
        lines.append("        " + ", ".join(str(v) for v in pose_pixels[i:i+32]) + ",")
    lines.append("    },")
# Build a consistent 48x48 battle-only atlas: four walk frames,
# four punch poses, and four Rasengan poses.
battle_source_frames = []
for col in range(3):
    frame = [pixels[y][x] for y in range(64, 96) for x in range(col*32, (col+1)*32)]
    frame = [frame[y*32 + (31-x)] for y in range(32) for x in range(32)]
    # Keep walk art at its original pixel scale, centered in the 48px cell.
    fitted = [0] * (48 * 48)
    for sy in range(32):
        for sx in range(32):
            fitted[(sy + 8) * 48 + sx + 8] = frame[sy * 32 + sx]
    battle_source_frames.append(fitted)
battle_source_frames.append(battle_source_frames[1])
battle_source_frames.extend(attack_frames[:4])
battle_source_frames.extend(attack_frames[4:8])

lines += ["};", "", "static const u8 narutoBattleFrames[12][48 * 48] = {"]
for frame in battle_source_frames:
    if len(frame) == 1024:
        # Keep the original 32px walk silhouette crisp; do not enlarge it.
        fitted = [0] * (48 * 48)
        for sy in range(32):
            for sx in range(32):
                fitted[(sy + 8) * 48 + sx + 8] = frame[sy * 32 + sx]
        frame = fitted
    lines.append("    {")
    for i in range(0, 48 * 48, 48):
        lines.append("        " + ", ".join(str(v) for v in frame[i:i+48]) + ",")
    lines.append("    },")
lines += ["};", "", "#endif"]
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text("\n".join(lines) + "\n")
print(f"Generated {out} from {source}")
