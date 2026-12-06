#!/usr/bin/env python3
"""Check 32 software-composed and blurred desktop frames under QEMU TCG."""
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ISO = ROOT / "build/desktopos.iso"

with tempfile.TemporaryDirectory() as temp:
    log = Path(temp) / "serial.log"
    proc = subprocess.Popen([
        "qemu-system-x86_64", "-accel", "tcg", "-cpu", "max,tsc-frequency=1000000000",
        "-M", "q35", "-m", "512M",
        "-cdrom", str(ISO), "-display", "none", "-serial", f"file:{log}",
        "-no-reboot", "-no-shutdown",
    ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline:
            data = log.read_bytes() if log.exists() else b""
            marker = next((line for line in data.splitlines() if b"GUI_PERF frames=32" in line), None)
            if marker:
                cycles = int(marker.rsplit(b"cycles=", 1)[1])
                if cycles >= 3_200_000_000:
                    raise RuntimeError(f"TCG composition+blur exceeded 100ms/frame: {cycles}/32 cycles")
                print(f"QEMU TCG composition+blur: 32 frames in {cycles / 1e6:.1f} ms (<100ms/frame)")
                break
            if proc.poll() is not None:
                raise RuntimeError("QEMU exited before GUI performance sample completed")
            time.sleep(0.1)
        else:
            tail = log.read_bytes()[-2048:] if log.exists() else b""
            raise RuntimeError(f"guest did not report 32 GUI performance frames; serial tail:\n{tail.decode(errors='replace')}")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
