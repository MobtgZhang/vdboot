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
  - CRT: `crt0-efi-<arch>.o`
  - 链接脚本: `elf_<arch>_efi.lds`

### 测试工具

- **QEMU**: 目标架构的系统模拟器
- **UEFI 固件**: 对应架构的 UEFI 固件镜像

## 安装依赖

### Debian / Ubuntu

```bash
# x86_64 本机编译
sudo apt-get install build-essential gnu-efi qemu-system-x86 ovmf mtools

# AArch64 交叉编译
sudo apt-get install gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu \
    qemu-system-arm qemu-efi-aarch64

# RISC-V 64 交叉编译
sudo apt-get install gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu \
    qemu-system-misc

# LoongArch64 交叉编译
sudo apt-get install qemu-system-misc
# 注意：LoongArch 交叉编译器可能需要从源码构建或使用第三方仓库
# 参考：https://github.com/loongson/build-tools

# MIPS64EL 交叉编译
sudo apt-get install gcc-mips64el-linux-gnuabi64 \
    binutils-mips64el-linux-gnuabi64 qemu-system-mips
```

### Fedora / RHEL

```bash
# x86_64
sudo dnf install gcc make gnu-efi-devel qemu-system-x86 edk2-ovmf mtools

# AArch64
sudo dnf install gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu \
    qemu-system-aarch64 edk2-aarch64

# RISC-V 64
sudo dnf install gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu \
    qemu-system-riscv

# MIPS64EL
sudo dnf install gcc-mips64el-linux-gnu binutils-mips64el-linux-gnu \
    qemu-system-mips
```

### Arch Linux

```bash
# x86_64
sudo pacman -S base-devel gnu-efi-libs qemu-system-x86 edk2-ovmf mtools

# AArch64
sudo pacman -S aarch64-linux-gnu-gcc aarch64-linux-gnu-binutils \
    qemu-system-aarch64 edk2-armvirt

# RISC-V 64
sudo pacman -S riscv64-linux-gnu-gcc riscv64-linux-gnu-binutils \
    qemu-system-riscv
```

### 一键安装

```bash
# 安装默认架构 (x86_64) 依赖
./scripts/build.sh setup

# 安装指定架构依赖
./scripts/build.sh setup aarch64
./scripts/build.sh setup riscv64

# 安装所有架构依赖
./scripts/build.sh setup-all
```

## 编译

### 基本编译 (x86_64)

```bash
# Release 构建
make

# Debug 构建
make DEBUG=1

# 清理
make clean
```

生成文件：`build/vdboot.efi`

### 多架构编译

使用 `ARCH` 变量指定目标架构，`CROSS_COMPILE=1` 启用交叉编译：

```bash
# AArch64
make ARCH=aarch64 CROSS_COMPILE=1

# RISC-V 64
make ARCH=riscv64 CROSS_COMPILE=1

# LoongArch64
make ARCH=loongarch64 CROSS_COMPILE=1

# MIPS64EL（实验性）
make ARCH=mips64el CROSS_COMPILE=1
```

### 自定义交叉编译器前缀

如果交叉编译器的前缀与默认值不同：

```bash
# 使用自定义前缀
make ARCH=aarch64 CROSS_COMPILE=1 CROSS_PREFIX=aarch64-none-elf-

# 或者直接指定编译器
make ARCH=riscv64 CC=riscv64-unknown-linux-gnu-gcc \
    LD=riscv64-unknown-linux-gnu-ld \
    OBJCOPY=riscv64-unknown-linux-gnu-objcopy
```

## 配置选项

| 变量 | 默认值 | 说明 |
|------|--------|------|
| `ARCH` | `x86_64` | 目标架构 (`x86_64`/`aarch64`/`riscv64`/`loongarch64`/`mips64el`) |
| `CROSS_COMPILE` | (未设置) | 设为 1 启用交叉编译，使用 `CROSS_PREFIX` 前缀的工具链 |
| `CROSS_PREFIX` | (架构相关) | 交叉编译工具链前缀（如 `aarch64-linux-gnu-`） |
| `CC` | `gcc` | C 编译器 |
| `GNUEFI_INC` | `/usr/include/efi` | gnu-efi 头文件路径 |
| `GNUEFI_LIB` | `/usr/lib` | gnu-efi 库文件路径 |
| `DEBUG` | (未设置) | 设为 1 启用调试模式 |

### 自定义 gnu-efi 路径

如果 gnu-efi 安装在非标准路径：

```bash
make GNUEFI_INC=/opt/gnu-efi/include GNUEFI_LIB=/opt/gnu-efi/lib

# 交叉编译时，gnu-efi 的库文件通常在不同路径
make ARCH=aarch64 CROSS_COMPILE=1 \
    GNUEFI_LIB=/usr/lib/aarch64-linux-gnu
```

## QEMU 测试

### 快速测试

```bash
# x86_64（默认）
make run

# 其他架构
make ARCH=aarch64 run
make ARCH=riscv64 run
make ARCH=loongarch64 run
```

`make run` 会自动创建 ESP 目录结构并使用对应架构的 QEMU 和固件启动。

### 各架构 QEMU 配置

#### x86_64

```bash
make run
# 等效于：
qemu-system-x86_64 \
    -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE.fd \
    -drive if=pflash,format=raw,file=/usr/share/OVMF/OVMF_VARS.fd \
    -drive format=raw,file=fat:rw:test/esp \
    -net none -serial stdio -m 512M
```

#### AArch64

```bash
make ARCH=aarch64 run
# 等效于：
qemu-system-aarch64 \
    -M virt -cpu cortex-a72 \
    -drive if=pflash,format=raw,readonly=on,file=/usr/share/AAVMF/AAVMF_CODE.fd \
    -drive if=pflash,format=raw,file=/usr/share/AAVMF/AAVMF_VARS.fd \
    -drive format=raw,file=fat:rw:test/esp \
    -net none -serial stdio -m 512M
```

#### RISC-V 64

```bash
make ARCH=riscv64 run
# 等效于：
qemu-system-riscv64 \
    -M virt \
    -drive if=pflash,format=raw,readonly=on,file=/usr/share/qemu/edk2-riscv-code.fd \
    -drive if=pflash,format=raw,file=/usr/share/qemu/edk2-riscv-vars.fd \
    -drive format=raw,file=fat:rw:test/esp \
    -net none -serial stdio -m 512M
```

#### LoongArch64

```bash
make ARCH=loongarch64 run
# 等效于：
qemu-system-loongarch64 \
    -M virt \
    -drive if=pflash,format=raw,readonly=on,file=/usr/share/qemu/edk2-loongarch64-code.fd \
    -drive format=raw,file=fat:rw:test/esp \
    -net none -serial stdio -m 512M
```

### 手动测试

```bash
# 1. 编译目标架构
make ARCH=aarch64 CROSS_COMPILE=1

# 2. 创建 ESP 目录
mkdir -p test/esp/EFI/BOOT
cp build/vdboot.efi test/esp/EFI/BOOT/BOOTAA64.EFI

# 3. 放置配置文件
mkdir -p test/esp/EFI/vdboot
cp examples/vdboot.ini test/esp/EFI/vdboot/

# 4. 使用多架构测试脚本
ARCH=aarch64 ./scripts/qemu-test.sh
```

### 调试技巧

1. **串口输出**: QEMU 配置了 `-serial stdio`，可在终端看到串口日志
2. **UEFI Shell**: 如果 vdboot 无法启动，UEFI 固件会落入 UEFI Shell
3. **GDB 调试**: 添加 `-s -S` 参数到 QEMU 命令，然后用 GDB 远程连接

```bash
# x86_64
qemu-system-x86_64 ... -s -S &
gdb -ex "target remote :1234" build/vdboot.so

# AArch64（使用 gdb-multiarch）
qemu-system-aarch64 -M virt ... -s -S &
gdb-multiarch -ex "set architecture aarch64" \
              -ex "target remote :1234" build/vdboot.so

# RISC-V 64
qemu-system-riscv64 -M virt ... -s -S &
gdb-multiarch -ex "set architecture riscv:rv64" \
              -ex "target remote :1234" build/vdboot.so
```

## 各架构 EFI 引导文件名

编译产物 `build/vdboot.efi` 在部署到 ESP 时，需要根据架构使用对应的标准文件名：

| 架构 | UEFI 标准引导文件名 | 说明 |
|------|---------------------|------|
| x86_64 | `BOOTX64.EFI` | UEFI 2.0+ |
| AArch64 | `BOOTAA64.EFI` | UEFI 2.3+ |
| RISC-V 64 | `BOOTRISCV64.EFI` | UEFI 2.9+ |
| LoongArch64 | `BOOTLOONGARCH64.EFI` | UEFI 2.10+ |
| MIPS64EL | `BOOTMIPS64EL.EFI` | 非标准（实验性） |

## 构建产物

| 文件 | 说明 |
|------|------|
| `build/vdboot.efi` | UEFI 可执行文件（PE32+格式） |
| `build/vdboot.so` | 中间 ELF 共享对象（调试用） |
| `src/**/*.o` | 编译中间文件 |

## gnu-efi 多架构注意事项

不同架构的 gnu-efi 库文件可能在不同路径。以下是常见位置：

| 架构 | CRT 文件 | 链接脚本 |
|------|----------|---------|
| x86_64 | `crt0-efi-x86_64.o` | `elf_x86_64_efi.lds` |
| aarch64 | `crt0-efi-aarch64.o` | `elf_aarch64_efi.lds` |
| riscv64 | `crt0-efi-riscv64.o` | `elf_riscv64_efi.lds` |
| loongarch64 | `crt0-efi-loongarch64.o` | `elf_loongarch64_efi.lds` |
| mips64el | `crt0-efi-mips64el.o` | `elf_mips64el_efi.lds` |

交叉编译时，这些文件通常在 `/usr/lib/<triplet>/` 目录下（如
`/usr/lib/aarch64-linux-gnu/`），需要通过 `GNUEFI_LIB` 变量指定。
