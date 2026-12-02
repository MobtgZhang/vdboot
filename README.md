# vdboot

vdboot 在 x86_64 UEFI 上用独立的 GRUB EFI 程序启动磁盘镜像中的 Linux，也可以从同一菜单启动 Windows Boot Manager 和 FreeBSD `loader.efi`。

| 系统 | 启动方式 | 验证范围 |
| --- | --- | --- |
| Linux | GRUB 从 raw 镜像读取内核和 initramfs，Linux 从同一镜像挂载根文件系统 | QEMU/OVMF 进入镜像中的用户态 |
| Windows | 从 ESP 启动 Windows Boot Manager，原生 VHDX 由 Microsoft BCD 配置 | QEMU/OVMF 验证 EFI 交接 |
| FreeBSD | 从可见磁盘的 ESP 启动 FreeBSD EFI loader | QEMU/OVMF 启动 FreeBSD 14.4 amd64 安装介质 |

当前平台为 **x86_64 UEFI**。扩展其他架构时，在 `mk/platform/` 增加平台定义和对应的固件启动测试。默认 EFI 程序未签名，需要关闭 Secure Boot 或另行建立签名和信任链。

## 快速开始

在 Debian 或 Ubuntu 主机上运行：

```sh
sudo apt install make python3 grub-common grub-efi-amd64-bin qemu-utils efibootmgr
make
cp examples/vdboot.ini vdboot.ini
```

在镜像内的 Linux 中安装 vdboot 的 initramfs hook 并重建 initramfs。关机后准备 raw 镜像，修改 `vdboot.ini` 中的 UUID、分区和文件路径，再部署到 ESP：

```sh
tools/vdboot-prepare guest.qcow2 /mnt/images/linux.raw
sudo tools/vdboot-install --esp /boot/efi --config vdboot.ini
```

完整的镜像准备与部署步骤见[使用指南](docs/usage.md)。[构建指南](docs/building.md)提供依赖和 QEMU 命令，[架构说明](docs/architecture.md)和[开发指南](docs/development.md)说明平台边界和新增架构的要求，[镜像格式说明](docs/formats.md)列出可离线转换的格式。

许可证见 [LICENSE](LICENSE)。
