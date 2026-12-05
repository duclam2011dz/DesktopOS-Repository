# Changelog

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
