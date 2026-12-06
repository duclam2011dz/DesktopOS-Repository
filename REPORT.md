# DesktopOS release and validation report

## v0.3.0 — release candidate validation

Status: implementation and local release checks completed. CI run `47626808104` (`0bf1edb`) found Limine's v12.11.3 tag omits generated `configure`; run `47628458739` (`14f445d`) confirmed bootstrap worked, then found `ld.lld` missing; run `47629530559` (`b98dd03`) found `llvm-objcopy` missing after `ld.lld` was available. The workflow now installs Autoconf/Automake, LLVM linker and binary tools, and mtools, then bootstraps Limine in both quality and scheduled Bochs jobs. A fresh-tag bootstrap and Limine configure/build/install were reproduced locally, followed by a passing full `make check` against that install. The corrected workflow still needs a green run on `main` before tagging. No v0.3.0 tag or public release exists.

### Build and run

- Canonical version: `VERSION` = `0.3.0`; generated kernel metadata reports `v0.3.0`.
- The CI cross-toolchain recipe was also run locally: GNU Binutils 2.40 and GCC 12.2.0 archives passed their pinned SHA-512 checks, the bare-metal compiler and `libgcc` built, and `make clean all` produced the ISO with that compiler first in `PATH`.
- Build: `make iso` creates `build/desktopos.iso`; `make release-iso` creates `build/DesktopOS-v0.3.0.iso` and `build/SHA256SUMS`.
- Boot: Limine hybrid ISO with BIOS and UEFI entries; run with `make run` or `make run-uefi`.
- AssetForge: public MIT submodule `duclam2011dz/AssetForge-Repository`, pinned to `6063e3cfb5432bf07f9af46e0dcb0f01adc22c82`; fixed seed `0xD05`. Generated PNG/RGBA/PSF2 outputs and manifest are validated before initramfs staging.
- Timezone data: IANA tzdata `2026f`, vendored archive checksum verified by `scripts/prepare_tzdata.py`; source attribution/license notice is retained.

### Local validation evidence

Command: `make check` (full local gate, including Bochs; `SKIP_BOCHS` unset).

- Version consistency and clang-format: passed.
- cppcheck: passed.
- clang-tidy: completed with three generic `memcpy` security warnings in `fs/vfs.c` (path component copy is bounded by `PATH_MAX_BYTES`/`NAME_MAX_BYTES`; node-name copy uses validated component length and allocates `length + 1`; file read is clamped to remaining file size). These are the kernel's freestanding `memcpy`, not hosted libc calls.
- GCC `-fanalyzer`: passed.
- Host C tests built with ASan/UBSan and CTest: passed (1/1 test target).
- AssetForge Python tests: passed (2 tests); project release asset/tzdata Python tests: passed (2 tests).
- Deterministic generated assets, manifest hashes, and tzdata staging checks: passed.
- Limine ISO build and BIOS smoke: passed.
- QEMU UEFI smoke with OVMF: passed.
- QEMU APIC and PIC fallback PS/2 input smoke: passed. Covers native Set 2 keyboard text `aBCd`, keyboard/mouse IRQ delivery, pointer movement, and window context-menu dispatch.
- QEMU TCG graphics test: latest rerun rendered 32 1024x768 composition+blur frames in 745.7 ms total (about 23.3 ms/frame), below the 100 ms/frame gate; an earlier run took 737.8 ms.
- Bochs debugger/emulator boot smoke: passed.
- Limine CI setup diagnosis and reruns: run `47626808104` failed with `./configure: No such file or directory`; run `47628458739` verified `./bootstrap` then failed because the runner lacked `ld.lld`; run `47629530559` found LLVM's object-copy utility missing. On a clean local checkout, bootstrap and configure/build/install succeeded; the subsequent full `make check` passed host tests, assets, BIOS/UEFI, APIC/PIC input, GUI performance, and Bochs. The workflow now explicitly installs `lld`, `llvm`, and `mtools`; these local checks do not replace the pending GitHub Actions run for the new `main` commit.

### Implementation summary

- Keyboard uses native Set 2 with bounded ACK/RESEND, independent Shift state, Caps Lock/LED updates, keycode/ASCII separation, and decoder tests.
- Graphics surface engine includes RGBA blending, clipping, rounded rectangles, gradient, shadows, Gaussian blur, and damage tracking.
- Shell includes a static app registry, multi-window focus/Z-order, dragging/resizing, minimize/maximize/restore, close controls, context menus, taskbar/start menu, RTC clock and timezone selection, and five kernel-native apps.
- CI workflow checks pull requests, main pushes, and version tags; scheduled Bochs validation is configured. Tag CI builds the ISO/checksum and publishes a GitHub Release only after quality checks pass.

### Known verification limits

- Local passing checks do not substitute for GitHub Actions. Release status remains pending until CI passes on the exact release source.
- The software shell remains single-core and kernel-native; there are no user processes, writable storage, or persistent settings.
- The input integration test exercises PS/2 delivery and menu dispatch; it does not exhaustively automate every drag/resize/widget path.

## Historical verification record

Historical details below are limited to committed release documentation and tagged source. Original CI/emulator logs are not present in the repository, so they are not reconstructed here.

### v0.2

- Tag: `v0.2`, commit `1b49c20b5b0444308106c35d8268d86e39e476dc`.
- Release notes describe kernel reliability, APIC/PIC fallback, PS/2 input, interactive single-window desktop, read-only initramfs/VFS, host tests, QEMU BIOS/UEFI and Bochs smoke coverage.
- Detailed historical per-test logs are unavailable in the checked-in history.

### v0.1

- Tag: `v0.1`, commit `3d1673488e2a44b4e36371afe02f36cffb09a7b4`.
- Release notes describe the initial Limine x86_64 kernel, core services and static desktop, plus a debugger-enabled Bochs smoke setup.
- Detailed historical per-test logs are unavailable in the checked-in history.
