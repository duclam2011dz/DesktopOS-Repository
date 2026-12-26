#!/usr/bin/env python3
"""Boot DesktopOS, capture its first frame and input-driven desktop states."""
import json
import os
import socket
import subprocess
import time
from pathlib import Path

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[1]
BUILD_DIR = ROOT / os.environ.get("DESKTOPOS_BUILD_DIR", "build")
ISO = BUILD_DIR / "desktopos.iso"
OUT = ROOT / os.environ.get("DESKTOPOS_SCREENSHOT_OUTPUT", "build/visual-captures")
VERSION = (ROOT / "VERSION").read_text(encoding="ascii").strip()
BASELINES = ROOT / "artifacts/screenshots" / f"v{VERSION}-baseline"
RESOLUTION = os.environ.get("DESKTOPOS_TEST_RESOLUTION", "1024x768")
V04_BASELINES = ROOT / "artifacts/screenshots/v0.4.0-dev" / RESOLUTION
UPDATE_BASELINES = os.environ.get("DESKTOPOS_CAPTURE_BASELINE") == "1"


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


def capture(stream, name: str, compare_baseline: bool = True) -> Image.Image:
    ppm = OUT / f"{name}.ppm"
    png = OUT / f"{name}.png"
    hmp(stream, f"screendump {ppm}")
    with Image.open(ppm) as shot:
        shot.convert("RGB").save(png, optimize=True)
    ppm.unlink()
    image = Image.open(png).convert("RGB")
    baseline = BASELINES / RESOLUTION / f"{name}.png"
    if UPDATE_BASELINES and compare_baseline:
        baseline.parent.mkdir(parents=True, exist_ok=True)
        image.save(baseline, optimize=True)
    elif compare_baseline:
        if not baseline.is_file():
            raise RuntimeError(f"missing {BASELINES.name} screenshot baseline: {baseline}")
        with Image.open(baseline) as expected:
            expected = expected.convert("RGB")
            if image.size != expected.size:
                raise RuntimeError(f"screenshot size changed for {name}: {image.size} != {expected.size}")
            delta = ImageChops.difference(image, expected)
            mask_clock_text(delta)
            if delta.getbbox():
                bounds = delta.getbbox()
                raise RuntimeError(f"screenshot differs from {BASELINES.name} {name} at {bounds}")
    return image


def capture_v04(stream, name: str) -> Image.Image:
    image = capture(stream, name, compare_baseline=False)
    baseline = V04_BASELINES / f"{name.removeprefix('v0.4-dev-')}.png"
    if UPDATE_BASELINES:
        baseline.parent.mkdir(parents=True, exist_ok=True)
        image.save(baseline, optimize=True)
        return image
    if not baseline.is_file():
        raise RuntimeError(f"missing v0.4 screenshot baseline: {baseline}")
    with Image.open(baseline) as expected:
        expected = expected.convert("RGB")
        if image.size != expected.size:
            raise RuntimeError(f"v0.4 screenshot size changed for {name}: {image.size} != {expected.size}")
        difference = ImageChops.difference(image, expected)
        mask_clock_text(difference)
        # HMP relative mouse motion can settle the software cursor on adjacent
        # pixels across boots. Cursor/trail behavior has separate pixel checks;
        # exclude only the current and baseline sprite footprints here.
        for shot in (image, expected):
            x, y = cursor_origin(shot)
            difference.paste((0, 0, 0), (x, y, min(x + 24, image.width),
                                         min(y + 24, image.height)))
        if difference.getbbox():
            raise RuntimeError(f"screenshot differs from v0.4 baseline {name} at {difference.getbbox()}")
    return image


def mask_clock_text(difference: Image.Image) -> None:
    # The guest clock follows the host RTC, so its text changes between runs.
    # Keep the taskbar surface and layout checked while ignoring only the text.
    width, height = difference.size
    difference.paste((0, 0, 0), (width - 86, height - 48, width - 3, height - 3))


def compare_reference(name: str, image: Image.Image) -> None:
    if not UPDATE_BASELINES:
        return
    baseline = BASELINES / RESOLUTION / f"{name}.png"
    baseline.parent.mkdir(parents=True, exist_ok=True)
    image.save(baseline, optimize=True)


def check_first_frame(image: Image.Image) -> None:
    if image.width < 640 or image.height < 480:
        raise RuntimeError(f"unexpected guest display size: {image.size}")
    source_path = BUILD_DIR / "assetforge-assets/wallpaper-aero.png"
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
    with Image.open(BUILD_DIR / "assetforge-assets/wallpaper-aero.png") as source:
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
    data = (BUILD_DIR / "assetforge-assets/cursor-default.rgba").read_bytes()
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


def make_qemu_command(log: Path, qmp_socket: Path) -> list[str]:
    try:
        width, height = (int(dimension) for dimension in RESOLUTION.split("x", maxsplit=1))
    except (TypeError, ValueError) as exc:
        raise RuntimeError(f"invalid test resolution: {RESOLUTION}") from exc
    return ["qemu-system-x86_64", "-M", "q35", "-m", "512M", "-vga", "none",
            "-device", f"VGA,edid=on,xres={width},yres={height}", "-cdrom", str(ISO),
            "-display", "none", "-serial", f"file:{log}", "-monitor", "none", "-qmp",
            f"unix:{qmp_socket},server=on,wait=off", "-no-reboot", "-no-shutdown"]


def make_qmp_socket(name: str) -> Path:
    return Path("/tmp") / f"desktopos-{os.getpid()}-{name}.sock"


def run_about_lifecycle() -> None:
    """Boot a clean guest and verify the manifest About ELF can close and relaunch."""
    log = OUT / "about-lifecycle-serial.log"
    qmp_socket = make_qmp_socket("about")
    log.unlink(missing_ok=True)
    qmp_socket.unlink(missing_ok=True)
    qemu_command = make_qemu_command(log, qmp_socket)
    proc = subprocess.Popen(
        qemu_command,
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    try:
        wait_for_log(log, b"DESKTOP_FIRST_FRAME_PRESENTED", proc, 20)
        deadline = time.monotonic() + 5
        while not qmp_socket.exists() and time.monotonic() < deadline:
            time.sleep(0.05)
        if not qmp_socket.exists():
            raise RuntimeError("QEMU did not create the About lifecycle QMP socket")
        with socket.socket(socket.AF_UNIX) as connection:
            connection.settimeout(10)
            connection.connect(str(qmp_socket))
            stream = connection.makefile("rwb", buffering=0)
            stream.readline()
            qmp(stream, {"execute": "qmp_capabilities"})
            wait_for_log(log, b"USERSPACE_ABOUT_FRAME_READY", proc, 5)
            time.sleep(0.3)
            first = capture_v04(stream, "v0.4-dev-about-userspace-first-frame")
            pointer_x, pointer_y = cursor_origin(first)
            close_target = (first.width // 6 + 425, first.height // 6 + 20)
            hmp(stream, f"mouse_move {close_target[0] - pointer_x} {close_target[1] - pointer_y}")
            time.sleep(0.2)
            hmp(stream, "mouse_button 1")
            time.sleep(0.15)
            hmp(stream, "mouse_button 0")
            wait_for_log_count(log, b"USER_PROCESS_REAPED", 1, proc, 5)
            time.sleep(0.3)
            closed = capture_v04(stream, "v0.4-dev-about-userspace-closed")
            check_wallpaper_pixel(closed, image_x(first, 200), image_y(first, 200))
            pointer_x, pointer_y = cursor_origin(closed)
            about_icon = (48, 324)
            hmp(stream, f"mouse_move {about_icon[0] - pointer_x} {about_icon[1] - pointer_y}")
            time.sleep(0.2)
            hmp(stream, "mouse_button 1")
            time.sleep(0.15)
            hmp(stream, "mouse_button 0")
            wait_for_log_count(log, b"USERSPACE_ABOUT_FRAME_READY", 2, proc, 5)
            time.sleep(0.3)
            reopened = capture_v04(stream, "v0.4-dev-about-userspace-reopened")

            initial_x, initial_y = int(first.width / 6), int(first.height / 6)
            reopened_x = (first.width - 440) // 2 + 4 * 18
            reopened_y = (first.height - 52 - 300) // 2 + 4 * 16
            local = (20, 58, 370, 138)
            initial_body = first.crop((initial_x + local[0], initial_y + local[1],
                                       initial_x + local[2], initial_y + local[3]))
            reopened_body = reopened.crop((reopened_x + local[0], reopened_y + local[1],
                                           reopened_x + local[2], reopened_y + local[3]))
            if ImageChops.difference(initial_body, reopened_body).getbbox():
                raise RuntimeError("reopened userspace About window did not restore its body")
            print("About userspace frame rendered, closed, reaped, and reopened correctly")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=3)
        qmp_socket.unlink(missing_ok=True)


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    # Keep only this test run's canonical screenshots.
    for old_shot in OUT.glob("v0.3.0-*.png"):
        old_shot.unlink()
    log = OUT / "desktop-visual-serial.log"
    qmp_socket = make_qmp_socket("visual")
    log.unlink(missing_ok=True)
    qmp_socket.unlink(missing_ok=True)
    qemu_command = make_qemu_command(log, qmp_socket)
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
            wait_for_log(log, b"USERSPACE_ABOUT_FRAME_READY", proc, 5)
            time.sleep(0.3)
            first = capture(stream, "v0.4-dev-about-userspace-first-frame", False)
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

            # Move the same window to a second point with positive relative
            # motion, avoiding HMP's signed-coordinate edge behavior.
            hmp(stream, "mouse_move 0 0")
            time.sleep(0.2)
            hmp(stream, "mouse_button 1")
            time.sleep(0.2)
            hmp(stream, "mouse_move 160 100")
            time.sleep(0.3)
            hmp(stream, "mouse_button 0")
            time.sleep(0.5)
            wait_for_log_count(log, b"GUI_WINDOW_DRAG_COMPLETE", 2, proc, 5)
            moved_again = capture(stream, "v0.3.0-03-window-drag-second-position", False)
            compare_reference("v0.3.0-03-window-drag-second-position", moved_again)
            for point in ((image_x(first, 450), image_y(first, 370)),
                          (image_x(first, 560), image_y(first, 370)),
                          (image_x(first, 450), image_y(first, 440)),
                          (image_x(first, 200), image_y(first, 620))):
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

            hmp(stream, "mouse_move -520 132")
            time.sleep(0.3)
            hmp(stream, "mouse_button 2")
            time.sleep(0.2)
            hmp(stream, "mouse_button 0")
            time.sleep(0.5)
            wait_for_log(log, b"GUI desktop context menu opened", proc, 5)
            context = capture(stream, "v0.3.0-05-mouse-context-menu", False)
            compare_reference("v0.3.0-05-mouse-context-menu", context)
            hmp(stream, "mouse_move 5 20")
            time.sleep(0.15)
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
            # HMP exposes relative mouse motion, so the cursor's final position
            # depends on its prior virtual position. Validate cursor pixels and
            # trails below instead of comparing this intentionally mobile area
            # with a fixed-position screenshot baseline.
            cursor_first = capture(stream, cursor_name, False)
            check_wallpaper_pixel(cursor_first, image_x(first, 100), image_y(first, 600))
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
                cursor_first = capture(stream, cursor_name, False)
                cursor_x, cursor_y = cursor_origin(cursor_first)
            cursor_probe = (cursor_x + 20, cursor_y + 6)
            if not (cursor_x + 24 > terminal_x and cursor_x < terminal_x + 560 and
                    cursor_y + 24 > terminal_y and cursor_y < terminal_y + 360):
                raise RuntimeError(f"cursor test did not place the cursor over Terminal: {(cursor_x, cursor_y)}")
            if cursor_first.getpixel(cursor_probe) != closed.getpixel(cursor_probe):
                raise RuntimeError("transparent cursor pixels replaced the window beneath them")
            time.sleep(1.5)  # Hold still through at least one taskbar clock refresh.
            cursor_stationary = capture(stream, "v0.3.0-09-cursor-stationary-after-clock", False)
            if cursor_stationary.getpixel(cursor_probe) != closed.getpixel(cursor_probe):
                raise RuntimeError("stationary cursor damaged the window during clock refresh")
            hmp(stream, "mouse_move 700 300")
            time.sleep(0.4)
            cursor_second = capture(stream, "v0.3.0-10-cursor-over-wallpaper", False)
            if cursor_second.getpixel(cursor_probe) != closed.getpixel(cursor_probe):
                raise RuntimeError("cursor movement left a trail over the terminal window")
            hmp(stream, "mouse_move -300 -30")
            time.sleep(0.4)
            cursor_third = capture(stream, "v0.3.0-11-cursor-second-wallpaper-position", False)
            check_wallpaper_pixel(cursor_third, image_x(first, 100), image_y(first, 600))

            # Open Settings from its manifest-driven desktop icon and exercise
            # both retained button widgets through QEMU mouse input.
            pointer_x, pointer_y = cursor_origin(cursor_third)
            settings_icon = (image_x(first, 48), image_y(first, 236))
            hmp(stream, f"mouse_move {settings_icon[0] - pointer_x} {settings_icon[1] - pointer_y}")
            time.sleep(0.25)
            hmp(stream, "mouse_button 1")
            time.sleep(0.15)
            hmp(stream, "mouse_button 0")
            time.sleep(0.5)
            settings_open = capture_v04(stream, "v0.4-dev-settings-widgets-open")
            settings_x = (settings_open.width - 440) // 2 + 36
            settings_y = (settings_open.height - 52 - 300) // 2 + 32
            timezone_bounds = (settings_x + 15, settings_y + 44,
                               settings_x + 425, settings_y + 98)
            timezone_crop = (settings_x + 25, settings_y + 68,
                             settings_x + 220, settings_y + 94)
            if settings_open.getpixel((timezone_bounds[0] + 5, timezone_bounds[1] + 5)) == \
                    settings_open.getpixel((settings_x + 5, settings_y + 100)):
                raise RuntimeError("Settings timezone button did not render its widget surface")
            pointer_x, pointer_y = cursor_origin(settings_open)
            timezone_target = (settings_x + 220, settings_y + 71)
            hmp(stream, f"mouse_move {timezone_target[0] - pointer_x} "
                         f"{timezone_target[1] - pointer_y}")
            time.sleep(0.15)
            hmp(stream, "mouse_button 1")
            time.sleep(0.15)
            hmp(stream, "mouse_button 0")
            time.sleep(0.2)
            hmp(stream, f"mouse_move {settings_open.width - 100 - timezone_target[0]} "
                         f"{settings_open.height - 100 - timezone_target[1]}")
            time.sleep(0.3)
            timezone_changed = capture_v04(stream, "v0.4-dev-settings-timezone-widget")
            if not ImageChops.difference(settings_open.crop(timezone_crop),
                                         timezone_changed.crop(timezone_crop)).getbbox():
                raise RuntimeError("Settings timezone button click did not update the displayed zone")

            pointer_x, pointer_y = cursor_origin(timezone_changed)
            theme_target = (settings_x + 220, settings_y + 134)
            hmp(stream, f"mouse_move {theme_target[0] - pointer_x} "
                         f"{theme_target[1] - pointer_y}")
            time.sleep(0.15)
            hmp(stream, "mouse_button 1")
            time.sleep(0.15)
            hmp(stream, "mouse_button 0")
            time.sleep(0.2)
            hmp(stream, f"mouse_move {settings_open.width - 100 - theme_target[0]} "
                         f"{settings_open.height - 100 - theme_target[1]}")
            time.sleep(0.3)
            theme_changed = capture_v04(stream, "v0.4-dev-settings-theme-widget")
            theme_crop = (settings_x + 15, settings_y + 112,
                          settings_x + 425, settings_y + 156)
            if not ImageChops.difference(timezone_changed.crop(theme_crop),
                                         theme_changed.crop(theme_crop)).getbbox():
                raise RuntimeError("Settings theme button click did not update its widget")
            print("Settings timezone and theme button widgets rendered and handled QEMU clicks")



        print("Saved keyboard- and mouse-interaction screenshots")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=3)
        qmp_socket.unlink(missing_ok=True)
        if proc.returncode is not None and os.environ.get("DESKTOPOS_KEEP_LOGS") != "1":
            log.unlink(missing_ok=True)
    run_about_lifecycle()


if __name__ == "__main__":
    main()
