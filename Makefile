ARCH ?= x86_64
BUILD_DIR ?= $(if $(filter x86_64,$(ARCH)),build,build/$(ARCH))
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
LIBDIR ?= $(PREFIX)/lib/vdboot
INITRAMFS_TOOLS_DIR ?= /etc/initramfs-tools
GRUB_MKSTANDALONE ?= grub-mkstandalone
GRUB_SCRIPT_CHECK ?= grub-script-check

PLATFORM_FILE := mk/platform/$(ARCH).mk
ifeq ($(wildcard $(PLATFORM_FILE)),)
$(error Unsupported GRUB platform '$(ARCH)'; available: $(basename $(notdir $(wildcard mk/platform/*.mk))))
endif
include $(PLATFORM_FILE)

GRUB_MODULE_DIR ?= /usr/lib/grub/$(GRUB_TARGET)
GRUB_MODULES := normal configfile regexp test echo true part_gpt part_msdos fat ext2 ntfs \
	search search_fs_file search_fs_uuid loopback linux chain sleep $(PLATFORM_GRUB_MODULES)
EFI_IMAGE := $(BUILD_DIR)/vdboot.efi
EFI_PLATFORM := $(BUILD_DIR)/vdboot.platform

.PHONY: all check test test-unit test-qemu run install install-tools install-initramfs clean legacy
all: $(EFI_IMAGE) $(EFI_PLATFORM)

$(BUILD_DIR):
	mkdir -p "$@"

$(EFI_PLATFORM): $(PLATFORM_FILE) Makefile | $(BUILD_DIR)
	printf '%s\n' '$(EFI_BOOT_NAME)' > "$@"

$(EFI_IMAGE): grub/bootstrap.cfg $(EFI_PLATFORM) Makefile | $(BUILD_DIR)
	$(GRUB_SCRIPT_CHECK) "$<"
	$(GRUB_MKSTANDALONE) -O $(GRUB_TARGET) -d "$(GRUB_MODULE_DIR)" \
		--install-modules="$(GRUB_MODULES)" --modules="$(GRUB_MODULES)" \
		--locales='' --fonts='' --themes='' -o "$@.tmp" "boot/grub/grub.cfg=$<"
	mv "$@.tmp" "$@"

check test-unit:
	GRUB_SCRIPT_CHECK="$(GRUB_SCRIPT_CHECK)" python3 -m unittest discover -s tests -p 'test_grub_*.py' -v

test: test-unit test-qemu

test-qemu run: all
	QEMU_SYSTEM="$(QEMU_SYSTEM)" \
		QEMU_FIRMWARE="$(QEMU_FIRMWARE)" QEMU_VARS="$(QEMU_VARS)" \
		GRUB_TARGET="$(GRUB_TARGET)" GRUB_MODULE_DIR="$(GRUB_MODULE_DIR)" \
		GRUB_MKSTANDALONE="$(GRUB_MKSTANDALONE)" \
		python3 "$(PLATFORM_QEMU_TEST)" "$(EFI_IMAGE)" $(if $(filter run,$@),--interactive)

install-tools:
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 755 tools/vdboot-install tools/vdboot-mkconfig tools/vdboot-prepare tools/vdboot-probe "$(DESTDIR)$(BINDIR)/"

install: all install-tools
	install -d "$(DESTDIR)$(LIBDIR)"
	install -m 644 "$(EFI_IMAGE)" "$(EFI_PLATFORM)" "$(DESTDIR)$(LIBDIR)/"

install-initramfs:
	install -d "$(DESTDIR)$(INITRAMFS_TOOLS_DIR)/hooks" "$(DESTDIR)$(INITRAMFS_TOOLS_DIR)/scripts/local-top"
	install -m 755 linux/initramfs-tools/hooks/vdboot "$(DESTDIR)$(INITRAMFS_TOOLS_DIR)/hooks/vdboot"
	install -m 755 linux/initramfs-tools/scripts/local-top/vdboot "$(DESTDIR)$(INITRAMFS_TOOLS_DIR)/scripts/local-top/vdboot"

legacy:
	$(MAKE) -f mk/legacy.mk ARCH=$(ARCH) all

clean:
	$(RM) "$(EFI_IMAGE)" "$(EFI_IMAGE).tmp" "$(EFI_PLATFORM)"
