#!/usr/bin/env python3
"""Boot DesktopOS, capture its first frame and input-driven desktop states."""
import json
import os
import socket
import subprocess
import time
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ISO = ROOT / "build/desktopos.iso"
OUT = ROOT / "artifacts/screenshots"


def wait_for_log(log: Path, marker: bytes, proc: subprocess.Popen, timeout: float) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if log.exists() and marker in log.read_bytes():
            return
        if proc.poll() is not None:
            break
        time.sleep(0.1)
    tail = log.read_bytes()[-4096:] if log.exists() else b""
    raise RuntimeError(
        f"QEMU did not reach {marker.decode(errors='replace')}; serial tail:\n"
        f"{tail.decode(errors='replace')}"
    )


def wait_for_log_count(log: Path, marker: bytes, count: int, proc: subprocess.Popen,
                       timeout: float) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if log.exists() and log.read_bytes().count(marker) >= count:
            return
        if proc.poll() is not None:
            break
        time.sleep(0.1)
    raise RuntimeError(f"QEMU did not log {count} occurrences of {marker.decode(errors='replace')}")


def qmp(stream, command: dict) -> dict:
    stream.write((json.dumps(command) + "\n").encode())
    while True:
        line = stream.readline()
        if not line:
            raise RuntimeError("QEMU QMP connection closed")
        response = json.loads(line)
        if "return" in response:
            return response["return"]
        if "error" in response:
            raise RuntimeError(f"QMP command failed: {response['error']}")


def hmp(stream, command: str) -> None:
    qmp(stream, {"execute": "human-monitor-command", "arguments": {"command-line": command}})


def capture(stream, name: str) -> Image.Image:
    ppm = OUT / f"{name}.ppm"
    png = OUT / f"{name}.png"
    hmp(stream, f"screendump {ppm}")
    with Image.open(ppm) as shot:
        shot.convert("RGB").save(png, optimize=True)
    ppm.unlink()
    return Image.open(png).convert("RGB")


def check_first_frame(image: Image.Image) -> None:
    if image.width < 640 or image.height < 480:
        raise RuntimeError(f"unexpected guest display size: {image.size}")
    source_path = ROOT / "build/assetforge-assets/wallpaper-aero.png"
    with Image.open(source_path) as source:
        source = source.convert("RGB")
    # These left-edge pixels are outside desktop icons, windows, and the panel.
    for x, y in ((0, 0), (0, image.height // 3), (0, image.height // 2)):
        expected_rgb = source.getpixel((x * source.width // image.width,
                                        y * source.height // image.height))
        actual_rgb = image.getpixel((x, y))
        if max(abs(actual_rgb[i] - expected_rgb[i]) for i in range(3)) > 12:
            raise RuntimeError(
                f"first-frame wallpaper mismatch at {(x, y)}: {actual_rgb} != {expected_rgb}"
            )
    taskbar = image.crop((0, image.height - 52, image.width, image.height))
    if len(taskbar.getcolors(maxcolors=1_000_000) or []) < 40:
        raise RuntimeError("first-frame taskbar appears blank or was only partially presented")


def check_wallpaper_pixel(image: Image.Image, x: int, y: int) -> None:
    with Image.open(ROOT / "build/assetforge-assets/wallpaper-aero.png") as source:
        source = source.convert("RGB")
        expected = source.getpixel((x * source.width // image.width,
                                    y * source.height // image.height))
    actual = image.getpixel((x, y))
    if max(abs(actual[i] - expected[i]) for i in range(3)) > 12:
        raise RuntimeError(f"wallpaper was not restored after window movement at {(x, y)}")


def image_x(reference: Image.Image, x: int) -> int:
    return x * reference.width // 1024


def image_y(reference: Image.Image, y: int) -> int:
    return y * reference.height // 768


def cursor_origin(image: Image.Image) -> tuple[int, int]:
    data = (ROOT / "build/assetforge-assets/cursor-default.rgba").read_bytes()
    width = int.from_bytes(data[4:8], "little")
    height = int.from_bytes(data[8:12], "little")
    source = Image.frombytes("RGBA", (width, height), data[16:])
    sprite = Image.new("RGBA", (24, 24))
    for y in range(24):
        for x in range(24):
            sprite.putpixel((x, y), source.getpixel((x * width // 24, y * height // 24)))
    samples = []
    for x, y in ((2, 2), (4, 4), (6, 8), (2, 12), (10, 12), (12, 14), (6, 16), (4, 18),
                 (10, 20), (8, 22)):
        rgba = sprite.getpixel((x, y))
        if rgba[3] == 255:
            samples.append((x, y, rgba[:3]))
    pixels = image.load()
    for origin_y in range(image.height - 23):
        for origin_x in range(image.width - 23):
            if pixels[origin_x + samples[0][0], origin_y + samples[0][1]] != samples[0][2]:
                continue
            if all(pixels[origin_x + dx, origin_y + dy] == color
                   for dx, dy, color in samples[1:]):
                return origin_x, origin_y
    raise RuntimeError("software cursor sprite was not found in QEMU screenshot")


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    # Keep only this test run's canonical screenshots.
    for old_shot in OUT.glob("v0.3.0-*.png"):
        old_shot.unlink()
    log = OUT / "desktop-visual-serial.log"
    qmp_socket = OUT / "desktop-visual-qmp.sock"
    log.unlink(missing_ok=True)
    qmp_socket.unlink(missing_ok=True)
    qemu_command = ["qemu-system-x86_64", "-M", "q35", "-m", "512M"]
    if os.environ.get("DESKTOPOS_TEST_RESOLUTION") == "1280x800":
        qemu_command.extend(["-vga", "none", "-device", "VGA,edid=on,xres=1280,yres=800"])
    qemu_command.extend(["-cdrom", str(ISO),
         "-display", "none", "-serial", f"file:{log}", "-monitor", "none",
         "-qmp", f"unix:{qmp_socket},server=on,wait=off", "-no-reboot", "-no-shutdown"])
    proc = subprocess.Popen(
        qemu_command,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    try:
        wait_for_log(log, b"DESKTOP_FIRST_FRAME_PRESENTED", proc, 20)
        deadline = time.monotonic() + 5
        while not qmp_socket.exists() and time.monotonic() < deadline:
            time.sleep(0.05)
        if not qmp_socket.exists():
            raise RuntimeError("QEMU did not create its QMP socket")
        with socket.socket(socket.AF_UNIX) as connection:
            connection.settimeout(10)
            connection.connect(str(qmp_socket))
            stream = connection.makefile("rwb", buffering=0)
            stream.readline()
            qmp(stream, {"execute": "qmp_capabilities"})
            first = capture(stream, "v0.3.0-01-first-desktop-frame")
            check_first_frame(first)
            print(f"Saved first-frame screenshot ({first.width}x{first.height}); wallpaper and taskbar verified")

            # Welcome starts at one-sixth of the display. Drag its title bar to
            # the opposite side, then check that the old window footprint shows
            # the exact wallpaper pixel again and that the panel remains painted.
            hmp(stream, "mouse_move -262 -236")
            time.sleep(0.25)
            hmp(stream, "mouse_button 1")
            time.sleep(0.2)
            hmp(stream, "mouse_move 260 220")
            time.sleep(0.3)
            hmp(stream, "mouse_button 0")
            time.sleep(0.5)
            wait_for_log(log, b"GUI_WINDOW_DRAG_COMPLETE", proc, 5)
            moved = capture(stream, "v0.3.0-02-window-drag-and-wallpaper-restore")
            for point in ((image_x(first, 165), image_y(first, 124)),
                          (image_x(first, 200), image_y(first, 124)),
                          (image_x(first, 162), image_y(first, 200)),
                          (image_x(first, 200), image_y(first, 200)),
                          (image_x(first, 610), image_y(first, 124)),
                          (image_x(first, 200), image_y(first, 438))):
                check_wallpaper_pixel(moved, *point)
            if len(moved.crop((0, moved.height - 52, moved.width, moved.height))
                   .getcolors(maxcolors=1_000_000) or []) < 40:
                raise RuntimeError("taskbar repaint failed after dragging a window")
            print("Window drag restored the old wallpaper area and kept the taskbar rendered")

            # Move the same window back to the upper-left side and verify the
            # lower-right footprint from the first drag is clean as well.
            hmp(stream, "mouse_move -10 -3")
            time.sleep(0.2)
            hmp(stream, "mouse_button 1")
            time.sleep(0.2)
            hmp(stream, "mouse_move -200 -220")
            time.sleep(0.3)
            hmp(stream, "mouse_button 0")
            time.sleep(0.5)
            wait_for_log_count(log, b"GUI_WINDOW_DRAG_COMPLETE", 2, proc, 5)
            moved_again = capture(stream, "v0.3.0-03-window-drag-second-position")
            for point in ((image_x(first, 880), image_y(first, 350)),
                          (image_x(first, 880), image_y(first, 640)),
                          (image_x(first, 800), image_y(first, 660)),
                          (image_x(first, 675), image_y(first, 660))):
                check_wallpaper_pixel(moved_again, *point)

            hmp(stream, "sendkey ctrl-alt-t")
            time.sleep(0.8)
            for key in ("h", "e", "l", "p", "ret"):
                hmp(stream, f"sendkey {key}")
                time.sleep(0.12)
            time.sleep(0.5)
            wait_for_log(log, b"Terminal command: help", proc, 5)
            terminal = capture(stream, "v0.3.0-04-terminal-keyboard-input")
            # Verify the command result is visibly rendered in the terminal
            # viewport, rather than relying on the serial event alone.
            terminal_x = (terminal.width - 560) // 2 + 18
            terminal_y = (terminal.height - 52 - 360) // 2 + 16
            if terminal.getpixel((terminal_x + 20, terminal_y + 110)) != (16, 25, 35):
                raise RuntimeError("terminal screenshot does not show the terminal content area")
            if terminal.getpixel((terminal_x + 19, terminal_y + 63)) != (184, 242, 194):
                raise RuntimeError("terminal help output is missing from the captured frame")

            for _ in range(3):
                hmp(stream, "mouse_move 200 160")
                time.sleep(0.15)
            time.sleep(0.3)
            hmp(stream, "mouse_button 2")
            time.sleep(0.2)
            hmp(stream, "mouse_button 0")
            time.sleep(0.5)
            wait_for_log(log, b"GUI desktop context menu opened", proc, 5)
            capture(stream, "v0.3.0-05-mouse-context-menu")
            hmp(stream, "mouse_button 1")
            time.sleep(0.2)
            hmp(stream, "mouse_button 0")
            time.sleep(0.5)
            wait_for_log(log, b"GUI_START_MENU_OPENED", proc, 5)
            capture(stream, "v0.3.0-06-start-menu")
            hmp(stream, "sendkey esc")
            time.sleep(0.5)
            closed = capture(stream, "v0.3.0-07-start-menu-closed")
            for point in ((image_x(first, 365), image_y(first, 600)),
                          (image_x(first, 375), image_y(first, 600)),
                          (image_x(first, 370), image_y(first, 700))):
                check_wallpaper_pixel(closed, *point)

            # Walk the software cursor over empty wallpaper and confirm its old
            # footprints are restored after each move, including pixels outside
            # the cursor sprite where a square/trail artifact would be visible.
            hmp(stream, "mouse_move -700 -300")
            time.sleep(0.4)
            cursor_name = "v0.3.0-08-cursor-first-position"
            cursor_first = capture(stream, cursor_name)
            check_wallpaper_pixel(cursor_first, image_x(first, 905), image_y(first, 630))
            cursor_x, cursor_y = cursor_origin(cursor_first)
            for _ in range(3):
                if (cursor_x + 24 > terminal_x and cursor_x < terminal_x + 560 and
                        cursor_y + 24 > terminal_y and cursor_y < terminal_y + 360):
                    break
                target_x = terminal_x + 280
                target_y = terminal_y + 180
                hmp(stream, f"mouse_move {(target_x - cursor_x) * 3 // 4} "
                             f"{(target_y - cursor_y) * 3 // 4}")
                time.sleep(0.35)
                cursor_first = capture(stream, cursor_name)
                cursor_x, cursor_y = cursor_origin(cursor_first)
            cursor_probe = (cursor_x + 20, cursor_y + 6)
            if not (cursor_x + 24 > terminal_x and cursor_x < terminal_x + 560 and
                    cursor_y + 24 > terminal_y and cursor_y < terminal_y + 360):
                raise RuntimeError(f"cursor test did not place the cursor over Terminal: {(cursor_x, cursor_y)}")
            if cursor_first.getpixel(cursor_probe) != closed.getpixel(cursor_probe):
                raise RuntimeError("transparent cursor pixels replaced the window beneath them")
            time.sleep(1.5)  # Hold still through at least one taskbar clock refresh.
            cursor_stationary = capture(stream, "v0.3.0-09-cursor-stationary-after-clock")
            if cursor_stationary.getpixel(cursor_probe) != closed.getpixel(cursor_probe):
                raise RuntimeError("stationary cursor damaged the window during clock refresh")
            hmp(stream, "mouse_move 700 300")
            time.sleep(0.4)
            cursor_second = capture(stream, "v0.3.0-10-cursor-over-wallpaper")
            if cursor_second.getpixel(cursor_probe) != closed.getpixel(cursor_probe):
                raise RuntimeError("cursor movement left a trail over the terminal window")
            hmp(stream, "mouse_move -300 -30")
            time.sleep(0.4)
            cursor_third = capture(stream, "v0.3.0-11-cursor-second-wallpaper-position")
            check_wallpaper_pixel(cursor_third, image_x(first, 905), image_y(first, 630))
        print("Saved keyboard- and mouse-interaction screenshots")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=3)
        qmp_socket.unlink(missing_ok=True)
        if proc.returncode is not None:
            log.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
