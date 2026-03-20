#!/bin/bash
#
# build.sh - Build helper script for vdboot
#
# Usage:
#   ./scripts/build.sh                          Build release (x86_64)
#   ./scripts/build.sh debug                    Build with debug symbols
#   ./scripts/build.sh clean                    Clean build artifacts
#   ./scripts/build.sh run                      Build and test in QEMU
#   ./scripts/build.sh setup [ARCH]             Install build dependencies
#   ./scripts/build.sh create-test-esp          Create test ESP structure
#
# Environment:
#   ARCH=<arch>  Target architecture (x86_64|aarch64|riscv64|loongarch64|mips64el)

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

ARCH="${ARCH:-x86_64}"

cd "$PROJECT_DIR"

install_deps_apt() {
    local arch="${1:-x86_64}"
    local packages=(build-essential gnu-efi mtools)

    case "$arch" in
        x86_64)
            packages+=(qemu-system-x86 ovmf)
            ;;
        aarch64)
            packages+=(qemu-system-arm qemu-efi-aarch64
                       gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu)
            ;;
        riscv64)
            packages+=(qemu-system-misc
                       gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu)
            ;;
        loongarch64)
            packages+=(qemu-system-misc)
            echo "  Note: loongarch64 cross-compiler may need manual setup"
            echo "  See: https://github.com/loongson/build-tools"
            ;;
        mips64el)
            packages+=(qemu-system-mips
                       gcc-mips64el-linux-gnuabi64 binutils-mips64el-linux-gnuabi64)
            ;;
    esac

    sudo apt-get update
    sudo apt-get install -y "${packages[@]}"
}

install_deps_dnf() {
    local arch="${1:-x86_64}"
    local packages=(gcc make gnu-efi-devel mtools)

    case "$arch" in
        x86_64)
            packages+=(qemu-system-x86 edk2-ovmf)
            ;;
        aarch64)
            packages+=(qemu-system-aarch64 edk2-aarch64
                       gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu)
            ;;
        riscv64)
            packages+=(qemu-system-riscv
                       gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu)
            ;;
        loongarch64)
            packages+=(qemu-system-loongarch64)
            echo "  Note: loongarch64 cross-compiler may need manual setup"
            ;;
        mips64el)
            packages+=(qemu-system-mips
                       gcc-mips64el-linux-gnu binutils-mips64el-linux-gnu)
            ;;
    esac

    sudo dnf install -y "${packages[@]}"
}

install_deps_pacman() {
    local arch="${1:-x86_64}"
    local packages=(base-devel gnu-efi-libs mtools)

    case "$arch" in
        x86_64)
            packages+=(qemu-system-x86 edk2-ovmf)
            ;;
        aarch64)
            packages+=(qemu-system-aarch64 edk2-armvirt
                       aarch64-linux-gnu-gcc aarch64-linux-gnu-binutils)
            ;;
        riscv64)
            packages+=(qemu-system-riscv
                       riscv64-linux-gnu-gcc riscv64-linux-gnu-binutils)
            ;;
        loongarch64)
            packages+=(qemu-system-loongarch64)
            echo "  Note: loongarch64 cross-compiler may need AUR or manual setup"
            ;;
        mips64el)
            packages+=(qemu-system-mips)
            echo "  Note: mips64el cross-compiler may need AUR or manual setup"
            ;;
    esac

    sudo pacman -S --noconfirm "${packages[@]}"
}

case "${1:-build}" in
    build)
        echo "==> Building vdboot (release, ARCH=$ARCH)..."
        make -j"$(nproc)" ARCH="$ARCH"
        echo "==> Build complete: build/vdboot.efi"
        ;;

    debug)
        echo "==> Building vdboot (debug, ARCH=$ARCH)..."
        make -j"$(nproc)" DEBUG=1 ARCH="$ARCH"
        echo "==> Debug build complete: build/vdboot.efi"
        ;;

    clean)
        echo "==> Cleaning..."
        make clean
        echo "==> Clean complete"
        ;;

    run)
        echo "==> Building and launching QEMU (ARCH=$ARCH)..."
        make -j"$(nproc)" ARCH="$ARCH"
        make run ARCH="$ARCH"
        ;;

    setup)
        local_arch="${2:-$ARCH}"
        echo "==> Installing build dependencies for $local_arch..."
        if command -v apt-get &>/dev/null; then
            install_deps_apt "$local_arch"
        elif command -v dnf &>/dev/null; then
            install_deps_dnf "$local_arch"
        elif command -v pacman &>/dev/null; then
            install_deps_pacman "$local_arch"
        else
            echo "Unsupported package manager. Please install manually:"
            echo "  - gcc (native or cross-compiler for $local_arch)"
            echo "  - gnu-efi development headers and libraries"
            echo "  - qemu-system for $local_arch + UEFI firmware"
            echo "  - mtools"
            exit 1
        fi
        echo "==> Dependencies for $local_arch installed"
        ;;

    setup-all)
        echo "==> Installing build dependencies for all architectures..."
        for a in x86_64 aarch64 riscv64 loongarch64 mips64el; do
            echo ""
            echo "--- Setting up $a ---"
            "$0" setup "$a" || echo "  Warning: setup for $a had errors"
        done
        echo "==> All architecture dependencies installed"
        ;;

    create-test-esp)
        echo "==> Creating test ESP structure..."
        mkdir -p test/esp/EFI/BOOT
        mkdir -p test/esp/EFI/vdboot
        mkdir -p test/esp/images

        cat > test/esp/EFI/vdboot/vdboot.ini << 'EOF'
[general]
timeout = 10
default = test-linux

[entry:test-linux]
type = linux
disk = \images\test.qcow2
kernel = \boot\vmlinuz
initrd = \boot\initrd.img
cmdline = root=/dev/sda1 ro console=ttyS0
EOF

        echo "==> Test ESP created in test/esp/"
        ;;

    *)
        echo "Usage: $0 {build|debug|clean|run|setup [ARCH]|setup-all|create-test-esp}"
        echo ""
        echo "Environment:"
        echo "  ARCH=<arch>  Target architecture (default: x86_64)"
        echo "               Supported: x86_64 aarch64 riscv64 loongarch64 mips64el"
        exit 1
        ;;
esac
