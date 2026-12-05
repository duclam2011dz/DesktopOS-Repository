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
10. Update the relevant documentation and specifications with every implementation change.
11. Prefer project-local tools and dependencies, including `.venv`, before using or installing system packages.
