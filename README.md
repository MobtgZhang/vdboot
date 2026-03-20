# vdboot - Virtual Disk Boot Loader

A UEFI-native virtual disk boot loader that can mount and boot operating systems
from virtual disk images (VMDK, VHD, VDI, QCOW2) at boot time.

## Features

- **Virtual Disk Format Support**: VHD (Fixed/Dynamic/Differencing), VMDK,
  VDI, QCOW2 (with snapshot chain and compression)
- **UEFI Native**: Runs as a standard UEFI application, no CSM required
- **OS Support**: Linux (EFI stub), Windows Vista+, FreeBSD
- **Block I/O Emulation**: Exposes virtual disks as standard UEFI block devices
- **Snapshot Chain**: Full support for differencing/snapshot disk chains
- **Configuration**: Simple INI-based configuration file

## Project Structure

```
vdboot/
├── src/
│   ├── boot/       UEFI entry point and boot manager
│   ├── include/    Public headers and type definitions
│   ├── vdisk/      Virtual disk format drivers
│   ├── blockio/    UEFI Block I/O protocol emulation
│   ├── fs/         File system drivers (FAT32, ext4)
│   ├── loader/     OS-specific loaders
│   ├── config/     Configuration file parser
│   └── lib/        Common utility library
├── build/          Build scripts and toolchain config
├── docs/           Project documentation
└── idea/           Design notes and brainstorming
```

## Building

### Prerequisites

- GCC cross-compiler (x86_64-w64-mingw32 or native with PE support)
- GNU Make
- gnu-efi development headers and libraries
- QEMU + OVMF (for testing)

### Build Commands

```bash
# Build the EFI application
make

# Build with debug symbols
make DEBUG=1

# Run in QEMU for testing
make run

# Clean build artifacts
make clean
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

## License

GPLv3 - See [COPYING](COPYING) for details.

## References

- [GRUB 2](https://github.com/rhboot/grub2) - Boot loader architecture reference
- [TianoCore EDK2](https://github.com/tianocore/edk2) - UEFI development kit
- [gnu-efi](https://sourceforge.net/projects/gnu-efi/) - UEFI application development
- [QEMU block/qcow2.c](https://github.com/qemu/qemu) - QCOW2 format reference
