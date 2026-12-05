# Agent instructions

- Read `RULES.md` and `ARCHITECTURE.md` before changing the kernel.
- Keep kernel code freestanding: C17 for kernel services, C++20 for desktop rendering, x86-64 assembly for entry/interrupt stubs.
- Never use hosted libc from the kernel. Preserve the C ABI at low-level boundaries.
- Build and boot-test with `make check`; do not claim a subsystem is complete if its checks fail.
- Update `CHANGELOG.md` and relevant architecture docs when behavior or interfaces change.
- Keep third-party licenses and attributions with their assets.
