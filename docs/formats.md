# 磁盘镜像格式

Linux 启动项使用 raw 磁盘文件（`.raw` 或 `.img`）。`vdboot-prepare` 调用 `qemu-img convert`，将关机状态下的磁盘镜像转换为独立的 raw 副本。

| 源格式 | 常见扩展名 | `--format` 值 |
| --- | --- | --- |
| Raw | `.raw`、`.img` | `raw` |
| QCOW2 | `.qcow2` | `qcow2` |
| VHD | `.vhd` | `vpc` |
| VHDX | `.vhdx` | `vhdx` |
| VMDK | `.vmdk` | `vmdk` |
| VDI | `.vdi` | `vdi` |

```sh
tools/vdboot-prepare /vm/guest.qcow2 /mnt/images/guest.raw
```

可用 `tools/vdboot-probe --format-only /vm/guest.qcow2` 检查常见镜像头，探测工具需要 `xxd`。

对于 QEMU 能读取的快照链，转换按顶层镜像当前可见的逻辑块内容生成 raw。转换时应保留全部父镜像，并确保相对路径仍然有效。缺少父镜像时转换失败。工具拒绝覆盖现有目标文件。转换保留盘内数据和分区表，独立的快照历史和写入源镜像的后续变化不会出现在 raw 副本中。

Windows 原生启动使用 Microsoft BCD 所指向的 VHDX 文件。具体配置参见[使用指南](usage.md)。
