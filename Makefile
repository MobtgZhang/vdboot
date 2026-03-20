# vdboot - Virtual Disk Boot Loader
# Top-level Makefile

ARCH		?= x86_64
TARGET		= vdboot.efi

# Toolchain
CC		= gcc
LD		= ld
OBJCOPY		= objcopy

# gnu-efi paths (adjust for your system)
GNUEFI_INC	?= /usr/include/efi
GNUEFI_LIB	?= /usr/lib
GNUEFI_CRT	?= $(GNUEFI_LIB)/crt0-efi-$(ARCH).o
GNUEFI_LDS	?= $(GNUEFI_LIB)/elf_$(ARCH)_efi.lds

# Flags
CFLAGS		= -Wall -Wextra -Werror -std=gnu11 \
		  -ffreestanding -fno-stack-protector \
		  -fno-strict-aliasing -fshort-wchar \
		  -mno-red-zone -maccumulate-outgoing-args \
		  -DEFI_FUNCTION_WRAPPER \
		  -I$(GNUEFI_INC) -I$(GNUEFI_INC)/$(ARCH) \
		  -Isrc/include

LDFLAGS		= -nostdlib -znocombreloc -shared -Bsymbolic \
		  -T $(GNUEFI_LDS) \
		  -L$(GNUEFI_LIB)

ifdef DEBUG
CFLAGS		+= -O0 -g -DVDBOOT_DEBUG
else
CFLAGS		+= -O2
endif

# Source files
BOOT_SRC	= src/boot/main.c src/boot/menu.c
VDISK_SRC	= src/vdisk/vdisk.c src/vdisk/vhd.c src/vdisk/vmdk.c \
		  src/vdisk/vdi.c src/vdisk/qcow2.c
BLOCKIO_SRC	= src/blockio/blockio.c src/blockio/diskio.c
FS_SRC		= src/fs/fat32.c src/fs/ext4.c
LOADER_SRC	= src/loader/linux.c src/loader/windows.c src/loader/freebsd.c
CONFIG_SRC	= src/config/config.c
LIB_SRC		= src/lib/util.c src/lib/mem.c src/lib/string.c src/lib/print.c

ALL_SRC		= $(BOOT_SRC) $(VDISK_SRC) $(BLOCKIO_SRC) $(FS_SRC) \
		  $(LOADER_SRC) $(CONFIG_SRC) $(LIB_SRC)
ALL_OBJ		= $(ALL_SRC:.c=.o)

# Build directory
BUILDDIR	= build

# Install paths
PREFIX		?= /usr/local
BINDIR		?= $(PREFIX)/bin
LIBDIR		?= $(PREFIX)/lib/vdboot

# Targets
.PHONY: all clean run dirs test test-unit test-qemu install install-tools uninstall help

all: dirs $(BUILDDIR)/$(TARGET)

dirs:
	@mkdir -p $(BUILDDIR)

$(BUILDDIR)/vdboot.so: $(ALL_OBJ)
	$(LD) $(LDFLAGS) $(GNUEFI_CRT) $^ -o $@ -lefi -lgnuefi

$(BUILDDIR)/$(TARGET): $(BUILDDIR)/vdboot.so
	$(OBJCOPY) -j .text -j .sdata -j .data -j .dynamic \
		-j .dynsym -j .rel -j .rela -j .reloc \
		--target=efi-app-$(ARCH) $< $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(ALL_OBJ)
	rm -f $(BUILDDIR)/vdboot.so $(BUILDDIR)/$(TARGET)
	$(MAKE) -C tests clean 2>/dev/null || true

# Unit tests (host-side, no UEFI required)
test-unit:
	@echo "==> Running unit tests..."
	$(MAKE) -C tests run

# QEMU integration tests
test-qemu: all
	@echo "==> Running QEMU integration tests..."
	./scripts/tests.sh qemu

# Run all tests
test: test-unit
	@echo ""
	@echo "==> All tests completed."

# QEMU testing
OVMF_FD	?= /usr/share/OVMF/OVMF_CODE.fd
OVMF_VARS	?= /usr/share/OVMF/OVMF_VARS.fd
TEST_IMG	?= test/disk.img

run: all
	@mkdir -p test/esp/EFI/BOOT
	@cp $(BUILDDIR)/$(TARGET) test/esp/EFI/BOOT/BOOTX64.EFI
	qemu-system-x86_64 \
		-drive if=pflash,format=raw,readonly=on,file=$(OVMF_FD) \
		-drive if=pflash,format=raw,file=$(OVMF_VARS) \
		-drive format=raw,file=fat:rw:test/esp \
		-net none \
		-serial stdio \
		-m 512M

# Install tools to system
install-tools:
	@echo "==> Installing vdboot tools to $(BINDIR)..."
	install -d $(DESTDIR)$(BINDIR)
	install -m 755 tools/vdboot-mkconfig $(DESTDIR)$(BINDIR)/
	install -m 755 tools/vdboot-install $(DESTDIR)$(BINDIR)/
	install -m 755 tools/vdboot-probe $(DESTDIR)$(BINDIR)/
	@echo "==> Tools installed."

# Install EFI binary + tools
install: all install-tools
	@echo "==> Installing vdboot.efi to $(LIBDIR)..."
	install -d $(DESTDIR)$(LIBDIR)
	install -m 644 $(BUILDDIR)/$(TARGET) $(DESTDIR)$(LIBDIR)/
	@echo "==> Installation complete."
	@echo "    Run 'sudo vdboot-install' to deploy to your ESP."

# Uninstall
uninstall:
	rm -f $(DESTDIR)$(BINDIR)/vdboot-mkconfig
	rm -f $(DESTDIR)$(BINDIR)/vdboot-install
	rm -f $(DESTDIR)$(BINDIR)/vdboot-probe
	rm -rf $(DESTDIR)$(LIBDIR)
	@echo "==> vdboot uninstalled."

# Help
help:
	@echo "vdboot - Virtual Disk Boot Loader"
	@echo ""
	@echo "Build targets:"
	@echo "  all            Build vdboot.efi (default)"
	@echo "  clean          Remove build artifacts"
	@echo "  run            Build and test in QEMU"
	@echo ""
	@echo "Test targets:"
	@echo "  test           Run all tests"
	@echo "  test-unit      Run unit tests (host-side)"
	@echo "  test-qemu      Run QEMU integration tests"
	@echo ""
	@echo "Install targets:"
	@echo "  install        Install vdboot.efi and tools"
	@echo "  install-tools  Install management tools only"
	@echo "  uninstall      Remove installed files"
	@echo ""
	@echo "Variables:"
	@echo "  DEBUG=1        Build with debug symbols"
	@echo "  PREFIX=...     Install prefix (default: /usr/local)"
	@echo "  ARCH=...       Target arch (default: x86_64)"
