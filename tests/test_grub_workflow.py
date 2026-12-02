import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


REPO = Path(__file__).resolve().parents[1]
TOOLS = REPO / "tools"
LINUX = """[entry:linux]
type = linux
title = Guest's Linux
volume_uuid = 1234-ABCD
disk = \\images\\guest.raw
partition = gpt3
kernel = /boot/vmlinuz
initrd = /boot/initrd.img
cmdline = root=UUID=aabb-1234 ro quiet
"""


class WorkflowTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.work = Path(directory.name)

    def process(self, tool, *arguments, check=True):
        return subprocess.run([TOOLS / tool, *arguments], check=check, capture_output=True, text=True)

    def generate(self, content, *arguments, check=True):
        ini = self.work / "vdboot.ini"
        ini.write_text(content)
        return self.process("vdboot-mkconfig", ini, *arguments, check=check)

    def test_linux_render_loads_initrd_and_uses_image_partition(self):
        config = self.generate("[general]\nserial=true\ndefault=linux\n" + LINUX).stdout
        self.assertIn("loopback vdboot_image", config)
        self.assertIn("'(vdboot_image,gpt3)/boot/vmlinuz'", config)
        self.assertIn("initrd '(vdboot_image,gpt3)/boot/initrd.img'", config)
        self.assertIn("rd.vdboot.image=/images/guest.raw", config)
        self.assertIn("'Guest'\\''s Linux'", config)
        subprocess.run([os.environ.get("GRUB_SCRIPT_CHECK", "grub-script-check"), "/dev/stdin"],
                       input=config, text=True, check=True)

    def test_windows_and_freebsd_resolve_a_real_efi_volume(self):
        config = self.generate("""[entry:windows]
type=windows
efi_uuid=AABB-CCDD
volume_uuid=1234-ABCD
disk=/Windows Images/production.vhdx
[entry:freebsd]
type=freebsd
efi_uuid=1133-5577
""").stdout
        self.assertIn("'/Windows Images/production.vhdx'", config)
        self.assertIn('set root="$vdboot_target"', config)
        self.assertIn("chainloader '/EFI/Microsoft/Boot/bootmgfw.efi'", config)
        self.assertIn("chainloader '/efi/freebsd/loader.efi'", config)
        subprocess.run([os.environ.get("GRUB_SCRIPT_CHECK", "grub-script-check"), "/dev/stdin"],
                       input=config, text=True, check=True)

    def test_unsupported_input_preserves_existing_config(self):
        output = self.work / "grub.cfg"
        output.write_text("previous\n")
        cases = [(LINUX.replace(".raw", ".qcow2"), "vdboot-prepare"),
                 (LINUX.replace("root=UUID=aabb-1234", "root=/dev/sda1"), "root=UUID"),
                 (LINUX.replace("root=UUID=aabb-1234", "root=UUID=1234-abcd"), "must differ"),
                 (LINUX.replace("ro quiet", "ro rd.vdboot.mode=rw"), "overrides"),
                 (LINUX.replace("/boot/initrd.img", ""), "initrd"),
                 ("[general]\ndefault=missing\n" + LINUX, "does not exist"),
                 ("[entry:freebsd]\ntype=freebsd\nefi_uuid=ABCD\ndisk=/freebsd.vdi\n", "OS-visible disk")]
        for config, error in cases:
            with self.subTest(error=error):
                result = self.generate(config, "-o", output, check=False)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)
                self.assertEqual(output.read_text(), "previous\n")

    def test_install_checks_and_preserves_existing_esp_files(self):
        esp = self.work / "esp"
        esp.mkdir()
        efi = self.work / "vdboot.efi"
        efi.write_bytes(b"vdboot EFI")
        (self.work / "vdboot.platform").write_text("BOOTX64.EFI\n")
        ini = self.work / "vdboot.ini"
        ini.write_text(LINUX)
        options = ("--esp", esp, "--efi-source", efi)
        destination = esp / "EFI/vdboot"
        fallback = esp / "EFI/BOOT/BOOTX64.EFI"
        missing_config = self.process("vdboot-install", *options, "--no-bootnumber", check=False)
        self.assertNotEqual(missing_config.returncode, 0)
        self.process("vdboot-install", *options, "--config", ini, "--removable", "--dry-run")
        self.assertEqual(list(esp.iterdir()), [])
        self.process("vdboot-install", *options, "--config", ini, "--removable")
        self.assertEqual(fallback.read_bytes(), efi.read_bytes())
        self.assertEqual((destination / "vdboot.efi").read_bytes(), efi.read_bytes())
        grub = destination / "grub.cfg"
        previous = grub.read_bytes()
        ini.write_text("[general]\ndefault=missing\n" + LINUX)
        invalid = self.process("vdboot-install", *options, "--config", ini, "--removable", check=False)
        self.assertNotEqual(invalid.returncode, 0)
        fallback.write_bytes(b"another bootloader")
        occupied = self.process("vdboot-install", *options, "--removable", check=False)
        self.assertNotEqual(occupied.returncode, 0)
        self.assertEqual(fallback.read_bytes(), b"another bootloader")
        self.process("vdboot-install", *options, "--removable", "--force")
        self.assertEqual(fallback.read_bytes(), efi.read_bytes())
        self.assertEqual(grub.read_bytes(), previous)

    @unittest.skipUnless(shutil.which("qemu-img") and shutil.which("qemu-io"), "requires QEMU image tools")
    def test_prepare_all_image_types(self):
        raw = self.work / "source.raw"
        raw.write_bytes(bytes(range(256)) * 262144)
        variants = [("qcow2", "qcow2", ["-c"]), ("vpc", "vhd", ["-o", "subformat=fixed"]),
                    ("vpc", "vhd", ["-o", "subformat=dynamic"]), ("vhdx", "vhdx", []),
                    ("vmdk", "vmdk", []), ("vdi", "vdi", [])]
        for index, (image_format, suffix, extra) in enumerate(variants):
            with self.subTest(image_format=image_format, extra=extra):
                source = self.work / f"source-{index}.{suffix}"
                output = self.work / f"prepared-{index}.raw"
                subprocess.run(["qemu-img", "convert", "-f", "raw", "-O", image_format,
                                *extra, raw, source], check=True)
                if shutil.which("xxd"):
                    self.assertEqual(self.process("vdboot-probe", "-f", source).stdout.strip(), suffix)
                self.process("vdboot-prepare", source, output)
                subprocess.run(["qemu-img", "compare", "-q", "-f", "raw", "-F", "raw", raw, output], check=True)
                self.assertNotEqual(self.process("vdboot-prepare", source, output, check=False).returncode, 0)

    @unittest.skipUnless(shutil.which("qemu-img") and shutil.which("qemu-io"), "requires QEMU image tools")
    def test_prepare_flattens_qcow2_backing_chain(self):
        base = self.work / "base.qcow2"
        snapshot = self.work / "snapshot.qcow2"
        result = self.work / "prepared.raw"
        subprocess.run(["qemu-img", "create", "-q", "-f", "qcow2", base, "4M"], check=True)
        subprocess.run(["qemu-io", "-f", "qcow2", "-c", "write -P 0x45 0 512", base], check=True, capture_output=True)
        subprocess.run(["qemu-img", "create", "-q", "-f", "qcow2", "-F", "qcow2", "-b", base, snapshot], check=True)
        subprocess.run(["qemu-io", "-f", "qcow2", "-c", "write -P 0x78 1M 512", snapshot], check=True, capture_output=True)
        self.process("vdboot-prepare", snapshot, result)
        with result.open("rb") as disk:
            self.assertEqual(disk.read(512), b"\x45" * 512)
            disk.seek(1024 * 1024)
            self.assertEqual(disk.read(512), b"\x78" * 512)
        base.unlink()
        missing = self.work / "missing.raw"
        self.assertNotEqual(self.process("vdboot-prepare", snapshot, missing, check=False).returncode, 0)
        self.assertFalse(missing.exists())
