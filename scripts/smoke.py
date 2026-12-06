#!/usr/bin/env python3
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ISO = ROOT / "build/desktopos.iso"

def boot(extra: list[str], marker: bytes) -> None:
    with tempfile.TemporaryDirectory() as td:
        log = Path(td) / "serial.log"
        cmd = ["qemu-system-x86_64", "-M", "q35", "-m", "512M", "-cdrom", str(ISO), "-display", "none", "-serial", f"file:{log}", "-no-reboot", "-no-shutdown", *extra]
        proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            import time
            end = time.monotonic() + 15
            while time.monotonic() < end:
                if log.exists() and marker in log.read_bytes():
                    return
                if proc.poll() is not None:
                    break
                time.sleep(.2)
            raise RuntimeError(f"QEMU did not reach {marker.decode(errors='replace')}")
        finally:
            proc.terminate()
            try: proc.wait(timeout=3)
            except subprocess.TimeoutExpired: proc.kill()

if __name__ == "__main__":
    boot([], b"DESKTOP_FIRST_FRAME_PRESENTED")
    print("QEMU BIOS boot smoke passed")
    firmware = Path("/usr/share/OVMF/OVMF_CODE.fd")
    if firmware.exists():
        boot(["-bios", str(firmware)], b"DESKTOP_FIRST_FRAME_PRESENTED")
        print("QEMU UEFI boot smoke passed")
    else:
        print("SKIP UEFI smoke: OVMF not installed")
