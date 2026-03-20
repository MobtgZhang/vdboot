#!/bin/bash
#
# qemu-test.sh - Launch QEMU with UEFI firmware for testing vdboot
#
# Supports multiple architectures via the ARCH environment variable.
#
# Usage:
#   ./scripts/qemu-test.sh                 Test x86_64 (default)
#   ARCH=aarch64 ./scripts/qemu-test.sh    Test AArch64
#   ARCH=riscv64 ./scripts/qemu-test.sh    Test RISC-V 64
#
# Environment:
#   ARCH     Target architecture (x86_64|aarch64|riscv64|loongarch64|mips64el)

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_DIR/build"
TEST_DIR="$PROJECT_DIR/test"

ARCH="${ARCH:-x86_64}"
EFI_FILE="$BUILD_DIR/vdboot.efi"

# ── Architecture-specific EFI boot filename ──

get_efi_boot_name() {
    case "$1" in
        x86_64)       echo "BOOTX64.EFI" ;;
        aarch64)      echo "BOOTAA64.EFI" ;;
        riscv64)      echo "BOOTRISCV64.EFI" ;;
        loongarch64)  echo "BOOTLOONGARCH64.EFI" ;;
        mips64el)     echo "BOOTMIPS64EL.EFI" ;;
        *)            echo "BOOT.EFI" ;;
    esac
}

# ── Find UEFI firmware for each architecture ──

find_firmware_x86_64() {
    local code="" vars=""
    for path in \
        /usr/share/OVMF/OVMF_CODE.fd \
        /usr/share/edk2/ovmf/OVMF_CODE.fd \
        /usr/share/edk2-ovmf/x64/OVMF_CODE.fd \
        /usr/share/qemu/OVMF_CODE.fd; do
        [ -f "$path" ] && { code="$path"; break; }
    done
    for path in \
        /usr/share/OVMF/OVMF_VARS.fd \
        /usr/share/edk2/ovmf/OVMF_VARS.fd \
        /usr/share/edk2-ovmf/x64/OVMF_VARS.fd \
        /usr/share/qemu/OVMF_VARS.fd; do
        [ -f "$path" ] && { vars="$path"; break; }
    done
    [ -n "$code" ] && [ -n "$vars" ] && echo "$code:$vars"
}

find_firmware_aarch64() {
    local code="" vars=""
    for path in \
        /usr/share/AAVMF/AAVMF_CODE.fd \
        /usr/share/edk2/aarch64/QEMU_EFI.fd \
        /usr/share/qemu-efi-aarch64/QEMU_EFI.fd \
        /usr/share/edk2-armvirt/aarch64/QEMU_EFI.fd; do
        [ -f "$path" ] && { code="$path"; break; }
    done
    for path in \
        /usr/share/AAVMF/AAVMF_VARS.fd \
        /usr/share/edk2/aarch64/vars-template-pflash.raw; do
        [ -f "$path" ] && { vars="$path"; break; }
    done
    if [ -n "$code" ]; then
        if [ -n "$vars" ]; then
            echo "$code:$vars"
        else
            echo "$code:"
        fi
    fi
}

find_firmware_riscv64() {
    local code=""
    for path in \
        /usr/share/qemu/edk2-riscv-code.fd \
        /usr/share/edk2/riscv/RISCV_VIRT_CODE.fd \
        /usr/share/qemu/opensbi-riscv64-generic-fw_dynamic.elf; do
        [ -f "$path" ] && { code="$path"; break; }
    done
    local vars=""
    for path in \
        /usr/share/qemu/edk2-riscv-vars.fd \
        /usr/share/edk2/riscv/RISCV_VIRT_VARS.fd; do
        [ -f "$path" ] && { vars="$path"; break; }
    done
    [ -n "$code" ] && echo "$code:$vars"
}

find_firmware_loongarch64() {
    local code=""
    for path in \
        /usr/share/qemu/edk2-loongarch64-code.fd \
        /usr/share/edk2/loongarch64/QEMU_EFI.fd; do
        [ -f "$path" ] && { code="$path"; break; }
    done
    [ -n "$code" ] && echo "$code:"
}

find_firmware_mips64el() {
    local code=""
    for path in \
        /usr/share/qemu/edk2-mips64el-code.fd; do
        [ -f "$path" ] && { code="$path"; break; }
    done
    [ -n "$code" ] && echo "$code:"
}

# ── Launch QEMU for each architecture ──

run_qemu_x86_64() {
    local fw_info="$1" vars_copy="$2"
    local fw_code="${fw_info%%:*}"
    local fw_vars="${fw_info##*:}"
    cp "$fw_vars" "$vars_copy"

    qemu-system-x86_64 \
        -drive if=pflash,format=raw,readonly=on,file="$fw_code" \
        -drive if=pflash,format=raw,file="$vars_copy" \
        -drive format=raw,file=fat:rw:"$TEST_DIR/esp" \
        -net none \
        -serial stdio \
        -m 512M \
        -monitor telnet:127.0.0.1:55555,server,nowait \
        "$@"
}

run_qemu_aarch64() {
    local fw_info="$1" vars_copy="$2"
    local fw_code="${fw_info%%:*}"
    local fw_vars="${fw_info##*:}"

    local pflash_args="-drive if=pflash,format=raw,readonly=on,file=$fw_code"
    if [ -n "$fw_vars" ]; then
        cp "$fw_vars" "$vars_copy"
        pflash_args="$pflash_args -drive if=pflash,format=raw,file=$vars_copy"
    fi

    qemu-system-aarch64 \
        -M virt -cpu cortex-a72 \
        $pflash_args \
        -drive format=raw,file=fat:rw:"$TEST_DIR/esp" \
        -net none \
        -serial stdio \
        -m 512M \
        "$@"
}

run_qemu_riscv64() {
    local fw_info="$1" vars_copy="$2"
    local fw_code="${fw_info%%:*}"
    local fw_vars="${fw_info##*:}"

    local pflash_args="-drive if=pflash,format=raw,readonly=on,file=$fw_code"
    if [ -n "$fw_vars" ]; then
        cp "$fw_vars" "$vars_copy"
        pflash_args="$pflash_args -drive if=pflash,format=raw,file=$vars_copy"
    fi

    qemu-system-riscv64 \
        -M virt \
        $pflash_args \
        -drive format=raw,file=fat:rw:"$TEST_DIR/esp" \
        -net none \
        -serial stdio \
        -m 512M \
        "$@"
}

run_qemu_loongarch64() {
    local fw_info="$1"
    local fw_code="${fw_info%%:*}"

    qemu-system-loongarch64 \
        -M virt \
        -drive if=pflash,format=raw,readonly=on,file="$fw_code" \
        -drive format=raw,file=fat:rw:"$TEST_DIR/esp" \
        -net none \
        -serial stdio \
        -m 512M \
        "$@"
}

run_qemu_mips64el() {
    local fw_info="$1"
    local fw_code="${fw_info%%:*}"

    qemu-system-mips64el \
        -M malta \
        -kernel "$fw_code" \
        -drive format=raw,file=fat:rw:"$TEST_DIR/esp" \
        -net none \
        -serial stdio \
        -m 512M \
        "$@"
}

# ── Main ──

fw_info=""
case "$ARCH" in
    x86_64)       fw_info=$(find_firmware_x86_64) ;;
    aarch64)      fw_info=$(find_firmware_aarch64) ;;
    riscv64)      fw_info=$(find_firmware_riscv64) ;;
    loongarch64)  fw_info=$(find_firmware_loongarch64) ;;
    mips64el)     fw_info=$(find_firmware_mips64el) ;;
    *)
        echo "Error: Unsupported ARCH=$ARCH"
        echo "Supported: x86_64 aarch64 riscv64 loongarch64 mips64el"
        exit 1
        ;;
esac

if [ -z "$fw_info" ]; then
    echo "Error: UEFI firmware not found for ARCH=$ARCH"
    echo "Install the appropriate firmware package for your distribution."
    exit 1
fi

if [ ! -f "$EFI_FILE" ]; then
    echo "Error: $EFI_FILE not found. Run 'make ARCH=$ARCH' first."
    exit 1
fi

EFI_BOOT_NAME=$(get_efi_boot_name "$ARCH")
mkdir -p "$TEST_DIR/esp/EFI/BOOT"
cp "$EFI_FILE" "$TEST_DIR/esp/EFI/BOOT/$EFI_BOOT_NAME"

VARS_COPY="$TEST_DIR/OVMF_VARS_${ARCH}.fd"

echo "==> Starting QEMU ($ARCH) with vdboot..."
echo "    Firmware: ${fw_info%%:*}"
echo "    EFI:      $EFI_FILE"
echo "    Boot as:  $EFI_BOOT_NAME"
echo ""

shift 2>/dev/null || true

case "$ARCH" in
    x86_64)       run_qemu_x86_64      "$fw_info" "$VARS_COPY" "$@" ;;
    aarch64)      run_qemu_aarch64     "$fw_info" "$VARS_COPY" "$@" ;;
    riscv64)      run_qemu_riscv64     "$fw_info" "$VARS_COPY" "$@" ;;
    loongarch64)  run_qemu_loongarch64 "$fw_info" "$@" ;;
    mips64el)     run_qemu_mips64el    "$fw_info" "$@" ;;
esac
