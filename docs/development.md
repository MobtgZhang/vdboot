# 开发指南

## 项目结构

```
vdboot/
├── Makefile                顶层 Makefile
├── README.md               项目说明
├── src/
│   ├── include/
│   │   ├── vdboot.h        主头文件
│   │   └── vdboot/
│   │       ├── types.h     基础类型定义
│   │       ├── error.h     错误码
│   │       ├── vdisk.h     虚拟磁盘抽象层接口
│   │       ├── blockio.h   Block I/O 协议接口
│   │       ├── config.h    配置解析器接口
│   │       ├── loader.h    操作系统加载器接口
│   │       ├── util.h      工具函数
│   │       └── print.h     控制台输出
│   ├── boot/
│   │   ├── main.c          UEFI 入口点
│   │   └── menu.c          启动菜单
│   ├── vdisk/
│   │   ├── vdisk.c         VAL 核心（格式检测、分派）
│   │   ├── vhd.c           VHD 驱动
│   │   ├── vmdk.c          VMDK 驱动
│   │   ├── vdi.c           VDI 驱动
│   │   └── qcow2.c         QCOW2 驱动
│   ├── blockio/
│   │   ├── blockio.c       EFI_BLOCK_IO_PROTOCOL 仿真
│   │   └── diskio.c        EFI_DISK_IO_PROTOCOL 仿真
│   ├── fs/
│   │   ├── fat32.c         FAT32 文件系统（只读）
│   │   └── ext4.c          ext4 文件系统（只读）
│   ├── loader/
│   │   ├── linux.c         Linux 加载器
│   │   ├── windows.c       Windows 加载器
│   │   └── freebsd.c       FreeBSD 加载器
│   ├── config/
│   │   └── config.c        INI 配置解析器
│   └── lib/
│       ├── util.c          文件 I/O 和错误码
│       ├── mem.c           内存管理
│       ├── string.c        字符串操作
│       └── print.c         控制台输出
├── build/                  构建输出目录
├── scripts/
│   ├── build.sh            构建辅助脚本
│   ├── qemu-test.sh        QEMU 测试脚本
│   └── tests.sh            综合测试脚本
├── docs/                   文档
└── idea/                   设计笔记
```

## 编码规范

### 命名约定

- **函数**: `vd_` 前缀 + 模块名 + 动词，如 `vd_blockio_install()`
- **类型**: `VD` 前缀 + PascalCase，如 `VDBlockDevice`
- **宏**: `VD_` 前缀 + UPPER_CASE，如 `VD_SECTOR_SIZE`
- **私有函数**: `static`，模块内部使用

### 内存管理

```c
// 总是使用 vd_alloc/vd_free，不要直接调用 UEFI API
void *buf = vd_alloc(size);
if (!buf)
    return VD_ERR_OUT_OF_MEMORY;

// 使用完毕后释放
vd_free(buf);
```

### 错误处理

```c
VD_STATUS status;

status = some_function();
if (VD_IS_ERROR(status)) {
    vd_error(L"Something failed: %s", vd_status_string(status));
    goto cleanup;
}
```

## 添加新的虚拟磁盘格式

1. 创建 `src/vdisk/newformat.c`
2. 实现 `VDiskOps` 接口的所有函数
3. 实现 `vdisk_get_newformat_ops()` 导出函数
4. 在 `src/include/vdboot/vdisk.h` 中：
   - 添加 `VDISK_FORMAT_NEWFORMAT` 枚举值
   - 声明 `vdisk_get_newformat_ops()`
5. 在 `src/vdisk/vdisk.c` 中：
   - 添加 magic number 检测
   - 在 `get_format_ops()` 中添加分支
   - 在 `format_names[]` 中添加名称
6. 在 `Makefile` 的 `VDISK_SRC` 中添加源文件

示例骨架：

```c
static VD_STATUS newformat_open(VDisk *disk, EFI_FILE_PROTOCOL *file)
{
    // 解析文件头
    // 填充 disk->total_sectors, disk->sector_size, disk->type
    // 分配并填充 format_data
    return VD_SUCCESS;
}

static VD_STATUS newformat_read_sectors(VDisk *disk, vd_u64 lba,
                                        vd_u32 count, void *buffer)
{
    // 将 LBA 转换为文件偏移
    // 处理稀疏/未分配区域
    return VD_SUCCESS;
}

// ... 其他函数 ...

static const VDiskOps newformat_ops = {
    .open           = newformat_open,
    .read_sectors   = newformat_read_sectors,
    .write_sectors  = newformat_write_sectors,
    .flush          = newformat_flush,
    .close          = newformat_close,
    .get_info       = newformat_get_info,
};

const VDiskOps *vdisk_get_newformat_ops(void)
{
    return &newformat_ops;
}
```

## 添加新的操作系统加载器

1. 创建 `src/loader/newos.c`
2. 实现 `vd_loader_newos_boot()` 函数
3. 在 `src/include/vdboot/loader.h` 中声明
4. 在 `src/loader/freebsd.c`（或单独的 dispatch 文件）的 `loaders[]` 数组中注册
5. 在 `src/include/vdboot/config.h` 中添加 `VD_BOOT_TYPE_NEWOS`

## 调试

### 编译时调试

```bash
make DEBUG=1
```

这会：
- 启用 `-O0 -g` 编译选项
- 定义 `VDBOOT_DEBUG` 宏
- `vd_debug()` 的输出会显示在控制台

### QEMU 调试

```bash
# 启动 QEMU，等待 GDB 连接
qemu-system-x86_64 ... -s -S

# 另一个终端
gdb build/vdboot.so
(gdb) target remote :1234
(gdb) break efi_main
(gdb) continue
```

### 常用调试输出

```c
vd_debug(L"VHD: block_idx=%u, bat_entry=0x%x", block_idx, bat_entry);
vd_debug(L"QCOW2: L1[%lu]=0x%lx, L2[%u]=0x%lx", l1_idx, l1_entry, l2_idx, l2_entry);
```

## 测试

### 创建测试虚拟磁盘

```bash
# QCOW2
qemu-img create -f qcow2 test.qcow2 1G

# VHD Fixed
qemu-img create -f vpc -o subformat=fixed test-fixed.vhd 1G

# VHD Dynamic
qemu-img create -f vpc -o subformat=dynamic test-dynamic.vhd 1G

# VMDK
qemu-img create -f vmdk test.vmdk 1G

# VDI
qemu-img create -f vdi test.vdi 1G

# QCOW2 with backing file
qemu-img create -f qcow2 base.qcow2 1G
qemu-img create -f qcow2 -b base.qcow2 -F qcow2 snapshot.qcow2
```

## 开发路线

### Phase 1 - 基础框架 ✅
- [x] 项目骨架和构建系统
- [x] UEFI 入口点和启动菜单
- [x] VHD Fixed/Dynamic 驱动
- [x] Block I/O 仿真层
- [x] 配置解析器

### Phase 2 - 格式扩展
- [x] VMDK sparse 驱动
- [x] VDI 驱动
- [x] QCOW2 基础（L1/L2 表）
- [ ] FAT32/ext4 文件系统完善
- [ ] Linux 加载器测试

### Phase 3 - 高级特性
- [ ] QCOW2 差分链（backing file 自动跟踪）
- [ ] QCOW2 zlib 压缩簇解压
- [ ] VHD Differencing 完善
- [ ] Windows Vista VHD 原生启动
- [ ] 写入支持（CoW）

### Phase 4 - 稳定化
- [ ] 错误恢复机制
- [ ] 配置 UI 美化
- [ ] 性能优化（多级缓存）
- [ ] 文档完善
- [ ] 真实硬件测试
