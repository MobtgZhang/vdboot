# vdboot - Virtual Disk Boot Loader
# Top-level Makefile
#
# Supported architectures: x86_64, aarch64, riscv64, loongarch64, mips64el

ARCH		?= x86_64
TARGET		= vdboot.efi

# ──────────────────────────────────────────────
# Architecture-specific configuration
# ──────────────────────────────────────────────

ifeq ($(ARCH),x86_64)
    ARCH_CFLAGS    = -mno-red-zone -maccumulate-outgoing-args
    EFI_BOOT_NAME  = BOOTX64.EFI
    QEMU_SYSTEM    = qemu-system-x86_64
    QEMU_MACHINE   =
    QEMU_CPU       =
    QEMU_PFLASH    = -drive if=pflash,format=raw,readonly=on,file=$(OVMF_FD) \
                     -drive if=pflash,format=raw,file=$(OVMF_VARS)
    QEMU_EXTRA     =
    CROSS_PREFIX   ?= x86_64-linux-gnu-
    OVMF_FD        ?= /usr/share/OVMF/OVMF_CODE.fd
    OVMF_VARS      ?= /usr/share/OVMF/OVMF_VARS.fd

else ifeq ($(ARCH),aarch64)
    ARCH_CFLAGS    = -mstrict-align
    EFI_BOOT_NAME  = BOOTAA64.EFI
    QEMU_SYSTEM    = qemu-system-aarch64
    QEMU_MACHINE   = -M virt
    QEMU_CPU       = -cpu cortex-a72
    QEMU_PFLASH    = -drive if=pflash,format=raw,readonly=on,file=$(OVMF_FD) \
                     -drive if=pflash,format=raw,file=$(OVMF_VARS)
    QEMU_EXTRA     =
    CROSS_PREFIX   ?= aarch64-linux-gnu-
    OVMF_FD        ?= /usr/share/AAVMF/AAVMF_CODE.fd
    OVMF_VARS      ?= /usr/share/AAVMF/AAVMF_VARS.fd

else ifeq ($(ARCH),riscv64)
    ARCH_CFLAGS    = -mno-relax -march=rv64gc -mabi=lp64d
    EFI_BOOT_NAME  = BOOTRISCV64.EFI
    QEMU_SYSTEM    = qemu-system-riscv64
    QEMU_MACHINE   = -M virt
    QEMU_CPU       =
    QEMU_PFLASH    = -drive if=pflash,format=raw,readonly=on,file=$(OVMF_FD) \
                     -drive if=pflash,format=raw,file=$(OVMF_VARS)
    QEMU_EXTRA     =
    CROSS_PREFIX   ?= riscv64-linux-gnu-
    OVMF_FD        ?= /usr/share/qemu/edk2-riscv-code.fd
    OVMF_VARS      ?= /usr/share/qemu/edk2-riscv-vars.fd

else ifeq ($(ARCH),loongarch64)
    ARCH_CFLAGS    = -march=loongarch64 -mabi=lp64d
    EFI_BOOT_NAME  = BOOTLOONGARCH64.EFI
    QEMU_SYSTEM    = qemu-system-loongarch64
    QEMU_MACHINE   = -M virt
    QEMU_CPU       =
    QEMU_PFLASH    = -drive if=pflash,format=raw,readonly=on,file=$(OVMF_FD)
    QEMU_EXTRA     =
    CROSS_PREFIX   ?= loongarch64-linux-gnu-
    OVMF_FD        ?= /usr/share/qemu/edk2-loongarch64-code.fd
    OVMF_VARS      ?=

else ifeq ($(ARCH),mips64el)
    ARCH_CFLAGS    = -march=mips64r2 -mabi=64 -mel
    EFI_BOOT_NAME  = BOOTMIPS64EL.EFI
    QEMU_SYSTEM    = qemu-system-mips64el
    QEMU_MACHINE   = -M malta
    QEMU_CPU       =
    QEMU_PFLASH    =
    QEMU_EXTRA     = -kernel $(OVMF_FD)
    CROSS_PREFIX   ?= mips64el-linux-gnu-
    OVMF_FD        ?= /usr/share/qemu/edk2-mips64el-code.fd
    OVMF_VARS      ?=

else
    $(error Unsupported ARCH=$(ARCH). Supported: x86_64 aarch64 riscv64 loongarch64 mips64el)
endif

# ──────────────────────────────────────────────
# Toolchain
# ──────────────────────────────────────────────

# When cross-compiling, set CROSS_COMPILE=1 to use prefixed tools
ifdef CROSS_COMPILE
    CC		= $(CROSS_PREFIX)gcc
    LD		= $(CROSS_PREFIX)ld
    OBJCOPY		= $(CROSS_PREFIX)objcopy
else
    CC		?= gcc
    LD		?= ld
    OBJCOPY		?= objcopy
endif

# gnu-efi paths (adjust for your system)
GNUEFI_INC	?= /usr/include/efi
GNUEFI_LIB	?= /usr/lib
GNUEFI_CRT	?= $(GNUEFI_LIB)/crt0-efi-$(ARCH).o
GNUEFI_LDS	?= $(GNUEFI_LIB)/elf_$(ARCH)_efi.lds

# ──────────────────────────────────────────────
# Compiler / Linker flags
# ──────────────────────────────────────────────

CFLAGS		= -Wall -Wextra -Werror -std=gnu11 \
		  -ffreestanding -fno-stack-protector \
		  -fno-strict-aliasing -fshort-wchar \
		  $(ARCH_CFLAGS) \
		  -DEFI_FUNCTION_WRAPPER \
		  -DVD_ARCH_$(shell echo $(ARCH) | tr 'a-z' 'A-Z') \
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

# ──────────────────────────────────────────────
# Source files
# ──────────────────────────────────────────────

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

# ──────────────────────────────────────────────
# Targets
# ──────────────────────────────────────────────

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
	@echo "==> Running QEMU integration tests (ARCH=$(ARCH))..."
	ARCH=$(ARCH) ./scripts/tests.sh qemu

# Run all tests
test: test-unit
	@echo ""
	@echo "==> All tests completed."

# ──────────────────────────────────────────────
# QEMU testing
# ──────────────────────────────────────────────

TEST_IMG	?= test/disk.img

run: all
	@mkdir -p test/esp/EFI/BOOT
	@cp $(BUILDDIR)/$(TARGET) test/esp/EFI/BOOT/$(EFI_BOOT_NAME)
	$(QEMU_SYSTEM) \
		$(QEMU_MACHINE) $(QEMU_CPU) \
		$(QEMU_PFLASH) \
		-drive format=raw,file=fat:rw:test/esp \
		-net none \
		-serial stdio \
		-m 512M \
		$(QEMU_EXTRA)

# ──────────────────────────────────────────────
# Install / Uninstall
# ──────────────────────────────────────────────

install-tools:
	@echo "==> Installing vdboot tools to $(BINDIR)..."
	install -d $(DESTDIR)$(BINDIR)
	install -m 755 tools/vdboot-mkconfig $(DESTDIR)$(BINDIR)/
	install -m 755 tools/vdboot-install $(DESTDIR)$(BINDIR)/
	install -m 755 tools/vdboot-probe $(DESTDIR)$(BINDIR)/
	@echo "==> Tools installed."

install: all install-tools
	@echo "==> Installing vdboot.efi to $(LIBDIR)..."
	install -d $(DESTDIR)$(LIBDIR)
	install -m 644 $(BUILDDIR)/$(TARGET) $(DESTDIR)$(LIBDIR)/
	@echo "==> Installation complete."
	@echo "    Run 'sudo vdboot-install' to deploy to your ESP."

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/vdboot-mkconfig
	rm -f $(DESTDIR)$(BINDIR)/vdboot-install
	rm -f $(DESTDIR)$(BINDIR)/vdboot-probe
	rm -rf $(DESTDIR)$(LIBDIR)
	@echo "==> vdboot uninstalled."

# ──────────────────────────────────────────────
# Help
# ──────────────────────────────────────────────

help:
	@echo "vdboot - Virtual Disk Boot Loader"
	@echo ""
	@echo "Supported architectures:"
	@echo "  x86_64        Intel/AMD 64-bit (default)"
	@echo "  aarch64       ARM 64-bit (ARMv8-A)"
	@echo "  riscv64       RISC-V 64-bit (RV64GC)"
	@echo "  loongarch64   LoongArch 64-bit"
	@echo "  mips64el      MIPS 64-bit little-endian (experimental)"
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
	@echo "  ARCH=...          Target architecture (default: x86_64)"
	@echo "  CROSS_COMPILE=1   Use cross-compilation toolchain"
	@echo "  DEBUG=1           Build with debug symbols"
	@echo "  PREFIX=...        Install prefix (default: /usr/local)"
	@echo ""
	@echo "Examples:"
	@echo "  make                                  Build for x86_64"
	@echo "  make ARCH=aarch64 CROSS_COMPILE=1     Cross-build for AArch64"
	@echo "  make ARCH=riscv64 CROSS_COMPILE=1     Cross-build for RISC-V 64"
	@echo "  make ARCH=loongarch64 CROSS_COMPILE=1 Cross-build for LoongArch64"
	@echo "  make ARCH=aarch64 run                 Build and test AArch64 in QEMU"
