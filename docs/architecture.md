# vdboot 架构设计文档

## 一、项目总览

vdboot 是一个 UEFI 原生的虚拟硬盘引导器。它在 UEFI 引导阶段直接挂载虚拟磁盘镜像
（VHD、VMDK、VDI、QCOW2），并将其暴露为标准 UEFI 块设备，从而使操作系统加载器
能够透明地从虚拟磁盘启动。

## 二、系统架构

```
┌─────────────────────────────────────────────────────────────┐
│                      UEFI Firmware                           │
└───────────────────────────┬─────────────────────────────────┘
                            │ 加载 vdboot.efi
┌───────────────────────────▼─────────────────────────────────┐
│                    vdboot.efi 主程序                         │
│                                                              │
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

## 三、核心模块设计

### 3.1 虚拟磁盘抽象层 (VAL)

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

### 3.2 Block I/O 仿真层

将 VAL 暴露为标准 UEFI 协议，关键流程：

1. 分配 `VDBlockDevice` 结构体
2. 填充 `EFI_BLOCK_IO_MEDIA` 描述磁盘参数
3. 实现 `Reset/ReadBlocks/WriteBlocks/FlushBlocks` 回调
4. 调用 `InstallMultipleProtocolInterfaces()` 注册到 UEFI

### 3.3 操作系统加载器

**Linux:**
1. 通过 ESP 文件系统定位 vmlinuz 和 initrd
2. `LoadImage()` 加载内核（EFI stub）
3. 设置 `LoadOptions`（命令行参数）
4. `StartImage()` 启动内核

**Windows (Vista SP1+):**
1. 注册虚拟磁盘为 Block I/O 设备
2. 定位并链式加载 `bootmgfw.efi`
3. Windows Boot Manager 通过标准协议访问虚拟磁盘

**FreeBSD:**
1. 定位 `loader.efi`
2. 链式加载，FreeBSD loader 自行发现 Block I/O 设备

## 四、差分盘链处理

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

## 五、内存管理策略

UEFI 阶段内存有限，采用以下策略：
- 所有分配通过 `vd_alloc()/vd_free()` 包装 UEFI `AllocatePool/FreePool`
- L2 表使用单条目缓存，避免一次性加载全部表
- BAT/Block Map 必须全部加载（索引查找需要）
- 建议预分配上限 64 MiB（`VD_ALLOC_POOL_SIZE`）

## 六、数据流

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
