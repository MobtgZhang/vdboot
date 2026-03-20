#!/bin/bash
#
# qemu-test.sh - Launch QEMU with OVMF for testing vdboot
#
# This script creates a temporary FAT ESP image and boots it
# with OVMF firmware in QEMU.

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_DIR/build"
TEST_DIR="$PROJECT_DIR/test"

EFI_FILE="$BUILD_DIR/vdboot.efi"

# Find OVMF firmware
OVMF_CODE=""
OVMF_VARS=""

for path in \
    /usr/share/OVMF/OVMF_CODE.fd \
    /usr/share/edk2/ovmf/OVMF_CODE.fd \
    /usr/share/edk2-ovmf/x64/OVMF_CODE.fd \
    /usr/share/qemu/OVMF_CODE.fd; do
    if [ -f "$path" ]; then
        OVMF_CODE="$path"
        break
    fi
done

for path in \
    /usr/share/OVMF/OVMF_VARS.fd \
    /usr/share/edk2/ovmf/OVMF_VARS.fd \
    /usr/share/edk2-ovmf/x64/OVMF_VARS.fd \
    /usr/share/qemu/OVMF_VARS.fd; do
    if [ -f "$path" ]; then
        OVMF_VARS="$path"
        break
    fi
done

if [ -z "$OVMF_CODE" ] || [ -z "$OVMF_VARS" ]; then
    echo "Error: OVMF firmware not found"
    echo "Install with: sudo apt install ovmf"
    exit 1
fi

if [ ! -f "$EFI_FILE" ]; then
    echo "Error: $EFI_FILE not found. Run 'make' first."
    exit 1
fi

# Set up ESP directory
mkdir -p "$TEST_DIR/esp/EFI/BOOT"
cp "$EFI_FILE" "$TEST_DIR/esp/EFI/BOOT/BOOTX64.EFI"

# Copy OVMF vars to a writable location
VARS_COPY="$TEST_DIR/OVMF_VARS.fd"
cp "$OVMF_VARS" "$VARS_COPY"

echo "==> Starting QEMU with vdboot..."
echo "    OVMF: $OVMF_CODE"
echo "    EFI:  $EFI_FILE"
echo ""

qemu-system-x86_64 \
    -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
    -drive if=pflash,format=raw,file="$VARS_COPY" \
    -drive format=raw,file=fat:rw:"$TEST_DIR/esp" \
    -net none \
    -serial stdio \
    -m 512M \
    -monitor telnet:127.0.0.1:55555,server,nowait \
    "$@"
