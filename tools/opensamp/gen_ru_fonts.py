#!/usr/bin/env python3
"""
Generate HD 1024x1024 Cyrillic (CP1251) + Latin font atlases for GTA: San Andreas (sa_modern).
Output format (models/fonts_ru.bin):
  - 4 bytes magic: b"RUF1"
  - 4 bytes uint32: atlas size (1024)
  - 256 bytes: font 0 proportional widths (out of 32)
  - 256 bytes: font 1 proportional widths (out of 32)
  - 4 bytes uint32: compressed RGBA size for font 0 + font 1 (total 2 * 1024 * 1024 * 4 raw)
  - N bytes: zlib-compressed RGBA pixels (font 0 followed by font 1)
"""

import os
import struct
import zlib
from PIL import Image, ImageDraw, ImageFont

ATLAS_SIZE = 1024
GRID = 16
CELL = ATLAS_SIZE // GRID  # 64 px per cell

# Build 256-slot character table matching Font.cpp's MapRussianGlyph()
CHARS = [""] * 256
# 0..95: ASCII 0x20..0x7F
for i in range(96):
    CHARS[i] = chr(0x20 + i)
# 96..127: CP1251 uppercase А..Я (0xC0..0xDF)
for i in range(32):
    CHARS[96 + i] = bytes([0xC0 + i]).decode("cp1251")
# 128..159: CP1251 lowercase а..я (0xE0..0xFF)
for i in range(32):
    CHARS[128 + i] = bytes([0xE0 + i]).decode("cp1251")
# Extra Russian punctuation & Ё/ё
CHARS[160] = "Ё"
CHARS[161] = "ё"
CHARS[162] = "№"
CHARS[163] = "«"
CHARS[164] = "»"
CHARS[165] = "—"
CHARS[166] = "–"
CHARS[167] = "…"

FONT_SPECS = [
    # Font 0: Bank/SpaceAge (menus, HUD, headings) — bold condensed
    ("/System/Library/Fonts/Supplemental/Arial Narrow Bold.ttf", 48, 2),
    # Font 1: Standard/Heading (subtitles, help text, stats) — crisp sans bold
    ("/System/Library/Fonts/Supplemental/Arial Bold.ttf", 44, 2),
]


def render_atlas(ttf_path: str, pt_size: int, x_pad: int):
    font = ImageFont.truetype(ttf_path, pt_size)
    # Render into grayscale alpha mask, then convert to white + alpha RGBA
    alpha_img = Image.new("L", (ATLAS_SIZE, ATLAS_SIZE), 0)
    draw = ImageDraw.Draw(alpha_img)
    widths = bytearray(256)

    # Measure baseline using 'А' and 'g' so all letters align cleanly inside 64x64 cell
    ascent, descent = font.getmetrics()
    # Place text near top-left of cell with small margin (matching GTA:SA PrintChar cell origin)
    y_offset = max(2, (CELL - (ascent + descent)) // 2)

    for idx in range(256):
        ch = CHARS[idx]
        if not ch or ch == " ":
            widths[idx] = 10
            continue
        col = idx & 0xF
        row = idx >> 4
        cx = col * CELL
        cy = row * CELL

        bbox = draw.textbbox((0, 0), ch, font=font)
        gw = bbox[2] - bbox[0]
        # Draw inside cell, clamped so it never bleeds into adjacent cell
        draw_x = cx + x_pad - min(0, bbox[0])
        draw_y = cy + y_offset

        # Render onto temporary cell image to guarantee zero bleed across 64x64 cell boundary
        cell_img = Image.new("L", (CELL, CELL), 0)
        cell_draw = ImageDraw.Draw(cell_img)
        cell_draw.text((x_pad - min(0, bbox[0]), y_offset), ch, fill=255, font=font)
        alpha_img.paste(cell_img, (cx, cy))

        # Proportional width in GTA:SA units (0..32 where 32 = full cell width)
        adv = font.getlength(ch)
        prop_w = int(round((adv + x_pad) * 32.0 / CELL))
        prop_w = max(6, min(31, prop_w))
        widths[idx] = prop_w

    return bytes(widths), alpha_img.tobytes()


def rle_encode(data: bytes) -> bytes:
    """Simple byte RLE: [count (1..255), value] pairs."""
    out = bytearray()
    n = len(data)
    i = 0
    while i < n:
        v = data[i]
        run = 1
        while i + run < n and data[i + run] == v and run < 255:
            run += 1
        out.append(run)
        out.append(v)
        i += run
    return bytes(out)


def main():
    out_path = "/Users/lakomoor/ported/gtasa/GTA_SA_1.0/models/fonts_ru.bin"
    os.makedirs(os.path.dirname(out_path), exist_ok=True)

    w0, a0 = render_atlas(*FONT_SPECS[0])
    w1, a1 = render_atlas(*FONT_SPECS[1])

    raw = a0 + a1
    comp = rle_encode(raw)

    with open(out_path, "wb") as f:
        f.write(b"RUF2")
        f.write(struct.pack("<I", ATLAS_SIZE))
        f.write(w0)
        f.write(w1)
        f.write(struct.pack("<I", len(comp)))
        f.write(comp)

    print(f"Generated {out_path}: {os.path.getsize(out_path) / 1024:.1f} KB (raw alpha {len(raw) / 1048576:.1f} MB)")


if __name__ == "__main__":
    main()
