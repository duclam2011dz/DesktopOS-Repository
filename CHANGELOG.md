# Changelog

## v0.3.0 — graphics engine and Aero-inspired desktop

- Configure native PS/2 Set 2 with translation disabled, bounded ACK/RESEND handling, independent Shift sides, Caps Lock/LED support, and QEMU US ASCII text-entry coverage.
- Add canonical `VERSION` metadata, recursive source discovery, generated version header, and automatic header dependencies.
- Add premultiplied RGBA surfaces, AFRG textures, clipping, rounded rectangles, gradients, alpha blending, Gaussian blur, drop shadows, and damage tracking.
- Add the public MIT AssetForge submodule pinned to commit `6063e3cfb5432bf07f9af46e0dcb0f01adc22c82`; generate reproducible wallpaper, app icons, cursor, UI artwork, three PSF2 fonts, manifest, and SHA256 validation.
- Add UTC RTC support and package IANA tzdata `2026f`; TZif transitions and POSIX DST rules drive the taskbar clock and temporary Settings timezone selection.
- Add the Aero-inspired shell with generated wallpaper, blurred glass taskbar, start menu, desktop/window context menus, icons, pointer, focus/Z-order, up to 16 window slots, dragging, resizing, close, minimize/maximize/restore, and built-in Explorer, Terminal, Settings, About, and System Information apps.
- Settings cycles UTC, America/New_York, Europe/London, Asia/Ho_Chi_Minh, and Asia/Tokyo, and switches between working Aero and Classic themes for the current boot.
- Add TCG software-composition and blur timing coverage, input APIC/PIC integration, host sanitizer tests, asset/tzdata validation, and GitHub Actions CI with gated ISO/SHA256 release publishing and weekly Bochs testing.
- Bootstrap Limine's generated Autotools files and install required LLVM linker/binary tools and mtools in both CI jobs so fresh checkouts of v12.11.3 configure reproducibly.
- Add `REPORT.md` with verifiable v0.1/v0.2 history and v0.3 build/test/debug evidence.

## v0.2 — interactive desktop and reliability

- Added a bounded, unit-tested kernel log formatter; reserved-range-safe PMM; overflow-checked, lazy-growing heap; VMM translate/unmap; and a preemptive round-robin scheduler with yield, thread exit, and per-thread XSAVE/FXSAVE state.
- Added Local APIC/I/O APIC setup with PIC fallback and routed PIT, PS/2 keyboard, and PS/2 mouse interrupts.
- Added separate keyboard and mouse event queues, US ASCII Set 1 keyboard decoding, three-byte PS/2 mouse decoding, overflow resynchronization, and a QEMU input integration smoke test. IRQ handlers do not render the GUI.
- Replaced the static desktop with a pointer, panel, focusable welcome window, text field, button, close control, and title-bar dragging.
- Added read-only `cpio newc` initramfs mounting and normalized case-sensitive VFS paths. Missing or invalid initramfs data mounts a fallback read-only RAM filesystem.
- Expanded host unit tests and release checks for BIOS/UEFI QEMU boots, APIC/PIC input, and debugger-enabled Bochs boot.

## v0.1 — initial development

- Establish the first Limine-bootable x86_64 kernel and static desktop foundation.
- Add CPU, memory, graphics, scheduler, drivers, logging, VFS, tests, and development documentation.
- Build Bochs with x86-64 and internal debugger support, select an x86-64 CPU model, and verify the Limine ISO reaches kernel initialization.
- Add a reproducible local Bochs setup script and make the Bochs smoke test use the supported debugger-enabled executable.
- Document single-branch, documentation-maintenance, and local-toolchain-first project rules.
