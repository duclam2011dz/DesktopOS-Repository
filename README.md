# DesktopOS

DesktopOS `v0.3.0` is available from the [public GitHub release](https://github.com/duclam2011dz/DesktopOS-Repository/releases/tag/v0.3.0), including the bootable ISO and SHA-256 checksum file.

The working tree is in `v0.4.0` development. It includes a validated app manifest, VMM process address spaces, a bounded ELF64 loader, ring-3 execution/syscalls, a shared kernel/user ABI including capability-checked VFS reads, bounded GUI display-list submission, and nonblocking keyboard/mouse event polling for the focused app. The manifest's About app is built as a user ELF, launched from initramfs at desktop startup, rendered through the GUI ABI, and can close/reopen through desktop input. Explorer, Terminal, Settings, and System Information retain kernel-rendered implementations. `gui/` contains reusable widgets and extracted window, taskbar, input, context-menu, and scene modules. The About lifecycle and full local `make check` pass at 1024x768 and 1280x800; exact-source GitHub Actions remains required before release. `VERSION` stays `0.3.0` until all v0.4 gates pass. `make user-smoke` checks ring-3 VFS/GUI/input syscalls and process launch/reaping/slot reuse.

DesktopOS is an experimental x86_64 operating system booted by Limine. Version `0.3.0` adds a deterministic artwork pipeline, software surfaces and blur, a multi-window Aero-inspired shell, kernel-native apps, Set 2 keyboard decoding, and UTC/IANA timezone support. It remains a single-core, read-only system intended for QEMU and Bochs experimentation.

The v0.4 development tree also includes manifest-backed Explorer rows, Start-menu activation, taskbar actions, clock, window composition, desktop icon drawing, and event/input routing modules. User GUI frame submission now invalidates the retained scene even when the pointer and window stay still; QEMU closes and relaunches About in a separate clean guest and compares the body at its cascaded position. The latest local `make check` passed, including BIOS/UEFI, input, ring-3, screenshot replays at both supported resolutions, performance, and Bochs; see `REPORT.md`. Exact-source GitHub Actions CI remains required before release.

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

The shell has an Aero Glass-inspired blue orb wallpaper, translucent taskbar, Start menu, desktop app icons, and a movable/resizable/focusable window stack (up to 16 windows). Boot presents a complete first frame; moving windows restores their full wallpaper and shadow footprints. Built-in kernel apps are File Explorer, Terminal, Settings, About DesktopOS, and System Information. The Explorer shows initramfs assets. Terminal supports `help`, `ls`, `cat <path>`, `about`, `mem`, and `uptime`; its command service is separated from desktop event handling and host-tested. Settings cycles UTC, America/New_York, Europe/London, Asia/Ho_Chi_Minh, and Asia/Tokyo for the current boot; the bundled IANA database applies DST rules, and a working Aero/Classic theme toggle is available. Ctrl+Alt+T opens Terminal. Keyboard layout is US ASCII using native Set 2 scancodes.

QEMU visual-validation captures are checked into [artifacts/screenshots](artifacts/screenshots). The v0.4 harness keeps v0.3 compatibility baselines under `artifacts/screenshots/v0.3.0-baseline` and About lifecycle/Settings interaction baselines under `artifacts/screenshots/v0.4.0-dev`; pointer frames are saved and checked with pixel-level movement/trail assertions because QEMU's HMP mouse interface reports relative motion.

## Build and verification targets

- `make`: build the kernel and hybrid BIOS/UEFI ISO.
- `make release-iso`: create `build/DesktopOS-v0.3.0.iso` and `build/SHA256SUMS`.
- `make run` / `make run-uefi`: boot in QEMU.
- `make test`: run ASan/UBSan host unit tests and Python/AssetForge tests.
- `make check`: formatting, static analysis, host tests, asset validation, ISO build, QEMU BIOS/UEFI boot, APIC/PIC PS/2 text input, deterministic 1024x768 and 1280x800 screenshot checks, and the QEMU TCG 1024x768 composition/blur performance gate. It also runs Bochs unless `SKIP_BOCHS=1` is set.
- `make bochs`: start the debugger-enabled emulator.
- `scripts/setup-bochs.sh`: build the pinned Bochs debugger locally.
- `scripts/setup-cross.sh`: build the checksum-verified x86_64-elf cross compiler used by CI.

Release source, checks, emulator notes, and known verification limits are recorded in `REPORT.md`. The release workflow publishes the ISO and SHA256 file only after tag CI passes. DesktopOS is MIT licensed; third-party components retain their own license and attribution.
