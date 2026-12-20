"""Builds the JavaSubtitles mod icon (assets/icon.png, 420x420) from assets/icon-source.png.

Usage: python scripts/generate_icon.py

The source is a screenshot of the subtitle overlay. It is padded to a square
without cropping the captions or arrows, using a blurred fill behind the
screenshot, and resized to the 420x420 icon used by LeviLauncher and lip.
Only standard Pillow is required.
"""

from __future__ import annotations

import pathlib

from PIL import Image, ImageEnhance, ImageFilter, ImageOps

SIZE = 420
ROOT = pathlib.Path(__file__).resolve().parent.parent
SOURCE = ROOT / "assets" / "icon-source.png"
OUT = ROOT / "assets" / "icon.png"


def main() -> None:
    source = Image.open(SOURCE).convert("RGB")
    width, height = source.size
    side = max(width, height)

    # Blurred, slightly darkened cover fill for the padded strips.
    fill = ImageOps.fit(source, (side, side), method=Image.LANCZOS, centering=(0.5, 0.5))
    fill = fill.filter(ImageFilter.GaussianBlur(side * 0.035))
    fill = ImageEnhance.Brightness(fill).enhance(0.55)

    canvas = Image.new("RGB", (side, side))
    canvas.paste(fill, (0, 0))
    canvas.paste(source, ((side - width) // 2, (side - height) // 2))

    icon = canvas.resize((SIZE, SIZE), Image.LANCZOS)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    icon.save(OUT, "PNG", optimize=True)
    print(f"wrote {OUT} ({SIZE}x{SIZE})")


if __name__ == "__main__":
    main()
