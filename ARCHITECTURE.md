# DesktopOS architecture

DesktopOS `0.3.0` is a single-core x86_64 kernel booted by Limine. The bootloader supplies framebuffer, HHDM, memory-map, ELF metadata, and the read-only cpio newc initramfs. Kernel services use freestanding C17; rendering and desktop state use freestanding C++20; assembly entry/interrupt stubs preserve the C ABI. The kernel is built with `-mgeneral-regs-only` and does not link hosted libc.

## Boot and kernel services

- `arch/x86_64`: Limine entry, GDT/IDT, ABI-aligned interrupt stubs, PIC fallback, Local APIC and I/O APIC routing, CPUID, and XSAVE/FXSAVE state operations.
- `mm`: reserved-page-aware bitmap PMM, four-level VMM map/translate/unmap, and aligned heap allocation with overflow checks and demand mapping.
- `kernel`: initialization, safe bounded logger, panic/diagnostics, ELF symbols, single-core round-robin scheduling, RTC UTC conversion, and TZif timezone support.
- `drivers`: UART logging, PIT, PCI enumeration, and PS/2 keyboard/mouse. IRQ top halves only read controller bytes and enqueue them; input decoding and GUI dispatch happen in the desktop thread.
- `fs`: read-only VFS over cpio newc, normalized paths, file reads, directory traversal, and fallback RAM root if the boot module is absent or invalid.

## Keyboard and input

The i8042 translation bit is disabled and the keyboard is configured for native Set 2. Controller commands use bounded ACK/RESEND retries. The decoder tracks E0/F0 prefixes, Shift sides, Caps Lock, and separates physical keycodes from US ASCII. Caps LED updates run outside IRQ context. Keyboard and mouse have independent queues; GUI rendering never runs in an ISR. Scheduler ticks route through the I/O APIC when initialized and retain PIC fallback.

## Graphics and desktop

`graphics/surface.c` provides premultiplied RGBA surfaces, AFRG texture decoding, clipped fills, rounded rectangles, gradients, alpha blending, separable Gaussian blur, drop shadows, and dirty rectangles. The Limine framebuffer adapter writes through a backbuffer and converts the supplied RGB masks. Wallpaper backing storage is initialized before alpha-compositing generated artwork. The first complete desktop frame marks and presents the full framebuffer after wallpaper, icons, windows, taskbar, and pointer have been composed. Later rendering restores each window's full shadow footprint and cursor/background damage before drawing the changed scene. Any timed repaint that restores a cursor overlapping a window also recomposes the window beneath it, preventing a wallpaper-colored cursor block after a stationary cursor waits through a clock refresh. The QEMU visual test checks the first frame, window moves, Start menu open/close, cursor dwell, and cursor positions. Taskbar glass uses software Gaussian blur on a half-resolution intermediate surface to keep TCG composition within the measured frame budget.

The desktop application registry is static and supports up to 16 simultaneous window slots. Each built-in app runs in kernel context: File Explorer lists initramfs assets; Terminal implements `help`, `ls`, `cat`, `about`, `mem`, and `uptime`; Settings cycles five IANA zones and changes an Aero/Classic theme temporarily; About and System Information show OS details. The shell supports focus, z-order, minimize/maximize/restore, close, drag, resize, window/desktop context menus, start menu, icons, and a mouse pointer. It has no user processes or writable storage.

## Assets and timezones

`third_party/AssetForge` is pinned to public MIT repository commit `3cb260ebc3fbc93cc50e7857de47711e0c4e286f`. Its deterministic generators use a fixed seed and emit a blue orb wallpaper with original four-pane glass emblem and light ribbons, PNG, AFRG RGBA, PSF2 at three sizes, and a SHA256 manifest. `scripts/pack_assets.py` validates content and stages runtime assets into initramfs. The runtime uses the 8x16 PSF2 font; the larger PSF2 outputs remain available as packaged assets.

IANA tzdata `2026f` is vendored as a deterministic archive with checksum and license notice. `scripts/prepare_tzdata.py` verifies and extracts it. RTC returns UTC epoch time; the TZif reader applies transitions and POSIX DST footer rules for the selected IANA zone. The Settings app switches between UTC and `America/New_York` during the current boot.

## Build, CI, and release

Root `VERSION` is the canonical version (`0.3.0`); Make generates the header used by kernel metadata. `scripts/setup-cross.sh` verifies SHA-512 hashes for Binutils 2.40 and GCC 12.2.0 and builds a freestanding `x86_64-elf` compiler. Limine v12.11.3's Git tag omits generated Autotools files and its configuration requires LLVM's linker and binary utilities plus mtools, so CI installs Autoconf/Automake, `lld`, `llvm`, and `mtools`, then runs `./bootstrap` before configuring and building it. Formatting is pinned to clang-format-14 locally and in CI to avoid tool-version drift. `make check` runs formatting, cppcheck/clang-tidy, GCC analyzer, ASan/UBSan host tests, deterministic asset and timezone tests, ISO build, QEMU BIOS/UEFI boot, Set 2 text-entry and PS/2 mouse/menu tests with APIC/PIC, first-frame and window-drag framebuffer screenshots/pixel assertions, QEMU TCG 1024x768 composition/blur performance check (100ms/frame ceiling), and debugger-enabled Bochs unless explicitly skipped. UEFI smoke pairs OVMF code and writable variable-store files, including Ubuntu 24.04's 4 MiB firmware layout; CI treats missing OVMF as a failure. GitHub Actions repeats required checks for PRs, main pushes, and version tags; Bochs runs weekly. The tag workflow creates a GitHub release with ISO and SHA256 only after the tag CI job succeeds.
