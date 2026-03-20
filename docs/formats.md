# 虚拟磁盘格式技术文档

## 一、VHD (Virtual Hard Disk)

### 1.1 概述

微软在 2006 年发布的虚拟磁盘格式，被 Hyper-V、Virtual PC 等广泛使用。
格式简单，适合作为入门实现。

### 1.2 文件结构

**Fixed VHD:**
```
┌──────────────────────────┐
│     Raw Disk Data        │  ← 与物理磁盘完全相同的原始数据
│     (N bytes)            │
├──────────────────────────┤
│     Footer (512 bytes)   │  ← "conectix" 签名
└──────────────────────────┘
```

**Dynamic VHD:**
```
┌──────────────────────────┐
│  Footer Copy (512 bytes) │  ← 冗余副本
├──────────────────────────┤
│  Dynamic Header (1024)   │  ← "cxsparse" 签名
├──────────────────────────┤
│  BAT (Block Alloc Table) │  ← 每项 4 字节，指向数据块
├──────────────────────────┤
│  Data Blocks ...         │  ← 每个块 = 位图 + 数据
│  ┌────────────────────┐  │
│  │ Bitmap (n sectors) │  │
│  │ Data (block_size)  │  │
│  └────────────────────┘  │
├──────────────────────────┤
│  Footer (512 bytes)      │
└──────────────────────────┘
```

### 1.3 关键数据结构

- **Footer**: 512 字节，包含 cookie("conectix")、磁盘大小、磁盘类型、UUID
- **Dynamic Header**: BAT 偏移、block_size（通常 2MB）、父盘信息
- **BAT**: 每个条目是一个扇区号，指向对应的数据块；`0xFFFFFFFF` 表示未分配
- **位图**: 每个数据块前有一个位图，标记哪些扇区已写入

### 1.4 读取算法

```
read(lba):
    block_idx = lba / sectors_per_block
    sector_in_block = lba % sectors_per_block
    
    bat_entry = BAT[block_idx]  (大端序)
    if bat_entry == 0xFFFFFFFF:
        return zeros  // 或递归到 parent（差分盘）
    
    data_offset = bat_entry * 512 + bitmap_size + sector_in_block * 512
    return file_read(data_offset)
```

---

## 二、VMDK (Virtual Machine Disk)

### 2.1 概述

VMware 的虚拟磁盘格式。有多种子类型，vdboot 主要支持 monolithic sparse。

### 2.2 Sparse VMDK 结构

```
┌──────────────────────────┐
│  Sparse Header (512)     │  ← VMDK magic 0x564D444B
├──────────────────────────┤
│  Embedded Descriptor     │  ← 文本格式的描述信息
├──────────────────────────┤
│  Grain Directory (GD)    │  ← 一级索引：指向 Grain Table
├──────────────────────────┤
│  Grain Tables (GT)       │  ← 二级索引：指向实际数据 Grain
├──────────────────────────┤
│  Data Grains ...         │  ← 实际数据（通常 64KB/grain）
└──────────────────────────┘
```

### 2.3 二级查找

```
read(lba):
    grain_table_coverage = grain_size * gtes_per_gt
    
    gd_idx = lba / grain_table_coverage
    gt_offset = GD[gd_idx]  (小端序，单位：扇区)
    
    if gt_offset == 0:
        return zeros
    
    lba_in_gd = lba % grain_table_coverage
    gt_idx = lba_in_gd / grain_size
    grain_offset = GT[gt_idx]  (小端序，单位：扇区)
    
    if grain_offset == 0:
        return zeros
    
    sector_in_grain = lba_in_gd % grain_size
    return file_read(grain_offset * 512 + sector_in_grain * 512)
```

---

## 三、VDI (Virtual Disk Image)

### 3.1 概述

VirtualBox 原生格式。结构较简单，使用一维的 Block Map 索引。

### 3.2 文件结构

```
┌──────────────────────────┐
│  Pre-Header (64 bytes)   │  ← 文件信息字符串 + 签名 0xBEDA107F
├──────────────────────────┤
│  Header (~400 bytes)     │  ← 磁盘参数、UUID、Block Map 偏移
├──────────────────────────┤
│  Block Map               │  ← 每项 4 字节，逻辑块→物理块映射
├──────────────────────────┤
│  Data Blocks ...         │  ← 实际数据（通常 1MB/block）
└──────────────────────────┘
```

### 3.3 读取算法

```
read(lba):
    block_idx = lba / sectors_per_block
    sector_in_block = lba % sectors_per_block
    
    phys_block = BlockMap[block_idx]  (小端序)
    
    if phys_block == 0xFFFFFFFF (FREE) or 0xFFFFFFFE (ZERO):
        return zeros  // 或递归到 parent
    
    data_offset = data_start + phys_block * block_size + sector_in_block * 512
    return file_read(data_offset)
```

---

## 四、QCOW2 (QEMU Copy-On-Write v2)

### 4.1 概述

QEMU 原生格式，功能最丰富也最复杂。支持压缩、加密、快照和 backing file 链。

### 4.2 文件结构

```
┌──────────────────────────┐
│  Header (72+ bytes)      │  ← Magic 0x514649FB (大端序)
├──────────────────────────┤
│  L1 Table                │  ← 一级索引：指向 L2 Table
├──────────────────────────┤
│  Refcount Table          │  ← 引用计数管理
├──────────────────────────┤
│  L2 Tables (按需分配)    │  ← 二级索引：指向数据 Cluster
├──────────────────────────┤
│  Data Clusters ...       │  ← 实际数据（通常 64KB/cluster）
├──────────────────────────┤
│  Snapshot Table          │  ← 快照元数据
└──────────────────────────┘
```

### 4.3 L1/L2 二级表查找

所有多字节字段使用**大端序**。

```
cluster_bits = header.cluster_bits  (通常 16, 即 64KB)
l2_bits = cluster_bits - 3          (L2 条目大小为 8 字节)
l2_entries = 2^l2_bits

read(lba):
    byte_offset = lba * 512
    
    l1_idx = byte_offset >> (cluster_bits + l2_bits)
    l1_entry = L1[l1_idx]  (大端序)
    l2_offset = l1_entry & 0x00FFFFFFFFFFFE00
    
    if l2_offset == 0:
        return parent.read(lba) 或 zeros
    
    l2_idx = (byte_offset >> cluster_bits) & (l2_entries - 1)
    l2_entry = L2_table_at(l2_offset)[l2_idx]  (大端序)
    
    if l2_entry == 0:
        return parent.read(lba) 或 zeros
    
    if l2_entry & (1 << 62):  // 压缩标志
        return decompress(...)  // zlib/zstd
    
    cluster_offset = (l2_entry & 0x00FFFFFFFFFFFE00)
                     + (byte_offset & (cluster_size - 1))
    return file_read(cluster_offset)
```

### 4.4 Backing File 链

QCOW2 支持通过 `backing_file` 指定父盘路径。读取时若当前层未分配，
递归查找父盘。链深度限制为 16 层。

```
┌──────────┐    ┌──────────┐    ┌──────────┐
│ snapshot3 │───▶│ snapshot2 │───▶│ base.qcow2│
│ (当前层)  │    │ (父盘1)   │    │ (根盘)    │
└──────────┘    └──────────┘    └──────────┘
     ▲
     │ read 时若未分配，沿链回溯
```

### 4.5 压缩簇（待实现）

压缩簇的 L2 条目格式不同：
- bit 62 = 1 表示压缩
- bit 61-0 包含压缩数据的偏移和大小
- 需要 zlib 或 zstd 解压

---

## 五、格式对比

| 特性 | VHD | VMDK | VDI | QCOW2 |
|------|-----|------|-----|-------|
| 字节序 | 大端 | 小端 | 小端 | 大端 |
| 索引层级 | 1 (BAT) | 2 (GD+GT) | 1 (Block Map) | 2 (L1+L2) |
| 分配单元 | Block (2MB) | Grain (64KB) | Block (1MB) | Cluster (64KB) |
| 压缩 | ❌ | ❌ | ❌ | ✅ (zlib/zstd) |
| 加密 | ❌ | ❌ | ❌ | ✅ (AES) |
| 差分链 | ✅ | ✅ | ✅ | ✅ |
| 快照 | ❌ | ❌ | ✅ | ✅ |
| 实现复杂度 | 低 | 中 | 低 | 高 |
