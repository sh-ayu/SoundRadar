"""Draws the SoundRadar mod icon (assets/icon.png, 420x420) with Pillow.

Usage: python scripts/generate_icon.py

The art is original: a dark night-sky tile, radar sweep rings around a player dot,
and coloured blips that use the same category colours as src/core/Classifier.cpp.
Only standard Pillow is required (no fonts beyond the built-in bitmap font).
"""

from __future__ import annotations

import math
import pathlib

from PIL import Image, ImageDraw, ImageFilter

SIZE = 420
SS = 4  # supersampling factor for smooth edges
W = SIZE * SS

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "icon.png"

# Keep in sync with categoryColor() / categoryGlyph() in src/core/Classifier.cpp.
BLIPS = [
    # (angle in degrees, 0 = up, clockwise, radius fraction, AARRGGBB colour, glyph)
    (-32, 0.62, 0xFFE53935, "H"),  # hostile
    (63, 0.40, 0xFFFFB300, "N"),   # neutral
    (150, 0.70, 0xFF7CB342, "P"),  # passive
    (-118, 0.47, 0xFFFF7043, "X"),  # explosion
    (108, 0.78, 0xFFFFEB3B, "A"),  # projectile
    (-168, 0.30, 0xFFB0BEC5, "B"),  # block
]


def rgba(value: int) -> tuple[int, int, int, int]:
    return ((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF, (value >> 24) & 0xFF)


def radial_background() -> Image.Image:
    """Vertical dark-blue gradient with a soft glow behind the centre."""
    img = Image.new("RGB", (W, W))
    draw = ImageDraw.Draw(img)
    top = (10, 16, 30)
    bottom = (4, 8, 16)
    for y in range(W):
        t = y / (W - 1)
        colour = tuple(round(top[i] + (bottom[i] - top[i]) * t) for i in range(3))
        draw.line([(0, y), (W, y)], fill=colour)

    glow = Image.new("L", (W, W), 0)
    gdraw = ImageDraw.Draw(glow)
    cx = cy = W / 2
    for i in range(40, 0, -1):
        r = W * 0.55 * i / 40
        value = int(70 * (1 - i / 40) ** 1.6)
        gdraw.ellipse([cx - r, cy - r, cx + r, cy + r], fill=value)
    glow = glow.filter(ImageFilter.GaussianBlur(W * 0.02))
    tint = Image.new("RGB", (W, W), (34, 110, 170))
    img = Image.composite(tint, img, glow)
    return img.convert("RGBA")


def main() -> None:
    img = radial_background()
    draw = ImageDraw.Draw(img, "RGBA")
    cx = cy = W / 2
    max_r = W * 0.46
    line = max(2, round(W * 0.006))

    # Rings and crosshair.
    for frac in (0.34, 0.67, 1.0):
        r = max_r * frac
        draw.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(110, 205, 175, 165), width=line)
    for dx, dy in ((1, 0), (0, 1)):
        draw.line(
            [cx - max_r * dx, cy - max_r * dy, cx + max_r * dx, cy + max_r * dy],
            fill=(110, 205, 175, 70),
            width=line,
        )

    # Radar sweep: a translucent wedge from 0 up to 55 degrees clockwise.
    sweep = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    sdraw = ImageDraw.Draw(sweep)
    tip = (cx, cy)
    steps = 60
    for i in range(steps):
        a0 = -90 + 55 * i / steps
        a1 = -90 + 55 * (i + 1) / steps
        alpha = int(120 * (1 - i / steps) ** 1.4)
        sdraw.polygon(
            [
                tip,
                (cx + max_r * math.cos(math.radians(a0)), cy + max_r * math.sin(math.radians(a0))),
                (cx + max_r * math.cos(math.radians(a1)), cy + max_r * math.sin(math.radians(a1))),
            ],
            fill=(120, 240, 200, alpha),
        )
    sweep = sweep.filter(ImageFilter.GaussianBlur(W * 0.004))
    img.alpha_composite(sweep)

    # Blips with a soft halo, a filled disc and a dark glyph.
    blip_r = W * 0.052
    for angle, frac, colour, glyph in BLIPS:
        a = math.radians(angle - 90)
        bx = cx + math.cos(a) * max_r * frac
        by = cy + math.sin(a) * max_r * frac
        halo = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        hdraw = ImageDraw.Draw(halo)
        hr = blip_r * 1.9
        hdraw.ellipse([bx - hr, by - hr, bx + hr, by + hr], fill=(*(rgba(colour)[:3]), 110))
        halo = halo.filter(ImageFilter.GaussianBlur(W * 0.012))
        img.alpha_composite(halo)
        draw.ellipse([bx - blip_r, by - blip_r, bx + blip_r, by + blip_r], fill=rgba(colour), outline=(8, 12, 20, 230), width=line)
        # Built-in font scaled up for the glyph.
        glyph_img = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
        gdraw = ImageDraw.Draw(glyph_img)
        gdraw.text((20, 18), glyph, fill=(10, 14, 22, 235))
        glyph_img = glyph_img.resize((round(blip_r * 1.6), round(blip_r * 1.6)), Image.NEAREST)
        img.alpha_composite(glyph_img, (round(bx - blip_r * 0.8), round(by - blip_r * 0.8)))

    # Player dot at the centre with a listening-wave ring.
    dot_r = W * 0.035
    for frac, alpha, width in ((1.7, 150, 3), (2.6, 80, 2)):
        r = dot_r * frac
        draw.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(240, 248, 255, alpha), width=width * SS // 2 + 1)
    draw.ellipse([cx - dot_r, cy - dot_r, cx + dot_r, cy + dot_r], fill=(245, 250, 255, 255), outline=(40, 60, 80, 255), width=line)

    # Rounded outer frame.
    frame = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    fdraw = ImageDraw.Draw(frame)
    inset = round(W * 0.012)
    fdraw.rounded_rectangle(
        [inset, inset, W - inset - 1, W - inset - 1],
        radius=round(W * 0.13),
        outline=(110, 205, 175, 200),
        width=round(W * 0.012),
    )
    mask = Image.new("L", (W, W), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, W - 1, W - 1], radius=round(W * 0.16), fill=255)
    img.putalpha(Image.composite(img.getchannel("A"), Image.new("L", (W, W), 0), mask))
    img.alpha_composite(frame)

    img = img.resize((SIZE, SIZE), Image.LANCZOS)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    img.save(OUT, "PNG", optimize=True)
    print(f"wrote {OUT} ({SIZE}x{SIZE})")


if __name__ == "__main__":
    main()
