CROSS ?= x86_64-elf-
CC := $(CROSS)gcc
CXX := $(CROSS)g++
AS := $(CROSS)gcc
LD := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
BUILD := build
HOST_BUILD := $(BUILD)/cmake-tests
ISO_ROOT := $(BUILD)/iso-root
LIMINE := .tools/limine/install
BOCHS ?= .tools/bochs-build/stable/bin/bochs
CPPFLAGS := -Iinclude -Ifs -I.tools/limine/limine-protocol/include
CFLAGS_COMMON := -std=gnu17 -ffreestanding -fno-stack-protector -fno-omit-frame-pointer -fno-pic -fno-pie -m64 -mno-red-zone -mgeneral-regs-only -mcmodel=large -Wall -Wextra -Werror -O2 -g
CXXFLAGS_COMMON := -std=gnu++20 -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -fno-stack-protector -fno-omit-frame-pointer -fno-pic -fno-pie -m64 -mno-red-zone -mgeneral-regs-only -mcmodel=large -Wall -Wextra -Werror -O2 -g
KERNEL_C := $(wildcard kernel/*.c arch/x86_64/*.c mm/*.c graphics/*.c drivers/*.c fs/*.c)
KERNEL_CPP := desktop/main.cpp
KERNEL_S := arch/x86_64/boot.S arch/x86_64/interrupts.S arch/x86_64/gdt.S graphics/font.S
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(KERNEL_C)) $(patsubst %.cpp,$(BUILD)/%.o,$(KERNEL_CPP)) $(patsubst %.S,$(BUILD)/asm/%.o,$(KERNEL_S))

.PHONY: all iso release run run-uefi debug test lint analyze format-check check bochs precommit clean
all: iso

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS_COMMON) -c $< -o $@
$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS_COMMON) -c $< -o $@
$(BUILD)/asm/%.o: %.S
	@mkdir -p $(dir $@)
	$(AS) $(CPPFLAGS) -m64 -ffreestanding -fno-pic -fno-pie -c $< -o $@

$(BUILD)/desktopos.elf: $(OBJECTS) linker.ld
	$(CXX) -nostdlib -Wl,-z,noexecstack -Wl,-z,max-page-size=0x1000 -Wl,-T,linker.ld -o $@ $(OBJECTS)

$(BUILD)/desktopos.release.elf: $(BUILD)/desktopos.elf
	$(OBJCOPY) --strip-debug $< $@

$(BUILD)/initramfs.cpio: $(shell find initramfs -type f)
	@mkdir -p $(BUILD)
	cd initramfs && find . -print0 | LC_ALL=C sort -z | cpio --null -o --format=newc > ../$@

$(BUILD)/desktopos.iso: $(BUILD)/desktopos.elf $(BUILD)/initramfs.cpio limine.conf
	rm -rf $(ISO_ROOT)
	mkdir -p $(ISO_ROOT)/boot/limine
	cp $(BUILD)/desktopos.elf $(ISO_ROOT)/boot/desktopos.elf
	cp $(BUILD)/initramfs.cpio $(ISO_ROOT)/boot/initramfs.cpio
	cp limine.conf $(ISO_ROOT)/boot/limine.conf
	cp $(LIMINE)/share/limine/limine-bios.sys $(LIMINE)/share/limine/limine-bios-cd.bin $(LIMINE)/share/limine/limine-uefi-cd.bin $(LIMINE)/share/limine/BOOTX64.EFI $(ISO_ROOT)/boot/limine/
	xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label $(ISO_ROOT) -o $@
	$(LIMINE)/bin/limine bios-install $@

iso: $(BUILD)/desktopos.iso
release: $(BUILD)/desktopos.release.elf
run: $(BUILD)/desktopos.iso
	qemu-system-x86_64 -M q35 -m 512M -cdrom $< -serial stdio -no-reboot
run-uefi: $(BUILD)/desktopos.iso
	@test -f /usr/share/OVMF/OVMF_CODE.fd || (echo 'Install ovmf to run UEFI mode' >&2; exit 1)
	qemu-system-x86_64 -M q35 -m 512M -bios /usr/share/OVMF/OVMF_CODE.fd -cdrom $< -serial stdio -no-reboot
debug: $(BUILD)/desktopos.iso
	qemu-system-x86_64 -M q35 -m 512M -cdrom $< -serial stdio -S -s
bochs: $(BUILD)/desktopos.iso
	$(BOCHS) -q -f .bochsrc -debugger
test:
	cmake -S . -B $(HOST_BUILD) -G Ninja -DCMAKE_BUILD_TYPE=Debug
	cmake --build $(HOST_BUILD)
	ctest --test-dir $(HOST_BUILD) --output-on-failure
format-check:
	@find kernel arch mm graphics drivers fs desktop -type f \( -name '*.c' -o -name '*.h' -o -name '*.cpp' \) -print0 | xargs -0 clang-format --dry-run --Werror
lint:
	cppcheck --enable=warning,performance,portability --error-exitcode=1 --inline-suppr -I include kernel arch mm graphics drivers fs desktop
	clang-tidy kernel/string.c fs/vfs.c -- -std=gnu17 -Iinclude -Ifs
	@for f in scripts/*.sh; do if [ -f "$$f" ]; then shellcheck "$$f" && shfmt -d "$$f"; fi; done
analyze:
	@set -e; for f in $(KERNEL_C); do $(CC) $(CPPFLAGS) $(CFLAGS_COMMON) -fanalyzer -fsyntax-only $$f; done
check: format-check lint analyze test iso
	python3 scripts/smoke.py
	python3 scripts/input_smoke.py
	BOCHS=$(BOCHS) python3 scripts/bochs_smoke.py
precommit:
	pre-commit run --all-files
clean:
	rm -rf $(BUILD)
