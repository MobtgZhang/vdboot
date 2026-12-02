# 使用指南

## Linux 镜像启动

1. 先在镜像内安装 Debian 或 Ubuntu。确保镜像里已有配套的内核和 `initramfs-tools`。在该系统中准备本仓库，执行 `sudo make install-initramfs` 和 `sudo update-initramfs -u -k all`。如果镜像使用独立 `/boot`，重建时先挂载它。把 `/etc/fstab` 中的分区引用设为 `UUID=` 等稳定标识，镜像启动后磁盘设备名会变为 `/dev/loopNpM`。
2. 关闭镜像内的系统和所有使用该镜像的虚拟机。若镜像是 QCOW2、VHD/VHDX、VMDK 或 VDI，按[格式说明](formats.md)转换为 raw。将 raw 文件放在 GRUB 和 initramfs 都能读取的宿主卷上。可选择 ext4 宿主卷存放大于 4 GiB 的镜像。
3. 复制[示例配置](../examples/vdboot.ini)。用 `blkid` 取宿主文件系统的 UUID，填入 `volume_uuid`。用镜像内部 Linux 的 `findmnt -no UUID /` 或 `blkid` 获取客体根文件系统 UUID，填入 `cmdline` 的 `root=UUID=…`。运行 `fdisk -l` 检查镜像分区表。`partition` 选择存放内核和 initramfs 的分区，使用 GRUB 编号（如 `gpt2` 或 `msdos1`）。如果 raw 文件直接承载文件系统，省略 `partition`。`kernel` 和 `initrd` 都相对于该分区根目录，注意选择匹配的版本。
4. 用 `sudo tools/vdboot-install --esp /boot/efi --config vdboot.ini` 安装。固件启动 `vdboot` 后，从 GRUB 菜单选择相应条目。

`disk` 是宿主卷根目录下的路径，Linux 镜像路径可使用字母、数字及 `._/+@=-`。镜像内核分区使用 GRUB 可读的文件系统，宿主卷需由 initramfs 中的驱动支持。随附 hook 纳入 ext4、VFAT 和 loop 驱动。使用其他宿主文件系统或特殊磁盘控制器时，需在客体的 `/etc/initramfs-tools/modules` 中加入相应模块并重建 initramfs。磁盘镜像使用 512 字节逻辑扇区。宿主卷和已连接的其他磁盘应使用不同的文件系统 UUID。

`image_mode` 默认 `rw`。使用 `image_mode=ro` 时，在 `cmdline` 同时指定 `ro`，确保客体能够以只读根文件系统运行，并在切换模式前正常关闭客体系统。只读 loop 设备无法执行需要写入的文件系统日志恢复。可写模式下，宿主卷和镜像需保持可写，启动后的写入会修改 raw 文件。

## Windows

Windows 条目使用 Microsoft Boot Manager 所在 ESP 的文件系统 UUID。默认加载 `/EFI/Microsoft/Boot/bootmgfw.efi`。

```ini
[entry:windows]
type = windows
efi_uuid = 1A2B-3C4D
```

原生 VHDX 启动需要先用 Windows 部署工具准备支持原生启动的 Windows 映像，再在 Microsoft BCD 中为该 VHDX 建立启动项。若同时设置 `disk = /Windows/guest.vhdx` 和 `volume_uuid`，GRUB 会在交接前检查 VHDX 文件是否存在。实际选择哪个 Windows 系统由 BCD 决定。配置工具也接受 `.vhd` 路径，能否启动取决于 Windows 版本和 BCD 配置。

创建 VHDX、应用 Windows 映像与设置 BCD 的步骤见 [Microsoft 原生 VHDX 启动指南](https://learn.microsoft.com/windows-hardware/manufacture/desktop/boot-to-vhd--native-boot--add-a-virtual-hard-disk-to-the-boot-menu)。

## FreeBSD

使用 UEFI 和 FreeBSD 内核都能看到的磁盘，并在该磁盘的 ESP 上提供 FreeBSD `loader.efi`。填入实际 ESP 的文件系统 UUID，默认 loader 路径为 `/efi/freebsd/loader.efi`。对于官方 amd64 memstick 介质，使用 `loader = /EFI/BOOT/BOOTX64.EFI`。

```ini
[entry:freebsd]
type = freebsd
efi_uuid = 5E6F-7A8B
loader = /efi/freebsd/loader.efi
```

在 QEMU 中可以把 FreeBSD raw 镜像连接成独立的虚拟磁盘。将镜像作为普通文件存放在宿主卷上的 FreeBSD 启动目前不可用。

## ESP 和菜单维护

- 第一次安装用 `--config` 提供 INI。安装器写入 `EFI/vdboot/vdboot.efi` 和 `EFI/vdboot/grub.cfg`。升级 EFI 时可省略 `--config`，复用已有菜单。
- `--no-bootnumber` 只写 ESP，适合手动注册 EFI 程序。`--removable` 额外安装 `EFI/BOOT/BOOTX64.EFI`，无需写入固件变量；只有明确传入 `--force` 才会覆盖不同的回退程序。
- `--dry-run` 显示将要执行的操作。`tools/vdboot-mkconfig vdboot.ini -o grub.cfg` 可单独生成菜单，`grub-script-check grub.cfg` 检查语法。
- `[general]` 中 `default` 写条目 ID，`timeout=0` 立即启动默认项，`timeout=-1` 等待手动选择。`serial=true` 启用 115200 波特率的串口菜单。
- GRUB 报找不到内核或 initramfs 时，核对宿主 UUID、镜像路径、镜像分区和文件名。Linux 进入 initramfs 后若找不到根卷，检查启动日志中的 `vdboot:` 消息、客体 initramfs 是否包含 hook，以及根文件系统 UUID。
