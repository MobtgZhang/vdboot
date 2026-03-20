# 使用指南

## 安装

### 1. 编译 vdboot

```bash
make
```

### 2. 部署到 EFI 系统分区

将 `build/vdboot.efi` 复制到 ESP：

```bash
# 挂载 ESP（通常是 /boot/efi 或 /boot）
sudo mount /dev/sdX1 /mnt/esp

# 创建 vdboot 目录
sudo mkdir -p /mnt/esp/EFI/vdboot

# 复制 EFI 文件
sudo cp build/vdboot.efi /mnt/esp/EFI/vdboot/

# 创建配置文件
sudo cp examples/vdboot.ini /mnt/esp/EFI/vdboot/
```

### 3. 注册 UEFI 启动项

```bash
sudo efibootmgr --create --disk /dev/sdX --part 1 \
    --label "vdboot" \
    --loader '\EFI\vdboot\vdboot.efi'
```

## 配置文件

配置文件位于 `\EFI\vdboot\vdboot.ini`，使用 INI 格式。

### 全局设置

```ini
[general]
timeout = 5          ; 菜单等待秒数（0 = 直接启动默认项）
default = my-linux   ; 默认启动项名称
```

### Linux 启动项

```ini
[entry:my-linux]
type = linux
disk = \images\ubuntu-22.04.qcow2
kernel = \boot\vmlinuz
initrd = \boot\initrd.img
cmdline = root=/dev/sda1 ro quiet splash
```

参数说明：
- `type`: 必须为 `linux`
- `disk`: 虚拟磁盘文件路径（相对于 ESP 根目录）
- `kernel`: Linux 内核路径（需要 EFI stub 支持）
- `initrd`: initramfs 路径（可选）
- `cmdline`: 内核命令行参数

### Windows 启动项

```ini
[entry:win10]
type = windows
disk = \images\windows10.vhd
loader = \EFI\Microsoft\Boot\bootmgfw.efi
```

参数说明：
- `type`: 必须为 `windows`
- `disk`: VHD/VHDX 虚拟磁盘（Windows Boot Manager 原生支持 VHD）
- `loader`: Windows Boot Manager 路径（可选，默认自动搜索）

### FreeBSD 启动项

```ini
[entry:freebsd]
type = freebsd
disk = \images\freebsd-14.vdi
loader = \boot\loader.efi
```

参数说明：
- `type`: 必须为 `freebsd`
- `disk`: 虚拟磁盘文件
- `loader`: FreeBSD loader 路径（可选，默认自动搜索）

## 虚拟磁盘格式支持

### VHD (Virtual Hard Disk)

| 子类型 | 读取 | 写入 | 差分链 |
|--------|------|------|--------|
| Fixed | ✅ | ✅ | N/A |
| Dynamic | ✅ | ❌ | N/A |
| Differencing | ✅ | ❌ | ✅ |

### VMDK (VMware)

| 子类型 | 读取 | 写入 |
|--------|------|------|
| Monolithic Sparse | ✅ | ❌ |
| Monolithic Flat | ❌ | ❌ |

### VDI (VirtualBox)

| 子类型 | 读取 | 写入 | 差分链 |
|--------|------|------|--------|
| Dynamic | ✅ | ❌ | N/A |
| Fixed | ✅ | ❌ | N/A |
| Diff | ✅ | ❌ | ✅ |

### QCOW2 (QEMU)

| 特性 | 支持 |
|------|------|
| v2/v3 基础读取 | ✅ |
| L1/L2 表查找 | ✅ |
| Backing file 链 | ✅（需手动配置） |
| 压缩簇 (zlib) | ❌（计划中） |
| 加密 | ❌ |

## 启动菜单

当配置了多个启动项且 `timeout > 0` 时，vdboot 会显示启动菜单：

```
vdboot 0.1.0 - Virtual Disk Boot Loader

Select a boot entry (Up/Down to navigate, Enter to boot):

 > [Linux] my-linux - \images\ubuntu-22.04.qcow2
   [Windows] win10 - \images\windows10.vhd
   [FreeBSD] freebsd - \images\freebsd-14.vdi

Timeout: 5 seconds | Press ESC to cancel
```

操作：
- **↑↓** 方向键选择启动项
- **Enter** 确认启动
- **ESC** 取消
- 超时后自动启动默认项

## 故障排除

### vdboot 无法加载

1. 检查 Secure Boot 是否关闭（vdboot 未签名）
2. 确认 ESP 分区格式为 FAT32
3. 确认文件路径正确（注意使用 `\` 而非 `/`）

### 虚拟磁盘无法识别

1. 确认磁盘格式为支持的类型
2. 检查文件是否损坏
3. 开启 DEBUG 模式查看详细错误：`make DEBUG=1`

### 操作系统无法启动

1. Linux: 确认内核支持 EFI stub（`CONFIG_EFI_STUB=y`）
2. Windows: 确认 VHD 包含完整的 EFI 系统分区
3. FreeBSD: 确认 loader.efi 版本兼容
