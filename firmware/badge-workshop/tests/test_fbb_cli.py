"""离树工程环境准备与固件检查不能隐式触发编译或烧录。"""
import contextlib
import io
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import firmware


class NativeFbb(unittest.TestCase):
    def test_prepare_reuses_project_sdk_and_never_modifies_shared_config(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            original = root / "original"
            original.mkdir()
            (original / "build.py").touch()
            sdk = root / "build/sdk" / firmware.SDK_REVISION[:12]
            board = root / "boards/hispark_badge"
            board.mkdir(parents=True)
            (board / "uart.config").write_text("CONFIG_UART_DEBUG_PORT_L0=y\n")
            (board / "spi.config").write_text("CONFIG_DRIVER_SUPPORT_SPI=y\n")
            config = Path("build/config/target_config/ws53/menuconfig/acore/ws53_liteos_app.config")
            for base in (original, sdk):
                (base / config).parent.mkdir(parents=True)
                (base / config).write_text("# CONFIG_DRIVER_SUPPORT_SPI is not set\n")
            with (patch.object(firmware, "ROOT", root),
                  patch.object(sys, "platform", "linux"),
                  patch.dict(os.environ, FBB_SDK_DIR=str(original), WS53_OPENSSL=""),
                  patch.object(firmware, "check_compiler"),
                  patch.object(firmware.subprocess, "run") as run,
                  patch.object(sys, "argv", ["firmware.py", "--prepare-only"])):
                for _ in range(2):
                    with contextlib.redirect_stdout(io.StringIO()) as stdout:
                        firmware.main()
                    self.assertEqual(stdout.getvalue().strip(), str(sdk))
                run.assert_not_called()
            self.assertEqual((original / config).read_text(), "# CONFIG_DRIVER_SUPPORT_SPI is not set\n")
            active = (sdk / config).read_text()
            self.assertEqual(active.count("CONFIG_DRIVER_SUPPORT_SPI=y"), 1)
            self.assertEqual(active.count("CONFIG_UART_DEBUG_PORT_L0=y"), 1)

    def test_verify_only_does_not_prepare_or_build(self):
        with (patch.object(sys, "argv", ["firmware.py", "--verify-only"]),
              patch.object(firmware, "prepare_sdk") as prepare,
              patch.object(firmware, "verify_package") as verify,
              patch.object(firmware.subprocess, "run") as run):
            firmware.main()
            verify.assert_called_once_with()
            prepare.assert_not_called()
            run.assert_not_called()
