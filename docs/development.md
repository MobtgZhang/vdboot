# 开发指南

## 扩展 UEFI 平台

复制 `mk/platform/x86_64.mk` 的变量结构，为新架构增加 `mk/platform/<arch>.mk`，并选择该架构的 GRUB EFI target、必需模块、EFI 回退文件名与 QEMU 固件。`PLATFORM_QEMU_TEST` 指向对应的测试入口。使用 `make ARCH=<arch>` 构建，其他架构默认写入 `build/<arch>`。部署时用 `vdboot-install --efi-source <构建目录>/vdboot.efi`，把 `vdboot.platform` 与 EFI 程序放在同一目录。

平台实现应验证固件能够启动 fallback 入口、GRUB 能加载 ESP 上的外部菜单、Linux 能挂载镜像中的根卷，以及该平台支持的 EFI 程序能够取得目标设备句柄。串口参数、QEMU 设备模型和固件变量文件以目标架构为准。

## 测试入口

- `make test-unit` 测试菜单生成、语法、磁盘转换内容和 ESP 安装。
- `make test-qemu` 根据启动日志断言 Linux 客体用户态和 EFI 交接。可选真实 FreeBSD 介质见[构建指南](building.md)。
- `make -C tests run` 运行旧 C 实现的宿主单元测试。

修改菜单逻辑后同时跑语法检查和 QEMU。开机日志只出现固件、GRUB 或内核名称时，仍需等待对应客体的成功标记。
