#!/usr/bin/env python3
"""Exercise PS/2 keyboard and mouse IRQ delivery through QEMU's QMP input path."""
import json
import socket
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ISO = ROOT / "build/desktopos.iso"


def wait_for_log(log: Path, marker: bytes, proc: subprocess.Popen, timeout: float) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if log.exists() and marker in log.read_bytes():
            return
        if proc.poll() is not None:
            raise RuntimeError(f"QEMU exited before {marker.decode(errors='replace')}")
        time.sleep(0.1)
    raise RuntimeError(f"QEMU did not reach {marker.decode(errors='replace')}")


def qmp_command(stream, command: dict) -> None:
    stream.write((json.dumps(command) + "\n").encode())
    while True:
        line = stream.readline()
        if not line:
            raise RuntimeError("QEMU QMP connection closed")
        response = json.loads(line)
        if "return" in response:
            return
        if "error" in response:
            raise RuntimeError(f"QMP command failed: {response['error']}")


def exercise_input(cpu_args: list[str]) -> None:
    with tempfile.TemporaryDirectory() as directory:
        temp = Path(directory)
        log = temp / "serial.log"
        qmp = temp / "qmp.sock"
        command = [
            "qemu-system-x86_64", "-M", "q35", "-m", "512M", "-cdrom", str(ISO),
            "-display", "none", "-serial", f"file:{log}", "-monitor", "none",
            "-qmp", f"unix:{qmp},server=on,wait=off", "-no-reboot", "-no-shutdown",
            *cpu_args,
        ]
        proc = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            wait_for_log(log, b"Interactive desktop thread started", proc, 15)
            deadline = time.monotonic() + 5
            while not qmp.exists() and time.monotonic() < deadline:
                time.sleep(0.05)
            if not qmp.exists():
                raise RuntimeError("QEMU did not create its QMP socket")
            with socket.socket(socket.AF_UNIX) as connection:
                connection.settimeout(5)
                connection.connect(str(qmp))
                stream = connection.makefile("rwb", buffering=0)
                stream.readline()  # QMP greeting
                qmp_command(stream, {"execute": "qmp_capabilities"})
                qmp_command(stream, {"execute": "human-monitor-command", "arguments": {
                    "command-line": "sendkey a"}})
                qmp_command(stream, {"execute": "human-monitor-command", "arguments": {
                    "command-line": "mouse_move 80 40"}})
            wait_for_log(log, b"Keyboard IRQ bytes received", proc, 8)
            wait_for_log(log, b"Mouse IRQ bytes received", proc, 8)
            wait_for_log(log, b"GUI pointer moved", proc, 8)
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(timeout=3)


if __name__ == "__main__":
    exercise_input([])
    exercise_input(["-cpu", "qemu64,-apic"])
    print("QEMU APIC and PIC fallback PS/2 input smoke passed")
