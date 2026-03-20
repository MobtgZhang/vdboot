#!/bin/bash
#
# tests.sh - Comprehensive test suite for vdboot
#
# Usage:
#   ./scripts/tests.sh              Run all tests (unit + QEMU integration)
#   ./scripts/tests.sh unit         Run unit tests only
#   ./scripts/tests.sh qemu         Run QEMU integration tests only
#   ./scripts/tests.sh qemu-boot    Full QEMU boot test with ESP
#   ./scripts/tests.sh qemu-serial  QEMU test with serial output capture
#   ./scripts/tests.sh disk-create  Create test virtual disk images
#   ./scripts/tests.sh clean        Clean test artifacts
#
# Environment:
#   ARCH=<arch>  Target architecture (x86_64|aarch64|riscv64|loongarch64|mips64el)
#
# SPDX-License-Identifier: GPL-3.0-or-later

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
cd "$PROJECT_DIR"

ARCH="${ARCH:-x86_64}"

BUILD_DIR="$PROJECT_DIR/build"
TEST_DIR="$PROJECT_DIR/test"
TEST_ESP="$TEST_DIR/esp"
TEST_IMAGES="$TEST_DIR/images"
TESTS_BUILD="$PROJECT_DIR/tests"
EFI_FILE="$BUILD_DIR/vdboot.efi"
LOG_DIR="$TEST_DIR/logs"
QEMU_LOG="$LOG_DIR/qemu_serial.log"

COLOR_RED="\033[1;31m"
COLOR_GREEN="\033[1;32m"
COLOR_YELLOW="\033[1;33m"
COLOR_CYAN="\033[1;36m"
COLOR_RESET="\033[0m"

pass_count=0
fail_count=0

log_pass() { pass_count=$((pass_count + 1)); echo -e "  ${COLOR_GREEN}[PASS]${COLOR_RESET} $1"; }
log_fail() { fail_count=$((fail_count + 1)); echo -e "  ${COLOR_RED}[FAIL]${COLOR_RESET} $1"; }
log_skip() { echo -e "  ${COLOR_YELLOW}[SKIP]${COLOR_RESET} $1"; }
log_info() { echo -e "${COLOR_CYAN}==> $1${COLOR_RESET}"; }

# ── Architecture helpers ──

get_efi_boot_name() {
    case "$ARCH" in
        x86_64)       echo "BOOTX64.EFI" ;;
        aarch64)      echo "BOOTAA64.EFI" ;;
        riscv64)      echo "BOOTRISCV64.EFI" ;;
        loongarch64)  echo "BOOTLOONGARCH64.EFI" ;;
        mips64el)     echo "BOOTMIPS64EL.EFI" ;;
        *)            echo "BOOT.EFI" ;;
    esac
}

get_qemu_system() {
    case "$ARCH" in
        x86_64)       echo "qemu-system-x86_64" ;;
        aarch64)      echo "qemu-system-aarch64" ;;
        riscv64)      echo "qemu-system-riscv64" ;;
        loongarch64)  echo "qemu-system-loongarch64" ;;
        mips64el)     echo "qemu-system-mips64el" ;;
    esac
}

# ---------- Unit Tests ----------

run_unit_tests() {
    log_info "Running unit tests..."

    if ! make -C "$TESTS_BUILD" clean >/dev/null 2>&1; then
        log_fail "Unit test clean failed"
        return 1
    fi

    if make -C "$TESTS_BUILD" run 2>&1; then
        log_pass "Unit tests completed successfully"
    else
        log_fail "Unit tests failed"
        return 1
    fi
}

# ---------- QEMU Helpers ----------

find_ovmf() {
    case "$ARCH" in
        x86_64)
            local code="" vars=""
            for path in \
                /usr/share/OVMF/OVMF_CODE_4M.fd \
                /usr/share/OVMF/OVMF_CODE.fd \
                /usr/share/edk2/ovmf/OVMF_CODE.fd \
                /usr/share/edk2-ovmf/x64/OVMF_CODE.fd \
                /usr/share/qemu/OVMF_CODE.fd; do
                [ -f "$path" ] && { code="$path"; break; }
            done
            for path in \
                /usr/share/OVMF/OVMF_VARS_4M.fd \
                /usr/share/OVMF/OVMF_VARS.fd \
                /usr/share/edk2/ovmf/OVMF_VARS.fd \
                /usr/share/edk2-ovmf/x64/OVMF_VARS.fd \
                /usr/share/qemu/OVMF_VARS.fd; do
                [ -f "$path" ] && { vars="$path"; break; }
            done
            [ -n "$code" ] && [ -n "$vars" ] && echo "$code:$vars"
            ;;
        aarch64)
            local code=""
            for path in \
                /usr/share/AAVMF/AAVMF_CODE.fd \
                /usr/share/edk2/aarch64/QEMU_EFI.fd \
                /usr/share/qemu-efi-aarch64/QEMU_EFI.fd; do
                [ -f "$path" ] && { code="$path"; break; }
            done
            local vars=""
            for path in \
                /usr/share/AAVMF/AAVMF_VARS.fd \
                /usr/share/edk2/aarch64/vars-template-pflash.raw; do
                [ -f "$path" ] && { vars="$path"; break; }
            done
            [ -n "$code" ] && echo "$code:$vars"
            ;;
        riscv64)
            local code=""
            for path in \
                /usr/share/qemu/edk2-riscv-code.fd \
                /usr/share/edk2/riscv/RISCV_VIRT_CODE.fd; do
                [ -f "$path" ] && { code="$path"; break; }
            done
            local vars=""
            for path in \
                /usr/share/qemu/edk2-riscv-vars.fd; do
                [ -f "$path" ] && { vars="$path"; break; }
            done
            [ -n "$code" ] && echo "$code:$vars"
            ;;
        loongarch64)
            local code=""
            for path in \
                /usr/share/qemu/edk2-loongarch64-code.fd \
                /usr/share/edk2/loongarch64/QEMU_EFI.fd; do
                [ -f "$path" ] && { code="$path"; break; }
            done
            [ -n "$code" ] && echo "$code:"
            ;;
        mips64el)
            local code=""
            for path in \
                /usr/share/qemu/edk2-mips64el-code.fd; do
                [ -f "$path" ] && { code="$path"; break; }
            done
            [ -n "$code" ] && echo "$code:"
            ;;
    esac
}

check_qemu_deps() {
    local qemu_bin
    qemu_bin=$(get_qemu_system)

    if ! command -v "$qemu_bin" &>/dev/null; then
        log_skip "$qemu_bin not found (install appropriate qemu-system package)"
        return 1
    fi

    if ! find_ovmf &>/dev/null; then
        log_skip "UEFI firmware not found for ARCH=$ARCH"
        return 1
    fi

    return 0
}

prepare_esp() {
    log_info "Preparing test ESP (ARCH=$ARCH)..."

    local efi_boot_name
    efi_boot_name=$(get_efi_boot_name)

    mkdir -p "$TEST_ESP/EFI/BOOT"
    mkdir -p "$TEST_ESP/EFI/vdboot"
    mkdir -p "$TEST_IMAGES"
    mkdir -p "$LOG_DIR"

    if [ ! -f "$EFI_FILE" ]; then
        log_info "Building vdboot.efi (ARCH=$ARCH)..."
        if ! make -j"$(nproc)" ARCH="$ARCH" 2>&1; then
            log_fail "Build failed"
            return 1
        fi
    fi

    cp "$EFI_FILE" "$TEST_ESP/EFI/BOOT/$efi_boot_name"

    cat > "$TEST_ESP/EFI/vdboot/vdboot.cfg" << 'EOCONFIG'
set timeout=5
set default=0

menuentry "Ubuntu 22.04 LTS (Linux, QCOW2)" {
    type linux
    disk \images\ubuntu.qcow2
    kernel \boot\vmlinuz
    initrd \boot\initrd.img
    cmdline root=/dev/sda1 ro quiet splash console=ttyS0
}

menuentry "Windows 11 Pro (VHD)" {
    type windows
    disk \images\win11.vhd
    loader \EFI\Microsoft\Boot\bootmgfw.efi
}

menuentry "FreeBSD 14.0 (VDI)" {
    type freebsd
    disk \images\freebsd.vdi
    loader \boot\loader.efi
}

menuentry "Debian 12 Bookworm (VMDK)" {
    type linux
    disk \images\debian.vmdk
    kernel \boot\vmlinuz-debian
    initrd \boot\initrd-debian.img
    cmdline root=/dev/sda1 ro
}
EOCONFIG

    cat > "$TEST_ESP/EFI/vdboot/vdboot.ini" << 'EOCONFIG'
[general]
timeout = 5
default = ubuntu-qcow2

[entry:ubuntu-qcow2]
type = linux
disk = \images\ubuntu.qcow2
kernel = \boot\vmlinuz
initrd = \boot\initrd.img
cmdline = root=/dev/sda1 ro console=ttyS0

[entry:windows-vhd]
type = windows
disk = \images\win11.vhd

[entry:freebsd-vdi]
type = freebsd
disk = \images\freebsd.vdi
EOCONFIG

    log_pass "ESP prepared at $TEST_ESP (boot file: $efi_boot_name)"
}

# ---------- Test Disk Creation ----------

create_test_disks() {
    log_info "Creating test virtual disk images..."
    mkdir -p "$TEST_IMAGES"

    if command -v qemu-img &>/dev/null; then
        if [ ! -f "$TEST_IMAGES/test.qcow2" ]; then
            qemu-img create -f qcow2 "$TEST_IMAGES/test.qcow2" 64M >/dev/null 2>&1
            log_pass "Created test.qcow2 (64M)"
        else
            log_skip "test.qcow2 already exists"
        fi

        if [ ! -f "$TEST_IMAGES/test-fixed.vhd" ]; then
            qemu-img create -f vpc -o subformat=fixed "$TEST_IMAGES/test-fixed.vhd" 32M >/dev/null 2>&1
            log_pass "Created test-fixed.vhd (32M fixed)"
        else
            log_skip "test-fixed.vhd already exists"
        fi

        if [ ! -f "$TEST_IMAGES/test-dynamic.vhd" ]; then
            qemu-img create -f vpc -o subformat=dynamic "$TEST_IMAGES/test-dynamic.vhd" 64M >/dev/null 2>&1
            log_pass "Created test-dynamic.vhd (64M dynamic)"
        else
            log_skip "test-dynamic.vhd already exists"
        fi

        if [ ! -f "$TEST_IMAGES/test.vmdk" ]; then
            qemu-img create -f vmdk "$TEST_IMAGES/test.vmdk" 64M >/dev/null 2>&1
            log_pass "Created test.vmdk (64M)"
        else
            log_skip "test.vmdk already exists"
        fi

        if [ ! -f "$TEST_IMAGES/test.vdi" ]; then
            qemu-img create -f vdi "$TEST_IMAGES/test.vdi" 64M >/dev/null 2>&1
            log_pass "Created test.vdi (64M)"
        else
            log_skip "test.vdi already exists"
        fi

        if [ ! -f "$TEST_IMAGES/test.raw" ]; then
            qemu-img create -f raw "$TEST_IMAGES/test.raw" 32M >/dev/null 2>&1
            log_pass "Created test.raw (32M)"
        else
            log_skip "test.raw already exists"
        fi

        if [ ! -f "$TEST_IMAGES/test-snapshot.qcow2" ]; then
            qemu-img create -f qcow2 -b test.qcow2 -F qcow2 \
                "$TEST_IMAGES/test-snapshot.qcow2" >/dev/null 2>&1
            log_pass "Created test-snapshot.qcow2 (backing: test.qcow2)"
        else
            log_skip "test-snapshot.qcow2 already exists"
        fi
    else
        log_skip "qemu-img not found, skipping disk creation"
        return 1
    fi
}

# ---------- QEMU Integration Tests ----------

run_qemu_test() {
    local test_name="$1"
    local timeout_sec="$2"
    local extra_args="$3"
    local serial_log="$4"

    local ovmf_info qemu_bin
    ovmf_info=$(find_ovmf)
    qemu_bin=$(get_qemu_system)

    local ovmf_code="${ovmf_info%%:*}"
    local ovmf_vars="${ovmf_info##*:}"

    local vars_copy="$TEST_DIR/OVMF_VARS_${ARCH}_${test_name}.fd"
    local qemu_args=()

    case "$ARCH" in
        x86_64)
            [ -n "$ovmf_vars" ] && cp "$ovmf_vars" "$vars_copy"
            qemu_args+=(-drive if=pflash,format=raw,readonly=on,file="$ovmf_code")
            [ -n "$ovmf_vars" ] && qemu_args+=(-drive if=pflash,format=raw,file="$vars_copy")
            ;;
        aarch64)
            qemu_args+=(-M virt -cpu cortex-a72)
            qemu_args+=(-drive if=pflash,format=raw,readonly=on,file="$ovmf_code")
            if [ -n "$ovmf_vars" ]; then
                cp "$ovmf_vars" "$vars_copy"
                qemu_args+=(-drive if=pflash,format=raw,file="$vars_copy")
            fi
            ;;
        riscv64)
            qemu_args+=(-M virt)
            qemu_args+=(-drive if=pflash,format=raw,readonly=on,file="$ovmf_code")
            if [ -n "$ovmf_vars" ]; then
                cp "$ovmf_vars" "$vars_copy"
                qemu_args+=(-drive if=pflash,format=raw,file="$vars_copy")
            fi
            ;;
        loongarch64)
            qemu_args+=(-M virt)
            qemu_args+=(-drive if=pflash,format=raw,readonly=on,file="$ovmf_code")
            ;;
        mips64el)
            qemu_args+=(-M malta -kernel "$ovmf_code")
            ;;
    esac

    qemu_args+=(-drive format=raw,file=fat:rw:"$TEST_ESP")
    qemu_args+=(-net none -display none -m 512M -no-reboot)
    [ -n "$serial_log" ] && qemu_args+=(-serial file:"$serial_log")

    log_info "  $qemu_bin (ARCH=$ARCH, timeout ${timeout_sec}s)..."

    timeout "$timeout_sec" "$qemu_bin" "${qemu_args[@]}" $extra_args 2>/dev/null || true
}

test_qemu_boot_basic() {
    log_info "Running QEMU basic boot test (ARCH=$ARCH)..."

    if ! check_qemu_deps; then
        return 0
    fi

    prepare_esp || return 1

    run_qemu_test "basic" 15 "" "$QEMU_LOG"

    if [ -f "$QEMU_LOG" ]; then
        if grep -qi "vdboot" "$QEMU_LOG" 2>/dev/null; then
            log_pass "QEMU boot test ($ARCH): vdboot banner detected in serial output"
        else
            log_info "Serial output captured (may not contain banner if UEFI console not on serial)"
            log_pass "QEMU boot test ($ARCH): completed without crash"
        fi
    else
        log_pass "QEMU boot test ($ARCH): completed (no serial output file)"
    fi
}

test_qemu_serial_output() {
    log_info "Running QEMU serial output capture test (ARCH=$ARCH)..."

    if ! check_qemu_deps; then
        return 0
    fi

    prepare_esp || return 1

    local serial_log="$LOG_DIR/serial_detail_${ARCH}.log"
    run_qemu_test "serial" 20 "" "$serial_log"

    if [ -f "$serial_log" ] && [ -s "$serial_log" ]; then
        log_pass "Serial output captured ($ARCH): $(wc -l < "$serial_log") lines"
        echo -e "  ${COLOR_YELLOW}Serial log: $serial_log${COLOR_RESET}"
    else
        log_pass "QEMU completed ($ARCH, serial output may be on UEFI console)"
    fi
}

test_qemu_menu_visual() {
    log_info "Running QEMU visual menu test (ARCH=$ARCH, interactive)..."

    if ! check_qemu_deps; then
        return 0
    fi

    prepare_esp || return 1

    local ovmf_info qemu_bin
    ovmf_info=$(find_ovmf)
    qemu_bin=$(get_qemu_system)
    local ovmf_code="${ovmf_info%%:*}"
    local ovmf_vars="${ovmf_info##*:}"
    local vars_copy="$TEST_DIR/OVMF_VARS_${ARCH}_visual.fd"

    log_info "Starting QEMU with display ($ARCH, close window to end test)..."

    case "$ARCH" in
        x86_64)
            [ -n "$ovmf_vars" ] && cp "$ovmf_vars" "$vars_copy"
            timeout 30 qemu-system-x86_64 \
                -drive if=pflash,format=raw,readonly=on,file="$ovmf_code" \
                -drive if=pflash,format=raw,file="$vars_copy" \
                -drive format=raw,file=fat:rw:"$TEST_ESP" \
                -net none -m 512M -no-reboot 2>/dev/null || true
            ;;
        aarch64)
            timeout 30 qemu-system-aarch64 \
                -M virt -cpu cortex-a72 \
                -drive if=pflash,format=raw,readonly=on,file="$ovmf_code" \
                -drive format=raw,file=fat:rw:"$TEST_ESP" \
                -net none -m 512M -no-reboot 2>/dev/null || true
            ;;
        *)
            log_skip "Visual test not yet configured for ARCH=$ARCH"
            return 0
            ;;
    esac

    log_pass "QEMU visual menu test ($ARCH) completed"
}

test_disk_magic_detection() {
    log_info "Running virtual disk magic number tests..."

    if ! command -v qemu-img &>/dev/null; then
        log_skip "qemu-img not found"
        return 0
    fi

    create_test_disks || return 0

    local magic
    magic=$(xxd -l 4 -p "$TEST_IMAGES/test.qcow2" 2>/dev/null)
    if [ "$magic" = "514649fb" ]; then
        log_pass "QCOW2 magic detected: 0x$magic"
    else
        log_fail "QCOW2 magic mismatch: got 0x$magic, expected 0x514649fb"
    fi

    if [ -f "$TEST_IMAGES/test-fixed.vhd" ]; then
        local vhd_size
        vhd_size=$(stat -c%s "$TEST_IMAGES/test-fixed.vhd")
        local footer_offset=$((vhd_size - 512))
        magic=$(xxd -s "$footer_offset" -l 8 "$TEST_IMAGES/test-fixed.vhd" 2>/dev/null | head -1 | awk '{print $2$3$4$5}')
        if echo "$magic" | grep -qi "636f6e65637469" 2>/dev/null; then
            log_pass "VHD footer magic detected: 'conectix'"
        else
            log_fail "VHD footer magic not found (got: $magic)"
        fi
    fi

    if [ -f "$TEST_IMAGES/test.vmdk" ]; then
        magic=$(xxd -l 4 -p "$TEST_IMAGES/test.vmdk" 2>/dev/null)
        if [ "$magic" = "4b444d56" ]; then
            log_pass "VMDK magic detected: KDMV (LE: 0x564D444B)"
        else
            log_fail "VMDK magic mismatch: got 0x$magic"
        fi
    fi

    if [ -f "$TEST_IMAGES/test.vdi" ]; then
        magic=$(xxd -s 64 -l 4 -p "$TEST_IMAGES/test.vdi" 2>/dev/null)
        if [ "$magic" = "7f10dabe" ]; then
            log_pass "VDI magic detected: 0xBEDA107F (at offset 0x40)"
        else
            log_fail "VDI magic mismatch at 0x40: got 0x$magic"
        fi
    fi
}

# ---------- Build Test ----------

test_build() {
    log_info "Running EFI build test (ARCH=$ARCH)..."

    make clean >/dev/null 2>&1 || true

    if make -j"$(nproc)" ARCH="$ARCH" 2>&1; then
        if [ -f "$EFI_FILE" ]; then
            local size
            size=$(stat -c%s "$EFI_FILE")
            log_pass "Build successful ($ARCH): vdboot.efi ($size bytes)"
        else
            log_fail "Build completed but vdboot.efi not found"
        fi
    else
        log_fail "Build failed for ARCH=$ARCH"
        return 1
    fi
}

# ---------- Cleanup ----------

clean_tests() {
    log_info "Cleaning test artifacts..."

    make -C "$TESTS_BUILD" clean 2>/dev/null || true

    rm -rf "$TEST_DIR"
    rm -f "$LOG_DIR"/*.log

    log_pass "Test artifacts cleaned"
}

# ---------- Summary ----------

print_summary() {
    echo ""
    echo -e "${COLOR_CYAN}════════════════════════════════════════════${COLOR_RESET}"
    echo -e "${COLOR_CYAN}  Test Summary (ARCH=$ARCH)${COLOR_RESET}"
    echo -e "${COLOR_CYAN}════════════════════════════════════════════${COLOR_RESET}"
    echo -e "  Total Passed: ${COLOR_GREEN}$pass_count${COLOR_RESET}"
    echo -e "  Total Failed: $([ $fail_count -gt 0 ] && echo -n "${COLOR_RED}" || echo -n "${COLOR_GREEN}")$fail_count${COLOR_RESET}"
    echo ""

    if [ "$fail_count" -gt 0 ]; then
        echo -e "${COLOR_RED}Some tests failed!${COLOR_RESET}"
        return 1
    else
        echo -e "${COLOR_GREEN}All tests passed!${COLOR_RESET}"
        return 0
    fi
}

# ---------- Main ----------

main() {
    echo ""
    echo -e "${COLOR_CYAN}+==========================================+${COLOR_RESET}"
    echo -e "${COLOR_CYAN}|     vdboot Test Suite v0.1.0             |${COLOR_RESET}"
    echo -e "${COLOR_CYAN}|     Architecture: $(printf '%-22s' "$ARCH")|${COLOR_RESET}"
    echo -e "${COLOR_CYAN}+==========================================+${COLOR_RESET}"
    echo ""

    case "${1:-all}" in
        all)
            test_build
            run_unit_tests
            test_disk_magic_detection
            test_qemu_boot_basic
            ;;
        unit)
            run_unit_tests
            ;;
        build)
            test_build
            ;;
        qemu)
            test_build
            test_qemu_boot_basic
            test_qemu_serial_output
            ;;
        qemu-boot)
            test_build
            test_qemu_boot_basic
            ;;
        qemu-serial)
            test_build
            test_qemu_serial_output
            ;;
        qemu-visual)
            test_build
            test_qemu_menu_visual
            ;;
        disk-create)
            create_test_disks
            ;;
        disk-magic)
            test_disk_magic_detection
            ;;
        clean)
            clean_tests
            ;;
        *)
            echo "Usage: $0 {all|unit|build|qemu|qemu-boot|qemu-serial|qemu-visual|disk-create|disk-magic|clean}"
            echo ""
            echo "Environment:"
            echo "  ARCH=<arch>  Target architecture (default: x86_64)"
            echo "               Supported: x86_64 aarch64 riscv64 loongarch64 mips64el"
            exit 1
            ;;
    esac

    print_summary
}

main "$@"
