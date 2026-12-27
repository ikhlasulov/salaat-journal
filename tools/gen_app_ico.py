#!/usr/bin/env python3
"""Build src/assets/app.ico from the provided application icon PNG.

Source artwork: src/assets/app-icon.png (512x512 PNG rasterized from the
public-domain Appointment.svg from Wikimedia Commons). The icon is only
packaged into a Windows 7 compatible multi-size .ico.
"""
import os
from PIL import Image

from ico_util import save_ico

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = os.path.join(ROOT, "src", "assets", "app-icon.png")
OUT_DIR = os.path.join(ROOT, "src", "assets")


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    image = Image.open(SOURCE).convert("RGBA")
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    save_ico(os.path.join(OUT_DIR, "app.ico"), image, sizes)
    print("app.ico:", sizes)


if __name__ == "__main__":
    main()
