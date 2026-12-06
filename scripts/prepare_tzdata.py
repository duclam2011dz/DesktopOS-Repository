#!/usr/bin/env python3
"""Verify and unpack the pinned IANA zoneinfo snapshot for initramfs."""
from __future__ import annotations

import hashlib
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TZROOT = ROOT / "third_party/tzdata"


def prepare(destination: Path) -> None:
    version = (TZROOT / "VERSION").read_text(encoding="ascii").strip()
    text_version = (TZROOT / "tzdata.zi").read_text(encoding="ascii").splitlines()[0]
    if text_version != f"# version {version}":
        raise ValueError("tzdata source version and VERSION file differ")
    expected, _filename = (TZROOT / "SHA256SUMS").read_text(encoding="ascii").split()
    archive = TZROOT / f"zoneinfo-{version}.tar.gz"
    actual = hashlib.sha256(archive.read_bytes()).hexdigest()
    if actual != expected:
        raise ValueError("pinned tzdata archive SHA256 mismatch")
    if destination.exists():
        import shutil
        shutil.rmtree(destination)
    destination.mkdir(parents=True)
    with tarfile.open(archive, "r:gz") as tar:
        for member in tar.getmembers():
            path = Path(member.name)
            if path.is_absolute() or ".." in path.parts or member.issym() or member.islnk():
                raise ValueError(f"unsafe path in tzdata archive: {member.name}")
        tar.extractall(destination, filter="data")
    if not (destination / "America/Los_Angeles").is_file():
        raise ValueError("tzdata archive is missing a required IANA zone")
    (destination / "DESKTOPOS_TZDATA_VERSION").write_text(version + "\n", encoding="ascii")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("destination", type=Path)
    prepare(parser.parse_args().destination)
