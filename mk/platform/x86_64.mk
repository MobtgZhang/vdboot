GRUB_TARGET := x86_64-efi
EFI_BOOT_NAME := BOOTX64.EFI
PLATFORM_GRUB_MODULES := serial terminal halt
QEMU_SYSTEM ?= qemu-system-x86_64
QEMU_FIRMWARE ?= $(firstword $(wildcard /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd /usr/share/edk2/ovmf/OVMF_CODE.fd))
QEMU_VARS ?= $(subst CODE,VARS,$(QEMU_FIRMWARE))
PLATFORM_QEMU_TEST := tests/grub_qemu_x86_64.py
