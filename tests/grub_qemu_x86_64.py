import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time


REPO = Path(__file__).resolve().parents[1]
HOST_UUID = "12345678-1234-4321-abcd-000000000001"
ROOT_UUID = "12345678-1234-4321-abcd-000000000002"
CHAIN_UUID = "C0DE-1234"
CHAIN_MARKER = "VDBOOT_QEMU_CHAINLOADER_OK"
LINUX_RW_MARKER = "VDBOOT_QEMU_LINUX_WRITE_OK"
LINUX_RO_MARKER = "VDBOOT_QEMU_LINUX_PERSISTED_OK"


def run(*command, **kwargs):
    return subprocess.run(command, check=True, **kwargs)


def empty_disk(path, size_mib):
    with path.open("wb") as disk:
        disk.truncate(size_mib * 1024 * 1024)


def add_linux_disk(work):
    version = os.environ.get("VDBOOT_TEST_KERNEL_RELEASE", "")
    running_image = Path("/boot/vmlinuz")
    candidate = Path(os.environ.get("VDBOOT_TEST_KERNEL", running_image)).resolve()
    if not candidate.is_file() or not os.access(candidate, os.R_OK):
        raise RuntimeError("set VDBOOT_TEST_KERNEL to a readable x86_64 Linux kernel image")
    if not version:
        version = candidate.name.removeprefix("vmlinuz-")
    if not (Path("/lib/modules") / version).is_dir():
        raise RuntimeError("set VDBOOT_TEST_KERNEL_RELEASE to the matching installed kernel modules")

    tree = work / "guest"
    (tree / "boot").mkdir(parents=True)
    (tree / "bin").mkdir()
    for directory in ("dev", "proc", "sys", "run", "etc"):
        (tree / directory).mkdir()
    shutil.copyfile(candidate, tree / "boot/vmlinuz")
    shutil.copy2(shutil.which("busybox"), tree / "bin/busybox")
    (tree / "bin/sh").symlink_to("busybox")
    init = tree / "bin/vdboot-test-init"
    init.write_text(f"""#!/bin/sh
set -ef
for option in $(/bin/busybox cat /proc/cmdline); do
    case "$option" in
        rd.vdboot.mode=rw)
            echo written > /etc/vdboot-write-probe
            /bin/busybox sync
            /bin/busybox mount -o remount,ro /
            echo {LINUX_RW_MARKER}
            ;;
        rd.vdboot.mode=ro)
            if ! read -r probe < /etc/vdboot-write-probe || [ "$probe" != written ]; then
                echo 'vdboot: persisted file missing or incorrect'
                exit 1
            fi
            if (echo unexpected > /etc/vdboot-ro-probe) 2>/dev/null; then
                echo 'vdboot: read-only root accepted a write'
                exit 1
            fi
            echo {LINUX_RO_MARKER}
            ;;
    esac
done
/bin/busybox poweroff -f
""")
    init.chmod(0o755)

    conf = work / "initramfs"
    conf.mkdir()
    source_conf = Path("/etc/initramfs-tools/initramfs.conf").read_text()
    (conf / "initramfs.conf").write_text(source_conf + "\nMODULES=list\nCOMPRESS=gzip\n")
    (conf / "modules").write_text("ata_piix\nahci\nsd_mod\n")
    run("make", "--no-print-directory", "install-initramfs", f"INITRAMFS_TOOLS_DIR={conf}", cwd=REPO)
    run("mkinitramfs", "-d", conf, "-o", tree / "boot/initrd.img", version)

    ext = work / "guest.ext4"
    empty_disk(ext, 144)
    run("mke2fs", "-q", "-F", "-t", "ext4", "-U", ROOT_UUID, "-d", tree, ext)
    payload = work / "payload"
    (payload / "images").mkdir(parents=True)
    raw = payload / "images/test.raw"
    empty_disk(raw, 146)
    run("sfdisk", "--quiet", raw, input="label: gpt\nstart=2048, size=294912, type=L\n", text=True)
    with raw.open("r+b") as disk, ext.open("rb") as filesystem:
        disk.seek(1024 * 1024)
        shutil.copyfileobj(filesystem, disk)
    compressed = work / "guest.qcow2"
    run("qemu-img", "convert", "-c", "-f", "raw", "-O", "qcow2", raw, compressed)
    raw.unlink()
    run(REPO / "tools/vdboot-prepare", compressed, raw)
    host = work / "host.ext4"
    empty_disk(host, 192)
    run("mke2fs", "-q", "-F", "-t", "ext4", "-U", HOST_UUID, "-d", payload, host)
    return host


def add_chain_disk(work):
    boot_menu = work / "marker.cfg"
    boot_menu.write_text(f"serial --unit=0 --speed=115200\nterminal_output serial\necho {CHAIN_MARKER}\nhalt\n")
    loader = work / "loader.efi"
    modules = "normal serial terminal echo halt"
    run(os.environ["GRUB_MKSTANDALONE"], "-O", os.environ["GRUB_TARGET"],
        "-d", os.environ["GRUB_MODULE_DIR"], f"--modules={modules}", f"--install-modules={modules}",
        "--fonts=", "--themes=", "--locales=", "-o", loader, f"boot/grub/grub.cfg={boot_menu}")
    target = work / "chain.fat"
    empty_disk(target, 32)
    run("mkfs.vfat", "-i", CHAIN_UUID.replace("-", ""), target, stdout=subprocess.DEVNULL)
    run("mmd", "-i", target, "::/EFI", "::/EFI/freebsd", "::/EFI/Microsoft", "::/EFI/Microsoft/Boot")
    for loader_path in ("::/EFI/freebsd/loader.efi", "::/EFI/Microsoft/Boot/bootmgfw.efi"):
        run("mcopy", "-i", target, loader, loader_path)
    vhdx = work / "test.vhdx"
    run("qemu-img", "create", "-q", "-f", "vhdx", vhdx, "1M")
    run("mmd", "-i", target, "::/Windows Images")
    run("mcopy", "-i", target, vhdx, "::/Windows Images/test.vhdx")
    return target


def freebsd_esp_uuid(image):
    table = json.loads(run("sfdisk", "--json", image, capture_output=True).stdout)["partitiontable"]
    for partition in table["partitions"]:
        if partition["type"].lower() in {"ef", "c12a7328-f81f-11d2-ba4b-00a0c93ec93b"}:
            offset = partition["start"] * table["sectorsize"]
            return run("blkid", "-p", "-O", str(offset), "-s", "UUID", "-o", "value", image,
                       capture_output=True, text=True).stdout.strip()
    raise RuntimeError(f"FreeBSD test image has no EFI System Partition: {image}")


def boot(work, efi, default, disks, marker, interactive=False, freebsd_image=None, image_mode="rw"):
    esp = work / "esp"
    esp.mkdir(exist_ok=True)
    ini = work / "vdboot.ini"
    timeout = -1 if interactive else 0
    freebsd_uuid = freebsd_esp_uuid(freebsd_image) if freebsd_image else CHAIN_UUID
    freebsd_loader = "/EFI/BOOT/BOOTX64.EFI" if freebsd_image else "/efi/freebsd/loader.efi"
    ini.write_text(f"""[general]
serial = true
timeout = {timeout}
default = {default}

[entry:linux]
type = linux
volume_uuid = {HOST_UUID}
disk = /images/test.raw
partition = gpt1
kernel = /boot/vmlinuz
initrd = /boot/initrd.img
image_mode = {image_mode}
cmdline = root=UUID={ROOT_UUID} {image_mode} console=ttyS0,115200 init=/bin/vdboot-test-init panic=1

[entry:freebsd]
type = freebsd
efi_uuid = {freebsd_uuid}
loader = {freebsd_loader}

[entry:windows]
type = windows
efi_uuid = {CHAIN_UUID}
volume_uuid = {CHAIN_UUID}
disk = /Windows Images/test.vhdx
""")
    run(REPO / "tools/vdboot-install", "--esp", esp, "--efi-source", efi,
        "--config", ini, "--removable")
    variables = work / "vars.fd"
    shutil.copyfile(os.environ["QEMU_VARS"], variables)
    command = [os.environ["QEMU_SYSTEM"], "-machine", "pc", "-m", "768", "-net", "none",
               "-display", "none", "-monitor", "none", "-serial", "stdio", "-no-reboot",
               "-drive", f'if=pflash,format=raw,readonly=on,file={os.environ["QEMU_FIRMWARE"]}',
               "-drive", f"if=pflash,format=raw,file={variables}", "-drive",
               f"if=ide,format=raw,file=fat:rw:{esp}"]
    for disk in disks:
        command.extend(["-drive", f"if=ide,format=raw,file={disk}"])
    if freebsd_image:
        command.extend(["-drive", f"if=ide,format=raw,snapshot=on,file={freebsd_image}"])
    if interactive:
        run(*command)
        return
    if freebsd_image:
        log_path = work / "freebsd.log"
        with log_path.open("wb") as stream, subprocess.Popen(command, stdout=stream,
                                                              stderr=subprocess.STDOUT) as process:
            deadline = time.monotonic() + 90
            while time.monotonic() < deadline and process.poll() is None:
                if marker.encode() in log_path.read_bytes():
                    process.terminate()
                    process.wait(timeout=5)
                    print(f"PASS FreeBSD installation media: {marker}", flush=True)
                    return
                time.sleep(0.5)
            process.kill()
            raise RuntimeError(f"FreeBSD did not reach the installer\n{log_path.read_text(errors='replace')[-10000:]}")
    try:
        result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                timeout=60 if default == "linux" else 20)
    except subprocess.TimeoutExpired as exc:
        raise RuntimeError(f"{default} timed out\n{(exc.stdout or b'').decode(errors='replace')[-10000:]}") from exc
    log = result.stdout.decode(errors="replace")
    if result.returncode or marker not in log:
        raise RuntimeError(f"{default} failed (QEMU status {result.returncode})\n{log[-10000:]}")
    print(f"PASS {default}: {marker}", flush=True)


def main():
    parser = argparse.ArgumentParser(description="Boot vdboot under OVMF and verify OS handoffs")
    parser.add_argument("efi", type=Path)
    parser.add_argument("--interactive", action="store_true")
    args = parser.parse_args()
    for variable in ("QEMU_FIRMWARE", "QEMU_VARS"):
        value = os.environ.get(variable)
        if not value or not Path(value).is_file():
            parser.error(f"set {variable} to its OVMF firmware file")
    with tempfile.TemporaryDirectory(prefix="vdboot-qemu-") as directory:
        work = Path(directory)
        target = add_chain_disk(work)
        if args.interactive:
            host = add_linux_disk(work)
            boot(work, args.efi, "linux", [host, target], None, interactive=True)
        else:
            for name in ("freebsd", "windows"):
                boot(work, args.efi, name, [target], CHAIN_MARKER)
            host = add_linux_disk(work)
            boot(work, args.efi, "linux", [host], LINUX_RW_MARKER)
            boot(work, args.efi, "linux", [host], LINUX_RO_MARKER, image_mode="ro")
            freebsd_image = os.environ.get("VDBOOT_TEST_FREEBSD_IMAGE")
            if freebsd_image:
                boot(work, args.efi, "freebsd", [], "Welcome to FreeBSD!",
                     freebsd_image=Path(freebsd_image).resolve(strict=True))


if __name__ == "__main__":
    main()
