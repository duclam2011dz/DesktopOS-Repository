# Architecture

DesktopOS v0.2 is a single-CPU x86_64 kernel booted by Limine. Limine supplies the framebuffer, HHDM, memory map, ELF metadata, and an optional read-only initramfs module. The kernel initializes CPU state, descriptor tables and exception/IRQ handling before memory, timer, PS/2 input, VFS, and desktop services.

## Layers and interfaces

- `arch/x86_64`: Limine entry, GDT/IDT, ABI-aligned interrupt stubs, PIC/PIT fallback, Local APIC and I/O APIC routing, CPUID, and XSAVE/FXSAVE state operations.
- `mm`: reserved-page-aware bitmap PMM, four-level VMM map/translate/unmap, and a 16-byte-aligned heap that maps pages on demand until physical memory is exhausted. VMM unmap clears the virtual mapping and reports the physical address and flags; it does not free the physical page.
- `drivers`: UART logging output, PIT timer, PCI enumeration, and PS/2 keyboard/mouse. IRQ top halves only read the controller byte and enqueue it. The desktop thread decodes bytes and processes independent keyboard and mouse queues.
- `kernel`: boot sequence, safe bounded logger formatter, panic/diagnostics, utility functions, and a preemptive single-core round-robin scheduler with yield and thread exit.
- `graphics` / `desktop`: Limine framebuffer adapter, clipping, primitives, PSF bitmap font, backbuffer, desktop panel, interactive welcome window, pointer, focusable text/button/close controls, and window dragging. Rendering only runs in the desktop thread.
- `fs`: read-only VFS backed by `cpio newc`. If the boot module is absent or invalid, the kernel mounts a fallback read-only RAM filesystem containing `README.TXT`.

The kernel uses freestanding C17; desktop rendering uses freestanding C++20 behind C-callable interfaces. Low-level boundaries preserve the C ABI. Kernel compilation uses `-mgeneral-regs-only`; thread switches save x87/SSE and AVX state with XSAVE when supported (never AVX-512), or x87/SSE with FXSAVE otherwise. No hosted libc is linked into the kernel.

## CPU and interrupt policy

The kernel runs on one CPU. It enables the Local APIC and routes PIT, keyboard, and mouse through the I/O APIC when supported. If APIC setup is unavailable, it unmasks the required PIC lines. PIT ticks drive round-robin preemption; software interrupt `0x30` implements yield and thread exit. The scheduler keeps a per-thread extended-state area and restores it on every switch.

PS/2 input is initialized with bounded controller waits. The keyboard uses translated Set 1 scancodes and a US ASCII map; the mouse uses three-byte packets. Queue overflow drops newest input and emits a reset/resynchronization event after queued events drain. GUI work stays out of interrupt context.

## Memory and filesystem policy

PMM only allocates complete usable pages. All non-usable map ranges, boot modules, and physical page zero remain reserved, and `pmm_free_page` ignores reserved, invalid, and already-free pages. Heap requests are overflow-checked and 16-byte aligned; heap pages are committed lazily from PMM.

VFS paths are case-sensitive. Repeated separators and `.` are normalized, `..` moves toward root but cannot escape it, and relative paths are interpreted from root. A trailing slash requires a directory. Files and directories are read-only in this release.

## Build and verification

`make` builds `build/desktopos.iso`. `make check` runs formatting, static analysis, host unit tests, the freestanding build, QEMU BIOS and UEFI boot smoke tests when OVMF is present, QEMU PS/2 input integration tests in APIC and PIC-fallback modes, and the debugger-enabled Bochs boot smoke test. Run `scripts/setup-bochs.sh` on a fresh checkout if the local Bochs build is missing.
