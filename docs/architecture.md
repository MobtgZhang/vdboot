# 架构

vdboot 将固件交接、启动菜单与操作系统识别磁盘镜像分在不同阶段。

| 层 | 入口 | 职责 |
| --- | --- | --- |
| UEFI 平台 | `mk/platform/x86_64.mk` | 选择 GRUB target、平台模块、固件回退文件名和 QEMU 固件 |
| GRUB | `grub/bootstrap.cfg`、`tools/vdboot-mkconfig` | 查找 ESP 上的 `grub.cfg`，按文件系统 UUID 查找数据卷和目标 ESP，加载内核或 EFI 程序 |
| Linux 早期启动 | `linux/initramfs-tools/` | 按 UUID 挂载宿主卷，用 loop 设备加载 raw 文件和分区，交由 initramfs 挂载客体根卷 |
| 宿主工具 | `tools/vdboot-install`、`tools/vdboot-prepare` | 部署 EFI 文件、生成菜单，以及离线转换磁盘格式 |

对 Linux，GRUB 的 `loopback` 只用于读取内核与 initramfs。内核启动后，initramfs 根据 `rd.vdboot.host`、`rd.vdboot.image` 和 `rd.vdboot.mode` 重新建立镜像到 Linux 块设备的映射。loop 设备持有打开的文件，initramfs 可以从自身挂载命名空间脱离临时宿主卷挂载。根文件系统由 `root=UUID=…` 指定。

Windows 和 FreeBSD 使用 GRUB EFI `chainloader`。先将 GRUB 的 `root` 切换到目标 ESP，使 EFI 程序收到与实际加载设备对应的 UEFI 设备句柄。此后 Windows Boot Manager 使用其 BCD 配置，FreeBSD loader 扫描所在磁盘上的可启动分区。GRUB 的 `loopback` 只在 GRUB 内部存在，文件形式的 FreeBSD 镜像仍需要 FreeBSD 能识别的磁盘映射机制。

平台构建生成 `vdboot.platform` 作为 ESP 安装器的接口。GPT/MBR 分区定位、菜单配置与 Linux loop 逻辑通过公共组件实现。不同的 GRUB target 和 QEMU 固件由各自的平台文件提供。
