# vdboot - Virtual Disk Boot Loader
# Legacy C implementation
#
# Supported architectures: x86_64, aarch64, riscv64, loongarch64, mips64el

ARCH		?= x86_64
TARGET		= vdboot.efi

# ──────────────────────────────────────────────
# Architecture-specific configuration
# ──────────────────────────────────────────────

ifeq ($(ARCH),x86_64)
    ARCH_CFLAGS    = -mno-red-zone -maccumulate-outgoing-args
    EFI_OBJCOPY    = --output-target=pei-x86-64 --subsystem=efi-app
    CROSS_PREFIX   ?= x86_64-linux-gnu-

else ifeq ($(ARCH),aarch64)
    ARCH_CFLAGS    = -mstrict-align
    CROSS_PREFIX   ?= aarch64-linux-gnu-

else ifeq ($(ARCH),riscv64)
    ARCH_CFLAGS    = -mno-relax -march=rv64gc -mabi=lp64d
    CROSS_PREFIX   ?= riscv64-linux-gnu-

else ifeq ($(ARCH),loongarch64)
    ARCH_CFLAGS    = -march=loongarch64 -mabi=lp64d
    CROSS_PREFIX   ?= loongarch64-linux-gnu-

else ifeq ($(ARCH),mips64el)
    ARCH_CFLAGS    = -march=mips64r2 -mabi=64 -mel
    CROSS_PREFIX   ?= mips64el-linux-gnu-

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
EFI_OBJCOPY	?= --target=efi-app-$(ARCH)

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
BUILDDIR	= build/legacy

# Targets
# ──────────────────────────────────────────────

.PHONY: all clean dirs test-unit

all: $(BUILDDIR)/$(TARGET)

dirs:
	@mkdir -p $(BUILDDIR)

$(BUILDDIR)/vdboot.so: $(ALL_OBJ) | dirs
	$(LD) $(LDFLAGS) $(GNUEFI_CRT) $^ -o $@ -lefi -lgnuefi

$(BUILDDIR)/$(TARGET): $(BUILDDIR)/vdboot.so
	$(OBJCOPY) -j .text -j .sdata -j .data -j .dynamic \
		-j .dynsym -j .rel -j .rela -j .reloc \
		$(EFI_OBJCOPY) $< $@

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

