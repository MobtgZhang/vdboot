# 一些想法
这个项目其实就是vboot 项目的一个续编，用于动态，固定，差分虚拟硬盘的物理机启动方法（VMDK,VHD,VDI,QCOW2）。

当然，我的想法是，这样可以UEFI从文件启动Linux 系统，Windows 系统（主要是针对WindowsXP UEFI, Windows Vista UEFI）,FreeBSD 系统启动方法。

GRUB 主要的一个问题是，它在加载过程中不能挂在虚拟硬盘，这个很不好，所以需要重写这个项目。


请你按照/home/mobtgzhang/github/VBoot-VD/idea/think.md 中的一些想法，创建这个项目。可以参考GRUB 代码，FreeBSD、 Linux 系统的一些启动方法等。用C 语言写吧，最后新建一个docs文件夹写这个项目的教程，以及简短的README.md 文件。
