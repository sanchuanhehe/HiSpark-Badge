"""从锁定提交取出 SDK 私有副本，再用官方 fbb 构建本工程。"""
import os
import re
from pathlib import Path
import shutil
import subprocess
import tempfile
import sys
from hashlib import sha256
from struct import unpack_from

ROOT = Path(__file__).resolve().parents[1]
SDK_REVISION = "3602c850a69e67a7670db00e91223da47622e2df"
TARGET = "ws53_liteos_app"


def configure_badge(sdk):
    target = sdk / "build/config/target_config/ws53/menuconfig/acore" / (TARGET + ".config")
    text = target.read_text(encoding="utf-8")
    board = ROOT / "boards/hispark_badge"
    settings = [line for name in ("uart.config", "spi.config")
                for line in (board / name).read_text(encoding="utf-8").splitlines()]
    for line in settings:
        setting = re.fullmatch(r"(?:# )?(CONFIG_[A-Z0-9_]+)(?:=y|=0x[0-9a-fA-F]+|=[0-9]+| is not set)", line)
        if setting:
            name = setting.group(1)
            pattern = rf"^(?:# )?{name}(?:=.*| is not set)$"
            if re.search(pattern, text, re.M):
                text = re.sub(pattern, line, text, flags=re.M)
            else:
                text += "\n" + line + "\n"
    if target.read_text(encoding="utf-8") != text:
        target.write_text(text, encoding="utf-8")


def main():
    original = os.environ.get("FBB_SDK_DIR")
    if not original:
        raise SystemExit("请将 FBB_SDK_DIR 设为 fbb_ws53 检出目录下的 src。")
    original = Path(original).resolve()
    if not (original / "build.py").is_file():
        raise SystemExit(f"找不到 {original / 'build.py'}")
    cache = ROOT / "build" / "sdk"
    cache.mkdir(parents=True, exist_ok=True)
    sdk = cache / SDK_REVISION[:12]
    if not sdk.exists():
        with tempfile.TemporaryDirectory(dir=cache) as folder:
            tmp = Path(folder)
            archive = tmp / "sdk.tar"
            stage = tmp / "src"
            stage.mkdir()
            subprocess.run(["git", "-C", str(original.parent), "archive", "--format=tar",
                            "-o", str(archive), SDK_REVISION + ":src"], check=True)
            subprocess.run(["tar", "-xf", str(archive), "-C", str(stage)], check=True)
            if not (stage / "build/cmake/project.cmake").is_file():
                raise SystemExit("SDK 不含离树入口")
            stage.rename(sdk)
    configure_badge(sdk)
    if sys.platform == "darwin":
        hcc = Path(os.environ.get("WS53_HCC_ROOT", "")) / "bin/riscv32-linux-musl-gcc"
        if not hcc.is_file():
            raise SystemExit("请设置 WS53_HCC_ROOT，指向本机 HCC 的 cc_riscv32_musl。")
        # 此专用副本只用于课堂测试。私钥保存在被忽略的 build 目录。
        key = sdk / "build/config/target_config/ws53/sign_config/ec_bp256_oem_root_private_key.pem"
        if not key.exists():
            with tempfile.NamedTemporaryFile(dir=key.parent, delete=False) as stream:
                name = Path(stream.name)
            try:
                subprocess.run([os.environ.get("WS53_OPENSSL", "openssl"), "genpkey", "-algorithm", "EC",
                                "-pkeyopt", "ec_paramgen_curve:brainpoolP256r1", "-out", str(name)], check=True)
                name.replace(key)
            finally:
                name.unlink(missing_ok=True)
    fbb = shutil.which("fbb")
    if not fbb:
        raise SystemExit("请先安装官方 FBB CLI，课程验证版本为 1.3.0。")
    subprocess.run([fbb, "build", TARGET, "-j8"], cwd=ROOT, check=True,
                   env=dict(os.environ, FBB_SDK_DIR=str(sdk)))
    package = ROOT / "output/ws53/fwpkg/pack_all_core" / TARGET / (TARGET + "_all_in_one.fwpkg")
    if not package.is_file() or not package.stat().st_size:
        raise SystemExit("构建结束，但找不到课程目标的固件包。")
    signed = (ROOT / "output/ws53/acore" / TARGET / (TARGET + "_sign.bin")).read_bytes()
    blob = package.read_bytes()
    magic, _, count, size = unpack_from("<IHHI", blob)
    if magic != 0xEFBEADDF or size != len(blob) or 12 + count * 52 > size:
        raise SystemExit("固件包头校验失败")
    images = {}
    for index in range(count):
        label, offset, length, _, _, _ = unpack_from("<32sIIIII", blob, 12 + index * 52)
        if offset + length > size:
            raise SystemExit("分区超出固件包边界")
        images[label.rstrip(b"\0").decode("ascii")] = blob[offset:offset+length]
    if signed not in images.values() or len(signed) <= 768 or signed[0x128:0x148] != sha256(signed[768:]).digest():
        raise SystemExit("固件包中的应用与本次目标镜像不一致")
    print(package.relative_to(ROOT))


if __name__ == "__main__":
    main()
