# DesktopOS release and validation report

## v0.3.0 — release candidate validation

Status: implementation and local validation complete. GitHub Actions run `47661198220` passed for commit `67bed629dcfb68ebcdf8d049347b7b39239bb264`; run `47662624791` also passed all required quality steps for documentation commit `ca11c03cac0ac94a3c36069595efd99fa7fa06dd`. A final report wording correction is being validated on `main` before creating the `v0.3.0` tag. CI run `47626808104` (`0bf1edb`) found Limine's v12.11.3 tag omits generated `configure`; run `47628458739` (`14f445d`) confirmed bootstrap worked, then found `ld.lld` missing; run `47629530559` (`b98dd03`) found `llvm-objcopy` missing after `ld.lld` was available. Run `47630600808` (`b50aace`) reached `make check` but the Ubuntu clang-format-18 default disagreed with local clang-format-14. The workflow and Makefile now pin clang-format-14. CI run `47656532019` (`38e6d7d`) found the missing generated version-header dependency for `analyze`; this was fixed and passed a full clean local check. Run `47657916233` (`7d0967c`) passed analysis and build but exposed a hard-coded 1024x768 screenshot coordinate on CI's 1280x800 display and skipped UEFI because Ubuntu 24.04 ships only paired 4 MiB OVMF files. Screenshot probes now scale from the captured display and UEFI uses writable paired OVMF pflash images; CI requires UEFI. No v0.3.0 tag or public release exists yet.

### Build and run

- Canonical version: `VERSION` = `0.3.0`; generated kernel metadata reports `v0.3.0`.
- The CI cross-toolchain recipe was also run locally: GNU Binutils 2.40 and GCC 12.2.0 archives passed their pinned SHA-512 checks, the bare-metal compiler and `libgcc` built, and `make clean all` produced the ISO with that compiler first in `PATH`.
- Build: `make iso` creates `build/desktopos.iso`; `make release-iso` creates `build/DesktopOS-v0.3.0.iso` and `build/SHA256SUMS`.
- Boot: Limine hybrid ISO with BIOS and UEFI entries; run with `make run` or `make run-uefi`.
- AssetForge: public MIT submodule `duclam2011dz/AssetForge-Repository`, pinned to `3cb260ebc3fbc93cc50e7857de47711e0c4e286f`; fixed seed `0xD05`. Generated PNG/RGBA/PSF2 outputs and manifest are validated before initramfs staging.
- Timezone data: IANA tzdata `2026f`, vendored archive checksum verified by `scripts/prepare_tzdata.py`; source attribution/license notice is retained.

### Local validation evidence

Command: `make check` (full local gate, including Bochs; `SKIP_BOCHS` unset). For fresh v0.3.0 UI fixes, the focused QEMU visual gate is also run during iteration and saves the following screenshots.

- [Booted desktop](artifacts/screenshots/v0.3.0-01-first-desktop-frame.png)
- [Window drag and cleared old shadow footprint](artifacts/screenshots/v0.3.0-02-window-drag-and-wallpaper-restore.png)
- [Second window position](artifacts/screenshots/v0.3.0-03-window-drag-second-position.png)
- [Terminal keyboard input](artifacts/screenshots/v0.3.0-04-terminal-keyboard-input.png)
- [Desktop context menu](artifacts/screenshots/v0.3.0-05-mouse-context-menu.png)
- [Start menu](artifacts/screenshots/v0.3.0-06-start-menu.png)
- [Start menu closed with old shadow cleared](artifacts/screenshots/v0.3.0-07-start-menu-closed.png)
- [Cursor over Terminal](artifacts/screenshots/v0.3.0-08-cursor-first-position.png)
- [Cursor held through clock refresh](artifacts/screenshots/v0.3.0-09-cursor-stationary-after-clock.png)
- [Cursor moved to wallpaper](artifacts/screenshots/v0.3.0-10-cursor-over-wallpaper.png)
- [Cursor moved to a second wallpaper position](artifacts/screenshots/v0.3.0-11-cursor-second-wallpaper-position.png)

- Version consistency and clang-format: passed.
- cppcheck: passed.
- clang-tidy: completed with three generic `memcpy` security warnings in `fs/vfs.c` (path component copy is bounded by `PATH_MAX_BYTES`/`NAME_MAX_BYTES`; node-name copy uses validated component length and allocates `length + 1`; file read is clamped to remaining file size). These are the kernel's freestanding `memcpy`, not hosted libc calls.
- GCC `-fanalyzer`: passed.
- Host C tests built with ASan/UBSan and CTest: passed (1/1 test target).
- AssetForge Python tests: passed (3 tests, including deterministic four-pane wallpaper checks); project release asset/tzdata Python tests: passed (2 tests).
- Deterministic generated assets, manifest hashes, and tzdata staging checks: passed.
- Limine ISO build and BIOS smoke: passed.
- QEMU UEFI smoke with OVMF: passed.
- QEMU APIC and PIC fallback PS/2 input smoke: passed. Covers native Set 2 keyboard text `aBCd`, keyboard/mouse IRQ delivery, pointer movement, and window context-menu dispatch.
- QEMU `scripts/desktop_visual.py`: passed at both 1024x768 and 1280x800. Captured the first desktop; dragged Welcome to two different positions; verified pixels around the old shadow/body footprints against the generated wallpaper; checked the taskbar remained painted; typed `help`; opened and closed the desktop context menu and Start menu; held the cursor stationary over Terminal for a taskbar clock refresh; checked transparent cursor pixels against the underlying Terminal; then moved the cursor twice and verified its old footprints. Coordinates scale to the framebuffer. Eleven PNG captures from the 1280x800 run are retained above.
- QEMU TCG graphics test: the first post-visual-fix full check exceeded the 100 ms/frame gate (117 ms/frame); three focused repeats confirmed a redraw/blur cost regression. Taskbar Gaussian blur is now cached until the underlying desktop changes, and the performance exercise no longer forces unrelated windows to redraw on every frame. Three reruns measured 275.9–282.9 ms total for 32 1024x768 frames (8.6–8.8 ms/frame), below the 100 ms/frame gate. The latest clean full run measured 271.6 ms for 32 frames (8.5 ms/frame).
- Cursor-dwell fix preserves the existing cursor pixels during unrelated renders and recomposes overlapping windows on actual clock refreshes. An intermediate run that repainted all cursor-overlapped windows during every synthetic benchmark frame exceeded 100 ms/frame; redraw is now tied to clock refresh. Focused dwell/screenshot tests pass and TCG measured 270.4 ms total for 32 frames (8.45 ms/frame).
- UEFI smoke now uses a private writable copy of the matching OVMF variable store. Both 2 MiB `OVMF_CODE.fd`/`OVMF_VARS.fd` and 4 MiB `OVMF_CODE_4M.fd`/`OVMF_VARS_4M.fd` boots passed locally; CI treats missing firmware as an error.
- Bochs debugger/emulator boot smoke: passed.
- Final clean-tree command sequence `make clean` then `PATH="$PWD/.tools/cross/install/bin:$PATH" make check`: passed end-to-end on 2026-12-06, including format/lint/analyzer, ASan/UBSan host tests, Python suites, asset generation, ISO build, BIOS and UEFI smoke, APIC/PIC input, 1024x768 visual checks, performance threshold, and Bochs debugger boot. A separate 1280x800 visual run also passed.
- CI setup diagnosis and reruns: the first three runs found Limine generated-build and LLVM prerequisites, all fixed by explicitly installing Autotools, `lld`, `llvm`, and `mtools`. Run `47630600808` exposed clang-format version drift (CI 18 vs local 14); Makefile and CI now pin clang-format-14. Run `47657916233` exposed the screenshot coordinate and UEFI firmware detection issues, fixed and verified locally at both display sizes and with both OVMF firmware pairs. Runs `47661198220` and `47662624791` then passed all required quality steps on commits `67bed62` and `ca11c03`. This last report correction is the only change since `ca11c03`; its CI must pass before tagging. No release tag has been created.

### Implementation summary

- Keyboard uses native Set 2 with bounded ACK/RESEND, independent Shift state, Caps Lock/LED updates, keycode/ASCII separation, and decoder tests.
- Graphics surface engine includes RGBA blending, clipping, rounded rectangles, gradient, shadows, Gaussian blur, and damage tracking.
- Framebuffer startup now forces a complete first present and initializes the alpha-composited wallpaper backing surface. Window damage includes the full shadow bounds; screenshot assertions verify the old desktop pixels after dragging.
- Start-menu damage now includes its full shadow. Timed redraws repaint any window overlapped by the cursor after restoring cursor background, so a stationary cursor cannot expose the wallpaper square over a window.
- Shell includes a static app registry, multi-window focus/Z-order, dragging/resizing, minimize/maximize/restore, close controls, context menus, taskbar/start menu, RTC clock and timezone selection, and five kernel-native apps.
- CI workflow checks pull requests, main pushes, and version tags; scheduled Bochs validation is configured. Tag CI builds the ISO/checksum and publishes a GitHub Release only after quality checks pass.

### Known verification limits

- Local passing checks do not substitute for GitHub Actions. Release status remains pending until CI passes on the exact release source.
- The software shell remains single-core and kernel-native; there are no user processes, writable storage, or persistent settings.
- QEMU automation verifies one real window drag and screenshot, plus keyboard, context menu, and Start menu interaction. It does not yet exhaustively automate every resize/widget path.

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
