# 开发指南

## 项目结构

```
vdboot/
├── Makefile                顶层 Makefile（多架构支持）
├── README.md               项目说明
├── src/
│   ├── include/
│   │   ├── vdboot.h        主头文件
│   │   └── vdboot/
│   │       ├── arch.h      架构抽象层（内存屏障、架构检测）
│   │       ├── types.h     基础类型定义
│   │       ├── error.h     错误码
│   │       ├── vdisk.h     虚拟磁盘抽象层接口
│   │       ├── blockio.h   Block I/O 协议接口
│   │       ├── config.h    配置解析器接口
│   │       ├── loader.h    操作系统加载器接口
│   │       ├── util.h      工具函数
│   │       ├── menu.h      启动菜单接口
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
│       ├── util.c          文件 I/O 和字节序
│       ├── mem.c           内存管理
│       ├── string.c        字符串操作
│       └── print.c         控制台输出
├── build/                  构建输出目录
├── scripts/
│   ├── build.sh            构建辅助脚本（多架构）
│   ├── qemu-test.sh        QEMU 测试脚本（多架构）
│   └── tests.sh            综合测试脚本（多架构）
├── tests/                  单元测试（主机端）
├── docs/                   文档
└── idea/                   设计笔记
```

## 编码规范

### 命名约定

- **函数**: `vd_` 前缀 + 模块名 + 动词，如 `vd_blockio_install()`
- **类型**: `VD` 前缀 + PascalCase，如 `VDBlockDevice`
- **宏**: `VD_` 前缀 + UPPER_CASE，如 `VD_SECTOR_SIZE`
- **架构宏**: `VD_ARCH_` 前缀，如 `VD_ARCH_AARCH64`
- **私有函数**: `static`，模块内部使用

### 内存管理

```c
void *buf = vd_alloc(size);
if (!buf)
    return VD_ERR_OUT_OF_MEMORY;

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

### 字节序处理

虚拟磁盘格式使用固定字节序（VHD/QCOW2 用大端，VMDK/VDI 用小端）。
**必须使用显式字节序转换函数**，不能假设主机字节序：

```c
vd_u32 value = vd_be32(raw_value);   /* 大端 → 主机序 */
vd_u32 value = vd_le32(raw_value);   /* 小端 → 主机序 */
```

> 这在多架构支持中尤为重要：x86_64 是小端序，而字节序处理必须在所有架构上一致。
> 目前支持的五个架构都是小端序，但代码仍应通过显式转换保持可移植性。

## 多架构开发注意事项

### 编写架构无关的代码

1. **不要使用架构相关的内联汇编**（除非在 `arch.h` 中）
2. **不要假设指针大小**：虽然当前所有目标架构都是 64 位，使用 `vd_size` 而非硬编码
3. **不要假设字节序**：使用 `vd_be*()` / `vd_le*()` 转换
4. **不要假设对齐**：使用 `VD_PACKED` 和显式对齐属性
5. **使用 UEFI 标准 API**：`uefi_call_wrapper()` 在各架构上自动处理 ABI 差异

### 架构相关代码的位置

如果必须编写架构相关代码，放置在以下位置：

- **内存屏障、缓存操作**：`src/include/vdboot/arch.h`
- **编译选项**：`Makefile` 的 `ARCH_CFLAGS` 部分
- **测试配置**：`scripts/` 中的各架构 QEMU 配置

### 测试多架构

```bash
# 编译并测试所有架构
for arch in x86_64 aarch64 riscv64 loongarch64 mips64el; do
    echo "=== Building $arch ==="
    make clean
    make ARCH=$arch CROSS_COMPILE=1
done

# 使用 QEMU 测试指定架构
ARCH=aarch64 ./scripts/tests.sh qemu
ARCH=riscv64 ./scripts/tests.sh qemu
```

### 各架构编译选项说明

| 架构 | 特殊编译选项 | 说明 |
|------|------------|------|
| x86_64 | `-mno-red-zone -maccumulate-outgoing-args` | UEFI 中断处理需要禁用 red zone |
| aarch64 | `-mstrict-align` | 确保严格对齐访问 |
| riscv64 | `-mno-relax -march=rv64gc -mabi=lp64d` | 禁用链接松弛，指定 ISA 和 ABI |
| loongarch64 | `-march=loongarch64 -mabi=lp64d` | 指定架构和 ABI |
| mips64el | `-march=mips64r2 -mabi=64 -mel` | MIPS64r2，n64 ABI，小端 |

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
    return VD_SUCCESS;
}

static VD_STATUS newformat_read_sectors(VDisk *disk, vd_u64 lba,
                                        vd_u32 count, void *buffer)
{
    return VD_SUCCESS;
}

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

## 添加新的架构支持

如果需要添加新架构（如 arm 32-bit），需要修改以下文件：

1. **`Makefile`**：添加新的 `ifeq ($(ARCH),newarch)` 条件块
2. **`src/include/vdboot/arch.h`**：添加架构检测和平台原语
3. **`scripts/build.sh`**：添加依赖安装支持
4. **`scripts/qemu-test.sh`**：添加 QEMU 启动配置
5. **`scripts/tests.sh`**：添加测试配置
6. **`docs/`**：更新文档

## 调试

### 编译时调试

```bash
make DEBUG=1
# 或多架构：
make ARCH=aarch64 CROSS_COMPILE=1 DEBUG=1
```

这会：
- 启用 `-O0 -g` 编译选项
- 定义 `VDBOOT_DEBUG` 宏
- `vd_debug()` 的输出会显示在控制台

### QEMU 调试

```bash
# x86_64
qemu-system-x86_64 ... -s -S
gdb build/vdboot.so
(gdb) target remote :1234
(gdb) break efi_main
(gdb) continue

# AArch64
qemu-system-aarch64 -M virt -cpu cortex-a72 ... -s -S
gdb-multiarch build/vdboot.so
(gdb) set architecture aarch64
(gdb) target remote :1234

# RISC-V 64
qemu-system-riscv64 -M virt ... -s -S
gdb-multiarch build/vdboot.so
(gdb) set architecture riscv:rv64
(gdb) target remote :1234
```

### 常用调试输出

```c
vd_debug(L"Arch: %s", VD_ARCH_NAME_W);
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

### 多架构测试

```bash
# 运行单元测试（不依赖架构）
make test-unit

# 运行指定架构的 QEMU 集成测试
ARCH=x86_64 ./scripts/tests.sh qemu
ARCH=aarch64 ./scripts/tests.sh qemu
ARCH=riscv64 ./scripts/tests.sh qemu

# 运行所有测试
ARCH=aarch64 ./scripts/tests.sh all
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

### Phase 3 - 多架构支持 ✅
- [x] AArch64 (ARM 64-bit) 支持
- [x] RISC-V 64 支持
- [x] LoongArch64 支持
- [x] MIPS64EL 支持（实验性）
- [x] 架构抽象层 (arch.h)
- [x] 多架构构建系统
- [x] 多架构 QEMU 测试脚本

### Phase 4 - 高级特性
- [ ] QCOW2 差分链（backing file 自动跟踪）
- [ ] QCOW2 zlib 压缩簇解压
- [ ] VHD Differencing 完善
- [ ] Windows Vista VHD 原生启动
- [ ] 写入支持（CoW）

### Phase 5 - 稳定化
- [ ] 错误恢复机制
- [ ] 配置 UI 美化
- [ ] 性能优化（多级缓存）
- [ ] 文档完善
- [ ] 各架构真实硬件测试
