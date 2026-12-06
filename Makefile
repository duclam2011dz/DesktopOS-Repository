CROSS ?= x86_64-elf-
CC := $(CROSS)gcc
CXX := $(CROSS)g++
AS := $(CROSS)gcc
LD := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
BUILD := build
HOST_BUILD := $(BUILD)/cmake-tests
ISO_ROOT := $(BUILD)/iso-root
VERSION_HEADER := $(BUILD)/generated/version.h
VERSION_NUMBER := $(shell tr -d '\\n' < VERSION)
PYTHON := $(if $(wildcard .venv/bin/python),.venv/bin/python,python3)
CLANG_FORMAT ?= clang-format-14
ASSETFORGE_OUT := $(BUILD)/assetforge-assets
ASSET_STAGE := $(BUILD)/asset-stage
ASSET_STAMP := $(BUILD)/asset-stage.stamp
TZDATA_STAGE := $(BUILD)/tzdata-stage
TZDATA_STAMP := $(BUILD)/tzdata-stage.stamp
LIMINE := .tools/limine/install
BOCHS ?= .tools/bochs-build/stable/bin/bochs
OVMF_CODE ?= $(firstword $(wildcard /usr/share/OVMF/OVMF_CODE.fd /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/ovmf/OVMF_CODE.fd /usr/share/edk2/ovmf/OVMF_CODE.fd /usr/share/edk2/ovmf/OVMF_CODE_4M.fd))
OVMF_VARS_NAME := $(patsubst OVMF_CODE%,OVMF_VARS%,$(notdir $(OVMF_CODE)))
OVMF_VARS := $(dir $(OVMF_CODE))$(OVMF_VARS_NAME)
CPPFLAGS := -I$(BUILD) -Iinclude -Ifs -I.tools/limine/limine-protocol/include
CFLAGS_COMMON := -std=gnu17 -ffreestanding -fno-stack-protector -fno-omit-frame-pointer -fno-pic -fno-pie -m64 -mno-red-zone -mgeneral-regs-only -mcmodel=large -Wall -Wextra -Werror -O2 -g
CXXFLAGS_COMMON := -std=gnu++20 -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -fno-stack-protector -fno-omit-frame-pointer -fno-pic -fno-pie -m64 -mno-red-zone -mgeneral-regs-only -mcmodel=large -Wall -Wextra -Werror -O2 -g
KERNEL_DIRS := kernel arch/x86_64 mm graphics drivers fs gui apps desktop
KERNEL_C := $(shell find $(KERNEL_DIRS) -type f -name '*.c' -print 2>/dev/null | sort)
KERNEL_CPP := $(shell find gui apps desktop -type f -name '*.cpp' -print 2>/dev/null | sort)
KERNEL_S := arch/x86_64/boot.S arch/x86_64/interrupts.S arch/x86_64/gdt.S graphics/font.S
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(KERNEL_C)) $(patsubst %.cpp,$(BUILD)/%.o,$(KERNEL_CPP)) $(patsubst %.S,$(BUILD)/asm/%.o,$(KERNEL_S))
DEPENDENCIES := $(OBJECTS:.o=.d)

.PHONY: all iso release release-iso run run-uefi debug test lint analyze format-check check bochs precommit assets version-check clean
all: iso

$(VERSION_HEADER): VERSION
	@mkdir -p $(dir $@)
	@printf '#ifndef DESKTOPOS_GENERATED_VERSION_H\n#define DESKTOPOS_GENERATED_VERSION_H\n#define DESKTOPOS_VERSION "v%s"\n#endif\n' "$$(tr -d '\\n' < VERSION)" > $@

$(BUILD)/%.o: %.c $(VERSION_HEADER)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS_COMMON) -MMD -MP -MF $(@:.o=.d) -c $< -o $@
$(BUILD)/%.o: %.cpp $(VERSION_HEADER)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS_COMMON) -MMD -MP -MF $(@:.o=.d) -c $< -o $@
$(BUILD)/asm/%.o: %.S $(VERSION_HEADER)
	@mkdir -p $(dir $@)
	$(AS) $(CPPFLAGS) -m64 -ffreestanding -fno-pic -fno-pie -MMD -MP -MF $(@:.o=.d) -c $< -o $@

-include $(DEPENDENCIES)

$(BUILD)/desktopos.elf: $(OBJECTS) linker.ld
	$(CXX) -nostdlib -Wl,-z,noexecstack -Wl,-z,max-page-size=0x1000 -Wl,-T,linker.ld -o $@ $(OBJECTS)

$(BUILD)/desktopos.release.elf: $(BUILD)/desktopos.elf
	$(OBJCOPY) --strip-debug $< $@

$(BUILD)/initramfs.cpio: $(shell find initramfs -type f)
	@mkdir -p $(BUILD)
	@rm -rf $(BUILD)/initramfs-root
	@mkdir -p $(BUILD)/initramfs-root/usr/share/desktopos/assets $(BUILD)/initramfs-root/usr/share/zoneinfo
	cp -a initramfs/. $(BUILD)/initramfs-root/
	cp -a $(ASSET_STAGE)/. $(BUILD)/initramfs-root/usr/share/desktopos/assets/
	cp -a $(TZDATA_STAGE)/. $(BUILD)/initramfs-root/usr/share/zoneinfo/
	cd $(BUILD)/initramfs-root && find . -print0 | LC_ALL=C sort -z | cpio --null -o --format=newc > ../initramfs.cpio

$(ASSET_STAMP): scripts/pack_assets.py $(shell find third_party/AssetForge/assetforge -type f -print 2>/dev/null | sort)
	rm -rf $(ASSETFORGE_OUT) $(ASSET_STAGE)
	PYTHONPATH=third_party/AssetForge $(PYTHON) -m assetforge build --output $(ASSETFORGE_OUT) --seed 0xD05
	$(PYTHON) scripts/pack_assets.py --source $(ASSETFORGE_OUT) --destination $(ASSET_STAGE)
	@touch $@

$(TZDATA_STAMP): scripts/prepare_tzdata.py third_party/tzdata/SHA256SUMS third_party/tzdata/VERSION third_party/tzdata/tzdata.zi third_party/tzdata/zoneinfo-2026f.tar.gz
	rm -rf $(TZDATA_STAGE)
	$(PYTHON) scripts/prepare_tzdata.py $(TZDATA_STAGE)
	@touch $@

assets: $(ASSET_STAMP) $(TZDATA_STAMP)

$(BUILD)/initramfs.cpio: $(ASSET_STAMP) $(TZDATA_STAMP)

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
release-iso: $(BUILD)/DesktopOS-v$(VERSION_NUMBER).iso $(BUILD)/SHA256SUMS
$(BUILD)/DesktopOS-v$(VERSION_NUMBER).iso: $(BUILD)/desktopos.iso
	cp $< $@
$(BUILD)/SHA256SUMS: $(BUILD)/DesktopOS-v$(VERSION_NUMBER).iso
	cd $(BUILD) && sha256sum DesktopOS-v$(VERSION_NUMBER).iso > SHA256SUMS
run: $(BUILD)/desktopos.iso
	qemu-system-x86_64 -M q35 -m 512M -cdrom $< -serial stdio -no-reboot
run-uefi: $(BUILD)/desktopos.iso
	@test -f "$(OVMF_CODE)" -a -f "$(OVMF_VARS)" || (echo 'Install ovmf to run UEFI mode' >&2; exit 1)
	cp "$(OVMF_VARS)" $(BUILD)/OVMF_VARS.fd
	qemu-system-x86_64 -M q35 -m 512M -drive if=pflash,format=raw,unit=0,readonly=on,file="$(OVMF_CODE)" -drive if=pflash,format=raw,unit=1,file=$(BUILD)/OVMF_VARS.fd -cdrom $< -serial stdio -no-reboot
debug: $(BUILD)/desktopos.iso
	qemu-system-x86_64 -M q35 -m 512M -cdrom $< -serial stdio -S -s
bochs: $(BUILD)/desktopos.iso
	$(BOCHS) -q -f .bochsrc -debugger
test:
	cmake -S . -B $(HOST_BUILD) -G Ninja -DCMAKE_BUILD_TYPE=Debug
	cmake --build $(HOST_BUILD)
	ctest --test-dir $(HOST_BUILD) --output-on-failure
	PYTHONPATH=third_party/AssetForge $(PYTHON) -m unittest discover -s third_party/AssetForge/tests -v
	$(PYTHON) -m unittest discover -s tests/python -v
format-check:
	@find kernel arch mm graphics drivers fs desktop include tests -type f \( -name '*.c' -o -name '*.h' -o -name '*.cpp' \) -print0 | xargs -0 $(CLANG_FORMAT) --dry-run --Werror
lint:
	cppcheck --enable=warning,performance,portability --error-exitcode=1 --inline-suppr -I include kernel arch mm graphics drivers fs desktop include
	clang-tidy kernel/string.c fs/vfs.c -- -std=gnu17 -Iinclude -Ifs
	@for f in scripts/*.sh; do if [ -f "$$f" ]; then shellcheck "$$f" && shfmt -d "$$f"; fi; done
analyze: $(VERSION_HEADER)
	@set -e; for f in $(KERNEL_C); do $(CC) $(CPPFLAGS) $(CFLAGS_COMMON) -fanalyzer -fsyntax-only $$f; done
check: version-check format-check lint analyze test assets iso
	$(PYTHON) scripts/smoke.py
	$(PYTHON) scripts/input_smoke.py
	$(PYTHON) scripts/desktop_visual.py
	$(PYTHON) scripts/gui_perf.py
	@if [ "$(SKIP_BOCHS)" != "1" ]; then BOCHS=$(BOCHS) $(PYTHON) scripts/bochs_smoke.py; fi
precommit:
	pre-commit run --all-files
clean:
	rm -rf $(BUILD)

version-check:
	@test "$$(cat VERSION)" = "$(VERSION_NUMBER)"
	@case "$$GITHUB_REF" in refs/tags/*) test "$$GITHUB_REF" = refs/tags/v$(VERSION_NUMBER) || { echo "tag and VERSION disagree" >&2; exit 1; };; esac
