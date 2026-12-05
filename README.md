# DesktopOS

DesktopOS is an experimental x86_64 operating system. Version `v0.1` targets a static graphical desktop booted through Limine.

## Prerequisites

Ubuntu/Debian host with GNU Make, NASM, xorriso, QEMU, `x86_64-elf-gcc`/`g++`, and the Limine 12.11.3 release assets. Unity is included under `third_party/Unity`.

```sh
make
make run
```

The kernel expects Limine files under `.tools/limine/install`. On a fresh checkout, install Limine 12.11.3 there using its upstream release and `./configure --prefix="$PWD/install" --enable-bios --enable-bios-cd --enable-uefi-ia32 --enable-uefi-x86-64 --enable-uefi-cd && make && make install`. Before `make check`, run `scripts/setup-bochs.sh` once to build Bochs 3.1 locally with x86-64 and its internal debugger enabled; this avoids relying on system Bochs builds that may lack long-mode support.

## Targets

- `make`: build the kernel and hybrid BIOS/UEFI ISO.
- `make release`: produce a debug-stripped kernel ELF.
- `make run`: run the ISO in QEMU.
- `make run-uefi`: run with OVMF when installed.
- `make test`: run CTest/Unity host tests.
- `make check`: run format, lint, tests, both QEMU firmware smoke tests, and the Bochs debugger boot smoke test.
- `make clean`: remove generated build output.

See `ARCHITECTURE.md`, `RULES.md`, and `CHANGELOG.md` for project design and status. The project is MIT licensed; third-party components retain their own licenses.
