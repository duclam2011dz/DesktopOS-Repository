#!/usr/bin/env python3
import subprocess
import tempfile
import time
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BOCHS = Path(os.environ.get("BOCHS", ROOT / ".tools/bochs-build/stable/bin/bochs"))
VERSION = (ROOT / "VERSION").read_text(encoding="ascii").strip()
MARKER = f"DesktopOS v{VERSION} initialized".encode("ascii")

if __name__ == "__main__":
    if not BOCHS.exists():
        raise SystemExit("Bochs debugger build is missing")
    with tempfile.TemporaryDirectory() as td:
        serial = Path(td) / "serial.log"
        config = Path(td) / "bochsrc"
        config.write_text("\n".join([
            "megs: 512",
            f'romimage: file={ROOT / ".tools/bochs-build/stable/share/bochs/BIOS-bochs-latest"}',
            f'vgaromimage: file={ROOT / ".tools/bochs-build/stable/share/bochs/VGABIOS-lgpl-latest.bin"}',
            "boot: cdrom",
            f'ata0-master: type=cdrom, path="{ROOT / "build/desktopos.iso"}", status=inserted',
            "display_library: nogui",
            f'com1: enabled=1, mode=file, dev="{serial}"',
            "clock: sync=none, time0=local",
            "cpu: model=corei7_sandy_bridge_2600k, count=1, ips=10000000",
            f'log: "{Path(td) / "bochs.log"}"',
            "panic: action=fatal", "error: action=report", "info: action=ignore", "debug: action=ignore",
            "" ,
        ]))
        rc = Path(td) / "commands"
        rc.write_text("c\n")
        proc = subprocess.Popen([str(BOCHS), "-q", "-f", str(config), "-debugger", "-rc", str(rc)],
                                cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        try:
            end = time.monotonic() + 20
            while time.monotonic() < end:
                if serial.exists() and MARKER in serial.read_bytes():
                    print("Bochs debugger/emulator boot smoke passed")
                    break
                if proc.poll() is not None:
                    output, _ = proc.communicate()
                    raise RuntimeError(f"Bochs exited before the kernel reached desktop init:\n{output}")
                time.sleep(.25)
            else:
                raise RuntimeError("Bochs did not reach desktop init within 20 seconds")
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
