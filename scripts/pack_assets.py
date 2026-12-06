#!/usr/bin/env python3
"""Validate AssetForge output and stage freestanding runtime assets."""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
from pathlib import Path

from PIL import Image


DESTINATIONS = {
    "wallpaper-aero.rgba": "graphics/wallpaper.rgba",
    "icon-explorer.rgba": "graphics/icon-explorer.rgba",
    "icon-terminal.rgba": "graphics/icon-terminal.rgba",
    "icon-settings.rgba": "graphics/icon-settings.rgba",
    "icon-about.rgba": "graphics/icon-about.rgba",
    "icon-system-info.rgba": "graphics/icon-system-info.rgba",
    "cursor-default.rgba": "graphics/cursor-default.rgba",
    "ui-glass-taskbar.rgba": "graphics/ui-glass-taskbar.rgba",
    "ui-window-title.rgba": "graphics/ui-window-title.rgba",
    "ui-glass-panel.rgba": "graphics/ui-glass-panel.rgba",
    "font-8x16.psf": "fonts/font-8x16.psf",
    "font-12x24.psf": "fonts/font-12x24.psf",
    "font-16x32.psf": "fonts/font-16x32.psf",
}


def validate(source: Path) -> dict:
    manifest = json.loads((source / "manifest.json").read_text(encoding="utf-8"))
    indexed = {record["path"]: record for record in manifest["assets"]}
    for name, record in indexed.items():
        data = (source / name).read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        if digest != record["sha256"]:
            raise ValueError(f"SHA256 mismatch: {name}")
        if name.endswith(".png"):
            with Image.open(source / name) as image:
                image.verify()
                if image.size != (record["width"], record["height"]):
                    raise ValueError(f"PNG dimensions mismatch: {name}")
                image = Image.open(source / name).convert("RGBA")
                rgba = image.tobytes()
                expected = b"AFRG" + struct.pack("<II", image.width, image.height) + bytes((4, 0, 0, 0)) + rgba
                counterpart = source / f"{Path(name).stem}.rgba"
                if counterpart.read_bytes() != expected:
                    raise ValueError(f"RGBA texture mismatch: {counterpart.name}")
        if name.endswith(".psf"):
            if data[:4] != b"\x72\xb5\x4a\x86" or len(data) < 32:
                raise ValueError(f"Invalid PSF2 font: {name}")
            magic, version, header_size, flags, glyph_count, charsize, height, width = struct.unpack(
                "<8I", data[:32]
            )
            if magic != 0x864AB572 or version != 0 or header_size != 32 or flags != 1:
                raise ValueError(f"Unsupported PSF2 header: {name}")
            if len(data) < header_size + glyph_count * charsize or width != record["width"] or height != record["height"]:
                raise ValueError(f"Truncated PSF2 font: {name}")
    return manifest


def pack(source: Path, destination: Path) -> None:
    manifest = validate(source)
    for filename, relative in DESTINATIONS.items():
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes((source / filename).read_bytes())
    target = destination / "manifest.json"
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(manifest, sort_keys=True, indent=2) + "\n", encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--destination", required=True, type=Path)
    args = parser.parse_args()
    pack(args.source, args.destination)


if __name__ == "__main__":
    main()
