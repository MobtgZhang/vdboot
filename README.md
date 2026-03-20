# vdboot - Virtual Disk Boot Loader

A UEFI-native virtual disk boot loader that can mount and boot operating systems
from virtual disk images (VMDK, VHD, VDI, QCOW2) at boot time.

## Features

- **Virtual Disk Format Support**: VHD (Fixed/Dynamic/Differencing), VMDK,
  VDI, QCOW2 (with snapshot chain and compression)
- **UEFI Native**: Runs as a standard UEFI application, no CSM required
- **Multi-Architecture**: x86_64, AArch64, RISC-V 64, LoongArch64, MIPS64EL
- **OS Support**: Linux (EFI stub), Windows Vista+, FreeBSD
- **Block I/O Emulation**: Exposes virtual disks as standard UEFI block devices
- **Snapshot Chain**: Full support for differencing/snapshot disk chains
- **Configuration**: Simple INI-based configuration file

## Supported Architectures

| Architecture | Status | UEFI Firmware | QEMU Target |
|-------------|--------|---------------|-------------|
| x86_64 | Stable | OVMF | `qemu-system-x86_64` |
| AArch64 | Supported | AAVMF / EDK2 | `qemu-system-aarch64` |
| RISC-V 64 | Supported | EDK2-RISCV | `qemu-system-riscv64` |
| LoongArch64 | Supported | EDK2-LoongArch | `qemu-system-loongarch64` |
| MIPS64EL | Experimental | EDK2-MIPS (limited) | `qemu-system-mips64el` |

## Project Structure

```
vdboot/
├── src/
│   ├── boot/       UEFI entry point and boot manager
│   ├── include/    Public headers and type definitions
│   │   └── vdboot/
│   │       ├── arch.h      Architecture-specific definitions
│   │       ├── types.h     Fundamental types
│   │       └── ...
│   ├── vdisk/      Virtual disk format drivers
│   ├── blockio/    UEFI Block I/O protocol emulation
│   ├── fs/         File system drivers (FAT32, ext4)
│   ├── loader/     OS-specific loaders
│   ├── config/     Configuration file parser
│   └── lib/        Common utility library
├── build/          Build scripts and toolchain config
├── docs/           Project documentation
├── scripts/        Build and test scripts (multi-arch)
└── idea/           Design notes and brainstorming
```

## Building

### Prerequisites

- GCC (native or cross-compiler for target architecture)
- GNU Make
- gnu-efi development headers and libraries
- QEMU + UEFI firmware (for testing)

### Build Commands

```bash
# Build for x86_64 (default)
make

# Build for AArch64 (cross-compile)
make ARCH=aarch64 CROSS_COMPILE=1

# Build for RISC-V 64 (cross-compile)
make ARCH=riscv64 CROSS_COMPILE=1

# Build for LoongArch64 (cross-compile)
make ARCH=loongarch64 CROSS_COMPILE=1

# Build with debug symbols
make DEBUG=1

# Run in QEMU for testing
make run

# Test other architectures in QEMU
make ARCH=aarch64 run

# Clean build artifacts
make clean
```

### Install Dependencies

```bash
# x86_64 (Debian/Ubuntu)
./scripts/build.sh setup

# AArch64 cross-compile toolchain
./scripts/build.sh setup aarch64

# All architectures
./scripts/build.sh setup-all
```

## Configuration

Create `vdboot.ini` on your EFI System Partition:

```ini
[general]
timeout = 5
default = linux-qcow2

[entry:linux-qcow2]
type = linux
disk = /images/ubuntu.qcow2
kernel = /boot/vmlinuz
initrd = /boot/initrd.img
cmdline = root=/dev/sda1 ro quiet

[entry:windows-vhd]
type = windows
disk = /images/win10.vhd

[entry:freebsd-vdi]
type = freebsd
disk = /images/freebsd.vdi
loader = /boot/loader.efi
```

## Documentation

- [Architecture Design](docs/architecture.md) - System architecture and multi-arch design
- [Building Guide](docs/building.md) - Build instructions for all architectures
- [Development Guide](docs/development.md) - Developer guide and coding conventions
- [Virtual Disk Formats](docs/formats.md) - VHD/VMDK/VDI/QCOW2 technical reference
- [Usage Guide](docs/usage.md) - Installation and configuration guide

## License

GPLv3 - See [COPYING](COPYING) for details.

## References

- [GRUB 2](https://github.com/rhboot/grub2) - Boot loader architecture reference
- [TianoCore EDK2](https://github.com/tianocore/edk2) - UEFI development kit
- [gnu-efi](https://sourceforge.net/projects/gnu-efi/) - UEFI application development
- [QEMU block/qcow2.c](https://github.com/qemu/qemu) - QCOW2 format reference
