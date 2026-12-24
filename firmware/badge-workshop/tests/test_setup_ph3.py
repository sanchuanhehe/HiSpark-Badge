"""运行 uv run --no-project --python 3.12 python -m unittest discover -s tests。"""
from io import BytesIO
from pathlib import Path
import os
import sys
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import ph3_flash as flash


class FlashSetup(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        self.root = self.base / "badge-workshop"
        self.root.mkdir()
        self.enterContext(patch.object(flash, "ROOT", self.root))
        self.enterContext(patch.dict(os.environ, FBB_INSTALL_DIR=str(self.base / "fbb")))
        self.system = flash.platform_name(sys.platform, flash.platform.machine())
        self.name = "hsflash.exe" if sys.platform == "win32" else "hsflash"
        self.original = self.base / "fbb/tools/hs-flash/old" / self.name
        self.create_tool(self.original, b"official")
        self.new = self.base / "hs-flash-PH3" / self.system / self.name
        self.create_tool(self.new, b"test-ph3")
        archive = self.base / "example.zip"
        with ZipFile(archive, "w") as zipped:
            for p in self.new.parent.rglob("*"):
                if p.is_file():
                    zipped.write(p, p.relative_to(self.base))
        self.zip = archive.read_bytes()
        self.enterContext(patch.dict(flash.ARTIFACTS, {self.system: (flash.digest(archive), flash.digest(self.new))}))
        self.probe = self.enterContext(patch.object(flash.subprocess, "check_output",
                                      return_value=flash.VERSION + " --board hispark_badge"))
        self.fetch = self.enterContext(patch.object(flash, "urlopen"))

    @staticmethod
    def create_tool(path, data):
        for file in (path, path.parent / "config/burn.config", path.parent / "ChipProperties/ws53.txt"):
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_bytes(data)

    def test_platforms(self):
        for system, machine, name in (("win32", "AMD64", "Windows-x64"), ("darwin", "arm64", "macOS-universal"),
                                      ("darwin", "x86_64", "macOS-universal"), ("linux", "x86_64", "Linux-x64"),
                                      ("linux", "aarch64", "Linux-arm64")):
            self.assertEqual(flash.platform_name(system, machine), name)
        with self.assertRaises(SystemExit):
            flash.platform_name("linux", "armv7l")

    def test_offline_and_mirror(self):
        self.new.unlink()
        with self.assertRaises(SystemExit):
            flash.ensure_tool(check=True)
        self.fetch.assert_not_called()
        self.fetch.side_effect = [BytesIO(b"<html>"), BytesIO(self.zip)]
        tool = flash.ensure_tool()
        self.assertEqual(flash.ensure_tool(check=True), tool)
        self.assertEqual(self.fetch.call_count, 2)
        self.assertEqual(self.original.read_bytes(), b"official")
        tool.write_bytes(b"changed")
        with self.assertRaises(SystemExit):
            flash.ensure_tool()

    def test_bad_download_never_runs(self):
        self.new.unlink()
        self.fetch.side_effect = [OSError("offline"), BytesIO(b"corrupt")]
        with self.assertRaises(SystemExit):
            flash.ensure_tool()
        self.probe.assert_not_called()
        self.assertFalse(list(self.root.rglob(self.name)))

    def test_backup_restore_and_external_change(self):
        flash.switch_fbb()
        flash.switch_fbb()
        self.assertEqual(self.original.read_bytes(), b"test-ph3")
        flash.switch_fbb(restore=True)
        self.assertEqual(self.original.read_bytes(), b"official")
        flash.switch_fbb()
        self.original.write_bytes(b"upgraded")
        with self.assertRaises(SystemExit):
            flash.switch_fbb(restore=True)
        self.assertEqual(self.original.read_bytes(), b"upgraded")
        self.fetch.assert_not_called()

    def test_provision_missing_tools_only_on_replace(self):
        home = self.base / "empty"
        dest = home / "tools/hs-flash/original" / self.name
        with patch.dict(os.environ, FBB_INSTALL_DIR=str(home), FBB_SDK_DIR="other"), \
                patch.object(flash.shutil, "which", return_value="fbb"), \
                patch.object(flash.subprocess, "run") as run:
            with self.assertRaises(SystemExit):
                flash.switch_fbb(restore=True)
            run.assert_not_called()
            run.side_effect = lambda *a, **kw: self.create_tool(dest, b"official")
            flash.switch_fbb()
            self.assertEqual(run.call_args.args[0], ["fbb", "setup", "--skip-python"])
            self.assertNotIn("FBB_SDK_DIR", run.call_args.kwargs["env"])
            flash.switch_fbb(restore=True)
            self.assertEqual(dest.read_bytes(), b"official")

    def test_ambiguous_install(self):
        self.create_tool(self.original.parent.parent / "other" / self.name, b"other")
        with self.assertRaises(SystemExit):
            flash.switch_fbb()
        self.assertEqual(self.original.read_bytes(), b"official")

    def test_failed_probe_rolls_back(self):
        self.probe.side_effect = [flash.VERSION, "--board hispark_badge", "invalid"]
        with self.assertRaises(SystemExit):
            flash.switch_fbb()
        self.assertEqual(self.original.read_bytes(), b"official")

    def test_serial_action(self):
        fw = self.base / "demo.fwpkg"
        fw.write_bytes(b"demo")
        with patch.object(flash, "PACKAGE", fw), patch.object(flash.subprocess, "run") as run:
            flash.serial_action("COM5")
            run.assert_called_once_with([self.new, "connect", "-c", "ws53", "-p", "COM5",
                                         "--board", "hispark_badge"], cwd=self.root, check=True)
            flash.serial_action("COM6", True)
            self.assertEqual(run.call_args_list[-2].args[0], [self.new, "parse", "-f", fw])
            self.assertEqual(run.call_args.args[0], [self.new, "write", "-c", "ws53", "-p", "COM6",
                                                     "--board", "hispark_badge", "-f", fw])
