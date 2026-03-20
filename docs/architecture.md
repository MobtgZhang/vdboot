# vdboot 架构设计文档

## 一、项目总览

vdboot 是一个 UEFI 原生的虚拟硬盘引导器。它在 UEFI 引导阶段直接挂载虚拟磁盘镜像
（VHD、VMDK、VDI、QCOW2），并将其暴露为标准 UEFI 块设备，从而使操作系统加载器
能够透明地从虚拟磁盘启动。

## 二、系统架构

```
┌─────────────────────────────────────────────────────────────┐
│                      UEFI Firmware                           │
│           (x86_64 / aarch64 / riscv64 / loongarch64)        │
└───────────────────────────┬─────────────────────────────────┘
                            │ 加载 vdboot.efi
┌───────────────────────────▼─────────────────────────────────┐
│                    vdboot.efi 主程序                         │
│                                                              │
│  ┌──────────────────────────────────────────────────────┐   │
│  │         架构抽象层 (arch.h)                           │   │
│  │         内存屏障 / 缓存行 / ABI 差异处理              │   │
│  └──────────────────────────────────────────────────────┘   │
│                            │                                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │             配置解析器 (config.c)                      │   │
│  │             解析 vdboot.ini 获取启动项                 │   │
│  └──────────────────────────────────────────────────────┘   │
│                            │                                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │           启动菜单 (menu.c)                           │   │
│  │           用户选择启动项                               │   │
│  └──────────────────────────────────────────────────────┘   │
│                            │                                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │       虚拟磁盘抽象层 VAL (vdisk.c)                    │   │
│  │  ┌─────────┐ ┌──────┐ ┌─────┐ ┌──────────────────┐  │   │
│  │  │ VHD 驱动│ │ VMDK │ │ VDI │ │ QCOW2 驱动       │  │   │
│  │  │ vhd.c   │ │vmdk.c│ │vdi.c│ │ qcow2.c          │  │   │
│  │  │ 固定/动态│ │稀疏  │ │标准 │ │ L1/L2表+差分链   │  │   │
│  │  │ /差分   │ │      │ │     │ │                   │  │   │
│  │  └─────────┘ └──────┘ └─────┘ └──────────────────┘  │   │
│  └──────────────────────────────────────────────────────┘   │
│                            │                                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │       Block I/O 仿真层 (blockio.c / diskio.c)        │   │
│  │       EFI_BLOCK_IO_PROTOCOL                          │   │
│  │       EFI_DISK_IO_PROTOCOL                           │   │
│  │       InstallMultipleProtocolInterfaces()             │   │
│  └──────────────────────────────────────────────────────┘   │
│                            │                                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │           操作系统加载器                               │   │
│  │  ┌──────────┐  ┌───────────┐  ┌────────────────┐    │   │
│  │  │ Linux    │  │ Windows   │  │ FreeBSD        │    │   │
│  │  │ linux.c  │  │ windows.c │  │ freebsd.c      │    │   │
│  │  │ EFI stub │  │ bootmgfw  │  │ loader.efi     │    │   │
│  │  └──────────┘  └───────────┘  └────────────────┘    │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

## 三、多架构支持设计

### 3.1 支持的架构

| 架构 | UEFI 引导文件名 | gnu-efi ARCH | 状态 |
|------|-----------------|-------------|------|
| x86_64 | `BOOTX64.EFI` | `x86_64` | 稳定 |
| AArch64 | `BOOTAA64.EFI` | `aarch64` | 支持 |
| RISC-V 64 | `BOOTRISCV64.EFI` | `riscv64` | 支持 |
| LoongArch64 | `BOOTLOONGARCH64.EFI` | `loongarch64` | 支持 |
| MIPS64EL | `BOOTMIPS64EL.EFI` | `mips64el` | 实验性 |

### 3.2 架构抽象层 (arch.h)

`arch.h` 提供跨架构的统一抽象，包括：

- **架构检测**：通过 Makefile 定义的 `VD_ARCH_*` 宏和编译器内建宏双重检测
- **内存屏障**：各架构的 `vd_memory_barrier()` / `vd_read_barrier()` / `vd_write_barrier()`
- **缓存行大小**：`VD_CACHE_LINE_SIZE`，用于对齐优化
- **架构信息**：`VD_ARCH_NAME` / `VD_ARCH_BITS`

```c
#if defined(VD_ARCH_X86_64)
    #define vd_memory_barrier()   __asm__ volatile("mfence" ::: "memory")
#elif defined(VD_ARCH_AARCH64)
    #define vd_memory_barrier()   __asm__ volatile("dsb sy" ::: "memory")
#elif defined(VD_ARCH_RISCV64)
    #define vd_memory_barrier()   __asm__ volatile("fence iorw, iorw" ::: "memory")
#elif defined(VD_ARCH_LOONGARCH64)
    #define vd_memory_barrier()   __asm__ volatile("dbar 0" ::: "memory")
#elif defined(VD_ARCH_MIPS64EL)
    #define vd_memory_barrier()   __asm__ volatile("sync" ::: "memory")
#endif
```

### 3.3 架构无关设计原则

vdboot 的核心代码（虚拟磁盘驱动、配置解析、菜单系统）是**架构无关**的。
架构差异主要通过以下机制处理：

1. **gnu-efi 库**：提供架构相关的 CRT（`crt0-efi-<arch>.o`）、链接脚本
   （`elf_<arch>_efi.lds`）和 UEFI 调用约定包装
2. **Makefile 条件编译**：根据 `ARCH` 变量选择架构相关的编译选项
3. **arch.h 头文件**：提供少量需要内联汇编的架构相关原语

### 3.4 各架构 UEFI 调用约定

| 架构 | UEFI ABI | 平台 ABI | `uefi_call_wrapper()` 行为 |
|------|----------|----------|---------------------------|
| x86_64 | Microsoft x64 | System V AMD64 | 参数寄存器转换（关键） |
| AArch64 | AAPCS64 | AAPCS64 | 直接透传 |
| RISC-V 64 | RISC-V ELF | RISC-V ELF | 直接透传 |
| LoongArch64 | LoongArch ELF | LoongArch ELF | 直接透传 |
| MIPS64EL | MIPS n64 | MIPS n64 | 直接透传 |

> x86_64 是唯一需要 ABI 转换的架构。UEFI 使用 Microsoft x64 调用约定
> （rcx, rdx, r8, r9 传参），而 Linux 使用 System V AMD64 ABI
> （rdi, rsi, rdx, rcx 传参）。gnu-efi 的 `uefi_call_wrapper()` 自动处理这一差异。

### 3.5 交叉编译工具链

| 架构 | GCC 前缀 | 交叉编译示例 |
|------|----------|------------|
| x86_64 | `x86_64-linux-gnu-` | `make ARCH=x86_64 CROSS_COMPILE=1` |
| AArch64 | `aarch64-linux-gnu-` | `make ARCH=aarch64 CROSS_COMPILE=1` |
| RISC-V 64 | `riscv64-linux-gnu-` | `make ARCH=riscv64 CROSS_COMPILE=1` |
| LoongArch64 | `loongarch64-linux-gnu-` | `make ARCH=loongarch64 CROSS_COMPILE=1` |
| MIPS64EL | `mips64el-linux-gnu-` | `make ARCH=mips64el CROSS_COMPILE=1` |

## 四、核心模块设计

### 4.1 虚拟磁盘抽象层 (VAL)

VAL 是整个项目的核心。它提供统一的块设备接口，屏蔽不同虚拟磁盘格式的差异。

**接口设计：**

```c
typedef struct {
    VD_STATUS (*open)(VDisk *disk, EFI_FILE_PROTOCOL *file);
    VD_STATUS (*read_sectors)(VDisk *disk, vd_u64 lba,
                              vd_u32 count, void *buffer);
    VD_STATUS (*write_sectors)(VDisk *disk, vd_u64 lba,
                               vd_u32 count, const void *buffer);
    VD_STATUS (*flush)(VDisk *disk);
    VD_STATUS (*close)(VDisk *disk);
    VD_STATUS (*get_info)(VDisk *disk, vd_wchar *buf, vd_size len);
} VDiskOps;
```

**格式自动检测：**
通过读取文件头部的 magic number 自动识别虚拟磁盘格式：
- QCOW2: `0x514649FB` (大端序，偏移 0)
- VDI:   `0xBEDA107F` (小端序，偏移 0x40)
- VMDK:  `0x564D444B` (小端序，偏移 0)
- VHD:   `conectix` (文件末尾 512 字节)

> 注意：虚拟磁盘格式的字节序检测与主机架构无关。vdboot 通过 `vd_be32()`/`vd_le32()`
> 等工具函数显式转换字节序，确保在所有架构上正确解析。

### 4.2 Block I/O 仿真层

将 VAL 暴露为标准 UEFI 协议，关键流程：

1. 分配 `VDBlockDevice` 结构体
2. 填充 `EFI_BLOCK_IO_MEDIA` 描述磁盘参数
3. 实现 `Reset/ReadBlocks/WriteBlocks/FlushBlocks` 回调
4. 调用 `InstallMultipleProtocolInterfaces()` 注册到 UEFI

### 4.3 操作系统加载器

**Linux:**
1. 通过 ESP 文件系统定位 vmlinuz 和 initrd
2. `LoadImage()` 加载内核（EFI stub）
3. 设置 `LoadOptions`（命令行参数）
4. `StartImage()` 启动内核

> 在 AArch64/RISC-V 等架构上，Linux 内核的 EFI stub 入口与 x86_64 不同，
> 但 UEFI `LoadImage()/StartImage()` 接口是统一的。

**Windows (Vista SP1+):**
1. 注册虚拟磁盘为 Block I/O 设备
2. 定位并链式加载 `bootmgfw.efi`
3. Windows Boot Manager 通过标准协议访问虚拟磁盘

> 注意：Windows 目前仅支持 x86_64 和 AArch64 架构的 UEFI 引导。

**FreeBSD:**
1. 定位 `loader.efi`
2. 链式加载，FreeBSD loader 自行发现 Block I/O 设备

## 五、差分盘链处理

```
read(lba):
  if lba 在当前层已分配:
    return 当前层数据
  else if 有 parent 盘:
    return parent.read(lba)  // 递归
  else:
    return 全零
```

链深度限制为 16 层（`VD_MAX_CHAIN_DEPTH`），防止栈溢出。

## 六、内存管理策略

UEFI 阶段内存有限，采用以下策略：
- 所有分配通过 `vd_alloc()/vd_free()` 包装 UEFI `AllocatePool/FreePool`
- L2 表使用单条目缓存，避免一次性加载全部表
- BAT/Block Map 必须全部加载（索引查找需要）
- 建议预分配上限 64 MiB（`VD_ALLOC_POOL_SIZE`）

> 在不同架构上，UEFI 固件提供的内存池大小可能不同。AArch64/RISC-V 平台的
> 某些固件可能提供较少的引导内存，应注意内存使用的优化。

## 七、数据流

```
用户选择启动项
    │
    ▼
vd_config_load() → 解析 INI 配置
    │
    ▼
vdisk_open_path() → 打开虚拟磁盘文件
    │
    ├─→ vdisk_detect_format() → 识别格式
    ├─→ format_ops->open()   → 解析格式头
    │
    ▼
vd_blockio_install() → 注册为 UEFI 块设备
    │
    ▼
vd_loader_boot() → 根据类型分派加载器
    │
    ├─→ Linux:   LoadImage(vmlinuz) → StartImage()
    ├─→ Windows: LoadImage(bootmgfw.efi) → StartImage()
    └─→ FreeBSD: LoadImage(loader.efi) → StartImage()
```

## 八、QEMU 测试矩阵

| 架构 | QEMU 命令 | 机器类型 | 固件 |
|------|----------|---------|------|
| x86_64 | `qemu-system-x86_64` | 默认 (pc/q35) | OVMF |
| AArch64 | `qemu-system-aarch64` | `-M virt -cpu cortex-a72` | AAVMF |
| RISC-V 64 | `qemu-system-riscv64` | `-M virt` | EDK2-RISCV |
| LoongArch64 | `qemu-system-loongarch64` | `-M virt` | EDK2-LoongArch |
| MIPS64EL | `qemu-system-mips64el` | `-M malta` | 需自定义 |
