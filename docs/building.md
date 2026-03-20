# 构建指南

## 环境要求

### 编译器和工具

- GCC 7+ (支持 `-fshort-wchar` 和 PE/COFF 输出)
- GNU Make 4+
- GNU ld (支持 EFI 链接脚本)
- objcopy (binutils)

### 依赖库

- **gnu-efi**: UEFI 应用开发库
  - 头文件: `efi.h`, `efilib.h`
  - 链接库: `libefi.a`, `libgnuefi.a`
  - CRT: `crt0-efi-x86_64.o`
  - 链接脚本: `elf_x86_64_efi.lds`

### 测试工具

- **QEMU**: x86_64 系统模拟器
- **OVMF**: UEFI 固件镜像

## 安装依赖

### Debian / Ubuntu

```bash
sudo apt-get install build-essential gnu-efi qemu-system-x86 ovmf mtools
```

### Fedora / RHEL

```bash
sudo dnf install gcc make gnu-efi-devel qemu-system-x86 edk2-ovmf mtools
```

### Arch Linux

```bash
sudo pacman -S base-devel gnu-efi-libs qemu-system-x86 edk2-ovmf mtools
```

### 一键安装

```bash
./scripts/build.sh setup
```

## 编译

### Release 构建

```bash
make
```

生成文件：`build/vdboot.efi`

### Debug 构建

```bash
make DEBUG=1
```

启用 `-O0 -g` 和 `VDBOOT_DEBUG` 宏（开启调试输出）。

### 清理

```bash
make clean
```

## 配置选项

| 变量 | 默认值 | 说明 |
|------|--------|------|
| `ARCH` | `x86_64` | 目标架构 |
| `CC` | `gcc` | C 编译器 |
| `GNUEFI_INC` | `/usr/include/efi` | gnu-efi 头文件路径 |
| `GNUEFI_LIB` | `/usr/lib64` | gnu-efi 库文件路径 |
| `DEBUG` | (未设置) | 设为 1 启用调试模式 |
| `OVMF_FD` | `/usr/share/OVMF/OVMF_CODE.fd` | OVMF 固件路径 |

### 自定义 gnu-efi 路径

如果 gnu-efi 安装在非标准路径：

```bash
make GNUEFI_INC=/opt/gnu-efi/include GNUEFI_LIB=/opt/gnu-efi/lib
```

## QEMU 测试

### 快速测试

```bash
make run
```

这会自动创建 ESP 目录结构并启动 QEMU。

### 手动测试

```bash
# 1. 创建 ESP 目录
mkdir -p test/esp/EFI/BOOT
cp build/vdboot.efi test/esp/EFI/BOOT/BOOTX64.EFI

# 2. 放置配置文件
mkdir -p test/esp/EFI/vdboot
cp examples/vdboot.ini test/esp/EFI/vdboot/

# 3. 启动 QEMU
./scripts/qemu-test.sh
```

### 调试技巧

1. **串口输出**: QEMU 配置了 `-serial stdio`，可在终端看到串口日志
2. **UEFI Shell**: 如果 vdboot 无法启动，OVMF 会落入 UEFI Shell
3. **GDB 调试**: 添加 `-s -S` 参数到 QEMU 命令，然后用 GDB 远程连接

```bash
qemu-system-x86_64 ... -s -S &
gdb -ex "target remote :1234" build/vdboot.so
```

## 交叉编译

如果在非 x86_64 系统上编译：

```bash
# 安装交叉编译器
sudo apt install gcc-x86-64-linux-gnu

# 编译
make CC=x86_64-linux-gnu-gcc LD=x86_64-linux-gnu-ld \
     OBJCOPY=x86_64-linux-gnu-objcopy
```

## 构建产物

| 文件 | 说明 |
|------|------|
| `build/vdboot.efi` | UEFI 可执行文件（PE32+格式） |
| `build/vdboot.so` | 中间 ELF 共享对象（调试用） |
| `src/**/*.o` | 编译中间文件 |
