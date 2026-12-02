# 构建与验证

## x86_64 UEFI

Debian / Ubuntu：

```sh
sudo apt install make python3 grub-common grub-efi-amd64-bin qemu-utils efibootmgr
make ARCH=x86_64
```

输出为 `build/vdboot.efi` 和 `build/vdboot.platform`。平台文件记录固件的回退文件名 `BOOTX64.EFI`。`GRUB_MKSTANDALONE`、`GRUB_SCRIPT_CHECK`、`GRUB_MODULE_DIR` 和 `BUILD_DIR` 可作为 Make 变量覆盖。

`sudo make install` 安装命令到 `/usr/local/bin`，安装 EFI 程序和平台文件到 `/usr/local/lib/vdboot`。打包时可用 `DESTDIR` 暂存文件。ESP 部署由 `vdboot-install` 完成。

`make legacy` 使用 gnu-efi 构建原有的 C EFI 程序，输出为 `build/legacy/vdboot.efi`。可用 `GNUEFI_INC` 和 `GNUEFI_LIB` 指定开发包的位置。GRUB 流程使用 `build/vdboot.efi`。

## 测试

```sh
sudo apt install qemu-system-x86 ovmf mtools dosfstools e2fsprogs fdisk \
    initramfs-tools busybox-static
make test-unit
make test VDBOOT_TEST_KERNEL=/path/to/vmlinuz-$(uname -r)
```

`VDBOOT_TEST_KERNEL` 指向可读的 x86_64 内核，`/lib/modules` 下需要相同版本的模块目录。若文件名不含版本号，同时传入 `VDBOOT_TEST_KERNEL_RELEASE`。如 OVMF 位于其他目录，传入一对容量和版本匹配的 `QEMU_FIRMWARE` 与 `QEMU_VARS`。测试使用临时目录、独立的固件变量副本和测试磁盘。

`make test-qemu` 用实际安装工具搭建测试 ESP，启动 Linux 镜像并写入文件，再以只读方式重启读回。成功信号由镜像根文件系统内的程序打印。默认也会检查 Windows 和 FreeBSD 两类菜单项交接到测试 EFI 程序。添加 `VDBOOT_TEST_FREEBSD_IMAGE=/path/to/FreeBSD-14.4-RELEASE-amd64-mini-memstick.img` 可使用解压后的官方 amd64 介质，额外验证系统进入安装程序。测试通过快照方式连接该介质。`make run` 提供交互式串口菜单。
