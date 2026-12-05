# DesktopOS

DesktopOS is an experimental x86_64 operating system. Version `v0.2` adds kernel reliability work, PS/2 input, an interactive single-window desktop, a read-only cpio initramfs, and expanded host/emulator checks.

## Prerequisites

Ubuntu/Debian host with GNU Make, NASM, xorriso, QEMU, `x86_64-elf-gcc`/`g++`, CMake, Ninja, clang-format, cppcheck, clang-tidy, and the Limine 12.11.3 release assets. Python 3 and `cpio` are required to build the initramfs. Unity is included under `third_party/Unity`. OVMF enables the UEFI smoke test. Bochs 3.1 with x86-64 and its internal debugger is built locally by `scripts/setup-bochs.sh`.

The kernel expects Limine files under `.tools/limine/install`. On a fresh checkout, install Limine 12.11.3 there using its upstream release and `./configure --prefix="$PWD/install" --enable-bios --enable-bios-cd --enable-uefi-ia32 --enable-uefi-x86-64 --enable-uefi-cd && make && make install`.

## Build and run

```sh
make
make run
```

Use `make run-uefi` to boot through OVMF when installed.

## Targets

- `make`: build the kernel and hybrid BIOS/UEFI ISO.
- `make release`: produce a debug-stripped kernel ELF.
- `make run` / `make run-uefi`: boot in QEMU.
- `make test`: run host tests with CTest/Unity.
- `make check`: run formatting, static checks, host tests, QEMU firmware and PS/2 input smoke tests, and the Bochs debugger boot smoke test.
- `make clean`: remove generated build output.

The desktop accepts US ASCII text in its focused field, Tab cycles focus, Enter or Space activates the focused control, and the PS/2 mouse moves the pointer, focuses controls, drags the title bar, and closes the welcome window. Storage is read-only. See `ARCHITECTURE.md`, `RULES.md`, and `CHANGELOG.md` for design and release notes. DesktopOS is MIT licensed; third-party components retain their own licenses.
