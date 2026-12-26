#!/usr/bin/env python3
"""Boot a test ISO and verify the ring-3 syscall, VFS, and process lifecycle paths."""
import os
import socket
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD_DIR = ROOT / os.environ.get("DESKTOPOS_BUILD_DIR", "build/user-test")
ISO = BUILD_DIR / "desktopos.iso"


def wait_for(log: Path, marker: bytes, process: subprocess.Popen, timeout: float = 25) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        data = log.read_bytes() if log.exists() else b""
        if marker in data:
            return
        if process.poll() is not None:
            raise RuntimeError(f"QEMU exited before {marker!r}; serial log:\n{data[-4096:]!r}")
        time.sleep(0.1)
    data = log.read_bytes() if log.exists() else b""
    raise RuntimeError(f"timed out waiting for {marker!r}; serial log:\n{data[-4096:]!r}")


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="desktopos-user-smoke-") as temporary:
        log = Path(temporary) / "serial.log"
        monitor = Path(temporary) / "monitor.sock"
        process = subprocess.Popen(
            [
                "qemu-system-x86_64",
                "-M",
                "q35",
                "-m",
                "512M",
                "-cdrom",
                str(ISO),
                "-display",
                "none",
                "-serial",
                f"file:{log}",
                "-monitor",
                f"unix:{monitor},server=on,wait=off",
                "-no-reboot",
                "-no-shutdown",
            ],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        try:
            wait_for(log, b"USERSPACE_TEST_ELF_LOADED", process)
            wait_for(log, b"USERSPACE_RING3_SYSCALL_OK", process)
            wait_for(log, b"USERSPACE_VFS_READ_OK", process)
            wait_for(log, b"USERSPACE_GUI_FRAME_OK", process)
            deadline = time.monotonic() + 10
            connection = None
            while time.monotonic() < deadline and connection is None:
                try:
                    connection = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                    connection.connect(str(monitor))
                except OSError:
                    if connection:
                        connection.close()
                    connection = None
                    time.sleep(0.05)
            if connection is None:
                raise RuntimeError("QEMU HMP monitor did not become available")
            with connection:
                connection.settimeout(2)
                connection.recv(4096)
                connection.sendall(b"sendkey a\n")
                time.sleep(0.1)
            wait_for(log, b"USERSPACE_EVENT_READ_OK", process)
            wait_for(log, b"USERSPACE_VFS_DENIED_OK", process)
            wait_for(log, b"USER_PROCESS_REAPED", process)
            wait_for(log, b"USER_PROCESS_REUSE_OK", process, timeout=45)
            wait_for(log, b"USERSPACE_ABOUT_LIFECYCLE_OK", process, timeout=15)
            if log.read_bytes().count(b"USER_PROCESS_REAPED") < 26:
                raise RuntimeError("process test did not reap the VFS denial process and all 25 reuse runs")
            print("QEMU ring-3 ELF, GUI/input/VFS syscalls, permissions, cleanup, and 25-run slot reuse smoke passed")
        finally:
            process.terminate()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=3)


if __name__ == "__main__":
    main()
