from __future__ import annotations

import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
sys.path.insert(0, str(ROOT / "third_party/AssetForge"))

from pack_assets import pack, validate
from prepare_tzdata import prepare
from assetforge.__main__ import generate


class ReleaseAssetTests(unittest.TestCase):
    def test_generated_assets_validate_and_stage_for_kernel(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source, destination = root / "source", root / "rootfs"
            generate(source, 0xD05)
            manifest = validate(source)
            self.assertEqual(0xD05, manifest["seed"])
            pack(source, destination)
            self.assertTrue((destination / "graphics/wallpaper.rgba").is_file())
            self.assertTrue((destination / "fonts/font-16x32.psf").is_file())
            self.assertEqual(manifest, json.loads((destination / "manifest.json").read_text()))

    def test_pinned_tzdata_has_version_and_tzif(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            destination = Path(temporary) / "zoneinfo"
            prepare(destination)
            self.assertEqual("2026f", (destination / "DESKTOPOS_TZDATA_VERSION").read_text().strip())
            self.assertEqual(b"TZif", (destination / "America/Los_Angeles").read_bytes()[:4])
            self.assertEqual(b"TZif", (destination / "Asia/Ho_Chi_Minh").read_bytes()[:4])


if __name__ == "__main__":
    unittest.main()
