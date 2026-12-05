# Architecture

DesktopOS v0.1 is a single-CPU x86_64 Limine kernel. The bootloader enters the kernel in long mode and supplies framebuffer and memory-map responses. The kernel starts with a minimal serial logger, establishes GDT/IDT and exception handling, initializes physical memory and a kernel heap, then starts the timer and renders a static desktop.

## Layers

- `arch/x86_64`: entry, GDT, IDT, exception/IRQ stubs, PIC/PIT, CPUID and basic Local APIC detection.
- `mm`: bitmap physical allocator, 4-level page-table helpers and heap.
- `drivers`: UART, timer and PCI enumeration.
- `kernel`: boot sequence, logging, panic, utility functions and scheduler.
- `graphics` / `desktop`: Limine framebuffer adapter, clipping, primitives, PSF font rendering, backbuffer and static welcome UI.
- `fs`: VFS and read-only RAM filesystem.

The kernel uses C17. The desktop renderer uses C++20 behind C-callable interfaces and is built with exceptions and RTTI disabled. No SMP or keyboard/mouse input is provided in v0.1.

## Build and boot

`make` builds `build/desktopos.iso`; `make run` launches QEMU. `make check` runs host tests, static checks, and BIOS/UEFI emulator smoke tests where the host provides the required tools.
