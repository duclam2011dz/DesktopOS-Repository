# Development rules

1. Kernel code must compile freestanding for `x86_64-elf`.
2. Avoid exceptions, RTTI, dynamic global constructors, and hosted standard-library facilities in kernel C++.
3. Validate bootloader-provided pointers, sizes, and framebuffer bounds before use.
4. Keep interrupt handlers bounded; acknowledge the interrupt source before returning.
5. Allocation failures return `NULL`; freeing `NULL` is harmless.
6. Use explicit fixed-width integer types for hardware and boot protocol data.
7. Run formatting, static analysis, host tests, and emulator smoke tests before release.
8. Do not commit generated build directories, virtual environments, or downloaded tool binaries.
9. Work only on the `main` branch; never create or use another project branch.
10. Update relevant documentation/specifications and `REPORT.md` with verified details after every implementation or deployment.
11. Prefer project-local tools and dependencies, including `.venv`, before using or installing system packages.
12. Update `README.md`, `CHANGELOG.md`, `ARCHITECTURE.md`, `RULES.md`, and `REPORT.md` with verified implementation and validation details for every release; do not publish a release until the required GitHub Actions CI workflow has passed for the exact release source.
13. Treat an implementation as complete only when its approved behavior is implemented and the required tests pass; report partial work and failing release gates plainly.
14. Do not advance `VERSION`, create a release tag, or publish while any approved release requirement or CI gate remains incomplete.
