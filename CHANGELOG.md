# Changelog

## v0.1 — initial development

- Establish the first Limine-bootable x86_64 kernel and static desktop foundation.
- Add CPU, memory, graphics, scheduler, drivers, logging, VFS, tests, and development documentation.
- Build Bochs with x86-64 and internal debugger support, select an x86-64 CPU model, and verify the Limine ISO reaches kernel initialization.
- Add a reproducible local Bochs setup script and make the Bochs smoke test use the supported debugger-enabled executable.
- Document single-branch, documentation-maintenance, and local-toolchain-first project rules.
