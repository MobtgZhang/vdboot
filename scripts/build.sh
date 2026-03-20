#!/bin/bash
#
# build.sh - Build helper script for vdboot
#
# Usage:
#   ./scripts/build.sh              Build release
#   ./scripts/build.sh debug        Build with debug symbols
#   ./scripts/build.sh clean        Clean build artifacts
#   ./scripts/build.sh run          Build and test in QEMU
#   ./scripts/build.sh setup        Install build dependencies (Debian/Ubuntu)

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

cd "$PROJECT_DIR"

case "${1:-build}" in
    build)
        echo "==> Building vdboot (release)..."
        make -j$(nproc)
        echo "==> Build complete: build/vdboot.efi"
        ;;

    debug)
        echo "==> Building vdboot (debug)..."
        make -j$(nproc) DEBUG=1
        echo "==> Debug build complete: build/vdboot.efi"
        ;;

    clean)
        echo "==> Cleaning..."
        make clean
        echo "==> Clean complete"
        ;;

    run)
        echo "==> Building and launching QEMU..."
        make -j$(nproc)
        make run
        ;;

    setup)
        echo "==> Installing build dependencies..."
        if command -v apt-get &>/dev/null; then
            sudo apt-get update
            sudo apt-get install -y \
                build-essential \
                gnu-efi \
                qemu-system-x86 \
                ovmf \
                mtools
        elif command -v dnf &>/dev/null; then
            sudo dnf install -y \
                gcc \
                make \
                gnu-efi-devel \
                qemu-system-x86 \
                edk2-ovmf \
                mtools
        elif command -v pacman &>/dev/null; then
            sudo pacman -S --noconfirm \
                base-devel \
                gnu-efi-libs \
                qemu-system-x86 \
                edk2-ovmf \
                mtools
        else
            echo "Unsupported package manager. Please install manually:"
            echo "  - gcc, make"
            echo "  - gnu-efi development headers and libraries"
            echo "  - qemu-system-x86 + OVMF"
            echo "  - mtools"
            exit 1
        fi
        echo "==> Dependencies installed"
        ;;

    create-test-esp)
        echo "==> Creating test ESP structure..."
        mkdir -p test/esp/EFI/BOOT
        mkdir -p test/esp/EFI/vdboot
        mkdir -p test/esp/images

        # Create a sample config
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
        echo "Usage: $0 {build|debug|clean|run|setup|create-test-esp}"
        exit 1
        ;;
esac
