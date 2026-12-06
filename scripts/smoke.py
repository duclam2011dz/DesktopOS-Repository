#!/usr/bin/env python3
import os
import shutil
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


def boot_uefi(code: Path, variables: Path) -> None:
    with tempfile.TemporaryDirectory() as td:
        writable_variables = Path(td) / "OVMF_VARS.fd"
        shutil.copyfile(variables, writable_variables)
        boot([
            "-drive", f"if=pflash,format=raw,unit=0,readonly=on,file={code}",
            "-drive", f"if=pflash,format=raw,unit=1,file={writable_variables}",
        ], b"DESKTOP_FIRST_FRAME_PRESENTED")

if __name__ == "__main__":
    boot([], b"DESKTOP_FIRST_FRAME_PRESENTED")
    print("QEMU BIOS boot smoke passed")
    firmware_candidates = (
        (Path("/usr/share/OVMF/OVMF_CODE.fd"), Path("/usr/share/OVMF/OVMF_VARS.fd")),
        (Path("/usr/share/OVMF/OVMF_CODE_4M.fd"), Path("/usr/share/OVMF/OVMF_VARS_4M.fd")),
        (Path("/usr/share/ovmf/OVMF_CODE.fd"), Path("/usr/share/ovmf/OVMF_VARS.fd")),
        (Path("/usr/share/edk2/ovmf/OVMF_CODE.fd"), Path("/usr/share/edk2/ovmf/OVMF_VARS.fd")),
        (Path("/usr/share/edk2/ovmf/OVMF_CODE_4M.fd"), Path("/usr/share/edk2/ovmf/OVMF_VARS_4M.fd")),
    )
    firmware = next(
        ((code, variables) for code, variables in firmware_candidates
         if code.is_file() and variables.is_file()),
        None,
    )
    if firmware:
        boot_uefi(*firmware)
        print(f"QEMU UEFI boot smoke passed ({firmware[0]})")
    elif os.environ.get("CI", "").lower() == "true":
        raise SystemExit("OVMF is required in CI but no OVMF_CODE firmware file was found")
    else:
        print("SKIP UEFI smoke: OVMF not installed")
