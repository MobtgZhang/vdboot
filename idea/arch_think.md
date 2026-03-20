# 虚拟硬盘物理机启动项目方案（vdboot）

## 一、项目概述

本项目旨在实现一个 UEFI 原生的虚拟硬盘引导器，能够在引导阶段直接挂载并启动 VMDK、VHD、VDI、QCOW2 等格式的虚拟磁盘镜像，解决 GRUB 无法在加载阶段挂载虚拟硬盘的根本问题。

---

## 二、核心问题分析

### GRUB 的局限性

| 问题          | 描述                                                  |
| ----------- | --------------------------------------------------- |
| 无运行时挂载      | GRUB 模块体系不支持在 Boot 阶段动态解析差分链（snapshot chain）        |
| 差分盘支持缺失     | QCOW2 的 backing file、VMDK 的 extent descriptor 链无法追溯 |
| 写入支持缺失      | 固定/动态盘的写时复制（CoW）机制 GRUB 完全未实现                       |
| UEFI 内存模型冲突 | GRUB 的内存分配与虚拟盘解析所需的堆内存管理不兼容                         |

---

## 三、整体架构设计

```
┌─────────────────────────────────────────────────────────┐
│                   UEFI Firmware                         │
└────────────────────────┬────────────────────────────────┘
                         │ 加载
┌────────────────────────▼────────────────────────────────┐
│              vdboot.efi  （UEFI Application）            │
│  ┌─────────────────────────────────────────────────┐    │
│  │           VDisk Abstraction Layer (VAL)          │    │
│  │  ┌──────┐ ┌──────┐ ┌──────┐ ┌───────────────┐  │    │
│  │  │ VMDK │ │ VHD  │ │ VDI  │ │    QCOW2      │  │    │
│  │  │driver│ │driver│ │driver│ │(+差分链解析)  │  │    │
│  │  └──────┘ └──────┘ └──────┘ └───────────────┘  │    │
│  └─────────────────────────────────────────────────┘    │
│  ┌─────────────────────────────────────────────────┐    │
│  │         Block Device Emulation Layer             │    │
│  │   （向上暴露标准 EFI_BLOCK_IO_PROTOCOL）          │    │
│  └─────────────────────────────────────────────────┘    │
│  ┌──────────────┐  ┌──────────────┐  ┌─────────────┐   │
│  │ Linux Loader │  │  Win Loader  │  │ BSD Loader  │   │
│  │(直接 kexec式) │  │(BCD注入/修复)│  │(loader.efi) │   │
│  └──────────────┘  └──────────────┘  └─────────────┘   │
└─────────────────────────────────────────────────────────┘
```

---

## 四、各模块详细方案

### 4.1 VDisk 抽象层（VAL）

这是整个项目的核心，需实现统一的块设备接口：

```c
typedef struct {
    EFI_STATUS (*open)(VDisk *disk, EFI_FILE_PROTOCOL *file);
    EFI_STATUS (*read_sector)(VDisk *disk, UINT64 lba,
                              UINTN count, VOID *buf);
    EFI_STATUS (*write_sector)(VDisk *disk, UINT64 lba,
                               UINTN count, VOID *buf);
    EFI_STATUS (*close)(VDisk *disk);
    UINT64     total_sectors;
    UINT32     sector_size;
} VDiskOps;
```

**各格式支持要点：**

* **VHD（Fixed/Dynamic/Differencing）**

  * Fixed：纯偏移映射，最简单
  * Dynamic：需解析 BAT（Block Allocation Table）
  * Differencing：需递归追溯 parent locator 链

* **VMDK**

  * 支持 monolithic flat / sparse
  * 需解析 extent descriptor（`*-flat.vmdk` + 描述文件）
  * 差分盘：解析 `parentFileNameHint`

* **VDI**

  * 解析 VDI header，处理 blocks 数组
  * 支持 VDI_IMAGE_TYPE_NORMAL / DIFF

* **QCOW2**（最复杂）

  * 二级 L1/L2 表查找
  * zlib/zstd 压缩簇的实时解压
  * 差分链：递归打开 `backing_file`
  * 写时复制：CoW 需要在 UEFI 内存中维护脏簇映射

### 4.2 Block Device 仿真层

将 VAL 暴露为 UEFI 标准协议，使操作系统加载器可以透明使用：

```
EFI_BLOCK_IO_PROTOCOL   ← 操作系统加载器调用此协议
EFI_DISK_IO_PROTOCOL    ← 文件系统驱动所需
EFI_BLOCK_IO2_PROTOCOL  ← 异步 I/O（可选，提升性能）
```

关键在于 **InstallMultipleProtocolInterfaces** 动态注入一个虚拟设备句柄，令 UEFI 固件将其识别为真实磁盘。

### 4.3 各操作系统引导方案

#### Linux

```
vdboot.efi
  └─► 挂载 QCOW2/VMDK
  └─► 定位 /boot/vmlinuz + /boot/initrd.img
  └─► 通过 EFI_LOAD_FILE2_PROTOCOL 或直接 LoadImage 加载
  └─► 构造 Linux EFI stub 所需 DevicePath
  └─► StartImage() → 内核接管
```

内核通过 EFI stub 自行接管，无需额外处理。关键是向内核传递正确的 `root=` 参数或 initramfs 中内嵌驱动。

#### Windows XP / Vista UEFI（特殊处理）

这是难点，因为 XP/Vista 本身不是原生 UEFI 系统：

```
方案A（推荐）：SeaBIOS/DUET 中间层
  vdboot.efi → 启动 DUET → DUET 提供 BIOS 环境 → ntldr/bootmgr

方案B：直接 CSM 模拟（需固件支持）
  vdboot.efi → 将虚拟盘注册为 INT13h 磁盘 → 交还 CSM

方案C：WinPE + BCD 注入（Vista 可行）
  vdboot.efi → 挂载 VHD → 修改 BCD 中 device 路径
             → 启动 bootmgfw.efi → Vista 接管 VHD（原生支持）
```

> Vista SP1+ 的 bootmgr 原生支持 VHD 启动，可以利用此特性，让 vdboot 负责挂载差分/QCOW2 盘，转换为内存中的临时 VHD 映射后交给 bootmgr。

#### FreeBSD

```
vdboot.efi
  └─► 挂载 VDisk
  └─► 定位 /boot/loader.efi
  └─► LoadImage(loader.efi) + 注入虚拟设备路径
  └─► StartImage()
```

FreeBSD 的 loader.efi 支持通过 Device Path 定位磁盘，注入标准 `EFI_BLOCK_IO_PROTOCOL` 即可。

---

## 五、差分盘（Snapshot）链处理

差分盘的读写是最复杂的部分，核心逻辑如下：

**读操作：**

[
\text{read}(lba) = \begin{cases} \text{当前层数据} & \text{if } lba \in \text{当前层分配表} \ \text{parent.read}(lba) & \text{otherwise（递归）} \end{cases}
]

**写操作（CoW）：**

[
\text{write}(lba, data) \Rightarrow \begin{cases} \text{分配新簇} \ \text{复制原始数据到新簇} \ \text{写入修改数据} \ \text{更新分配表} \end{cases}
]

差分链深度建议限制在 (d \leq 16) 层，超出则提示合并。

---

## 六、项目技术栈

| 层次   | 技术选型                             |
| ---- | -------------------------------- |
| 开发框架 | EDK2（TianoCore UEFI 开发套件）        |
| 语言   | C（主体）+ 少量汇编（CPU 特性检测）            |
| 构建系统 | EDK2 Build System + CMake（工具链部分） |
| 压缩解压 | 内嵌 miniz（QCOW2 zlib 簇）/ zstd 精简版 |
| 测试环境 | QEMU + OVMF（快速迭代）、真实机器验证         |
| 配置格式 | 自定义 INI 格式（避免依赖 JSON 解析库）        |

---

## 七、开发阶段规划

```
Phase 1（基础框架，约 6 周）
  ├─ EDK2 项目骨架
  ├─ VHD Fixed/Dynamic 驱动
  ├─ Block IO 仿真层
  └─ Linux EFI stub 引导测试

Phase 2（格式扩展，约 8 周）
  ├─ VMDK monolithic sparse 驱动
  ├─ VDI 驱动
  ├─ QCOW2 基础（无压缩、无差分）
  └─ FreeBSD loader.efi 引导测试

Phase 3（高级特性，约 10 周）
  ├─ QCOW2 差分链 + zlib/zstd 解压
  ├─ VHD Differencing / VMDK 差分链
  ├─ Windows Vista VHD 引导路径
  └─ DUET 集成（XP 支持）

Phase 4（稳定化，约 4 周）
  ├─ 错误处理与恢复
  ├─ 配置 UI（简易 UEFI Shell 菜单）
  └─ 文档与打包
```

---

## 八、关键挑战与风险

1. **UEFI 内存限制**：QCOW2 差分链 CoW 需要堆内存管理，UEFI 阶段内存分配必须谨慎，建议预分配缓冲池。
2. **Windows XP UEFI**：XP 本身无 UEFI 支持，DUET 路线维护成本高，需评估实际需求量。
3. **写入安全性**：对差分盘写入时，若系统崩溃可能导致链损坏，需实现日志式事务写入。
4. **安全启动（Secure Boot）兼容**：自签名 EFI 应用需要在文档中明确说明 Secure Boot 关闭或注册自签证书的步骤。

---

## 九、参考项目

* **rEFInd**：UEFI 引导管理器，设备路径处理可参考
* **iPXE**：UEFI 网络引导，内存块设备仿真思路可借鉴
* **GRUB 2 loopback 模块**：了解其局限性以明确本项目的差异化
* **VirtualBox VDI 源码**：VDI 格式解析的权威实现
* **QEMU block/qcow2.c**：QCOW2 格式实现的最佳参考

---

是否需要我进一步展开某个具体模块的设计，例如 QCOW2 的 L1/L2 表查找算法、UEFI Block IO 协议注入的具体实现，或 Windows Vista 的 BCD 注入方案？
