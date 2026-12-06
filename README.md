# DesktopOS

DesktopOS `v0.3.0` is available from the [public GitHub release](https://github.com/duclam2011dz/DesktopOS-Repository/releases/tag/v0.3.0), including the bootable ISO and SHA-256 checksum file.

DesktopOS is an experimental x86_64 operating system booted by Limine. Version `0.3.0` adds a deterministic artwork pipeline, software surfaces and blur, a multi-window Aero-inspired shell, kernel-native apps, Set 2 keyboard decoding, and UTC/IANA timezone support. It remains a single-core, read-only system intended for QEMU and Bochs experimentation.

## Prerequisites

Use an x86_64 cross compiler (`x86_64-elf-gcc` and `x86_64-elf-g++`), GNU Make, NASM, CMake, Ninja, clang-format-14, clang-tidy, cppcheck, QEMU system x86, xorriso, cpio, and Python 3. CI builds a checksum-pinned GCC 12.2.0/Binutils 2.40 bare-metal toolchain with `scripts/setup-cross.sh`. The Limine 12.11.3 files belong under `.tools/limine/install`; OVMF enables the UEFI smoke test. Bochs 3.1 with its internal debugger is built by `scripts/setup-bochs.sh` for the weekly/debugger check.

Create the project Python environment and initialize the pinned asset generator:

```sh
git submodule update --init --recursive
python3 -m venv .venv
.venv/bin/pip install -r third_party/AssetForge/requirements.txt
```

AssetForge is pinned as a Git submodule at a specific commit. Generated images and fonts are reproducible from its seed and manifest. IANA tzdata `2026f` is vendored under `third_party/tzdata` with its source notice and checksum.

## Build and run

```sh
make
make run
```

Use `make run-uefi` to boot through OVMF. The target supports paired 2 MiB and 4 MiB code/variable-store images and copies the writable variable store before boot. The default ISO includes generated wallpaper/icons, PSF2 fonts, and the pinned timezone data in the read-only initramfs.

## Desktop

The shell has an Aero Glass-inspired blue orb wallpaper, translucent taskbar, Start menu, desktop app icons, and a movable/resizable/focusable window stack (up to 16 windows). Boot presents a complete first frame; moving windows restores their full wallpaper and shadow footprints. Built-in kernel apps are File Explorer, Terminal, Settings, About DesktopOS, and System Information. The Explorer shows initramfs assets. Terminal supports `help`, `ls`, `cat <path>`, `about`, `mem`, and `uptime`. Settings cycles UTC, America/New_York, Europe/London, Asia/Ho_Chi_Minh, and Asia/Tokyo for the current boot; the bundled IANA database applies DST rules, and a working Aero/Classic theme toggle is available. Ctrl+Alt+T opens Terminal. Keyboard layout is US ASCII using native Set 2 scancodes.

QEMU visual-validation captures are checked into [artifacts/screenshots](artifacts/screenshots): [first desktop frame](artifacts/screenshots/v0.3.0-01-first-desktop-frame.png), [first window drag](artifacts/screenshots/v0.3.0-02-window-drag-and-wallpaper-restore.png), [second window position](artifacts/screenshots/v0.3.0-03-window-drag-second-position.png), [terminal keyboard input](artifacts/screenshots/v0.3.0-04-terminal-keyboard-input.png), [desktop context menu](artifacts/screenshots/v0.3.0-05-mouse-context-menu.png), [Start menu open](artifacts/screenshots/v0.3.0-06-start-menu.png) and closed ([clean repaint](artifacts/screenshots/v0.3.0-07-start-menu-closed.png)), plus [cursor over a window](artifacts/screenshots/v0.3.0-08-cursor-first-position.png), [held through a clock refresh](artifacts/screenshots/v0.3.0-09-cursor-stationary-after-clock.png), and [two cursor positions over wallpaper](artifacts/screenshots/v0.3.0-10-cursor-over-wallpaper.png) and [here](artifacts/screenshots/v0.3.0-11-cursor-second-wallpaper-position.png).

## Build and verification targets

- `make`: build the kernel and hybrid BIOS/UEFI ISO.
- `make release-iso`: create `build/DesktopOS-v0.3.0.iso` and `build/SHA256SUMS`.
- `make run` / `make run-uefi`: boot in QEMU.
- `make test`: run ASan/UBSan host unit tests and Python/AssetForge tests.
- `make check`: formatting, static analysis, host tests, asset validation, ISO build, QEMU BIOS/UEFI boot, APIC/PIC PS/2 text input, first-frame/wallpaper pixel checks, window dragging and dirty-region screenshot checks, and the QEMU TCG 1024x768 composition/blur performance gate. It also runs Bochs unless `SKIP_BOCHS=1` is set.
- `make bochs`: start the debugger-enabled emulator.
- `scripts/setup-bochs.sh`: build the pinned Bochs debugger locally.
- `scripts/setup-cross.sh`: build the checksum-verified x86_64-elf cross compiler used by CI.

Release source, checks, emulator notes, and known verification limits are recorded in `REPORT.md`. The release workflow publishes the ISO and SHA256 file only after tag CI passes. DesktopOS is MIT licensed; third-party components retain their own license and attribution.
