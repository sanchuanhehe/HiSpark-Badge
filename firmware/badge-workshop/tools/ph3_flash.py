"""PH3 烧录工具安装与切换。默认只修改工程的 .tools 目录。"""
import hashlib
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile
from urllib.request import urlopen
from http.client import HTTPException
from zipfile import ZipFile

from firmware import ROOT, TARGET

VERSION = "26.12.24-ph3.1"
# 分别固定发布包和解压后程序的 SHA-256，避免信任下载站返回的同源校验表。
ARTIFACTS = {
    "Windows-x64": ("89f3faf9241e43f98be40bf9da7f812e22258e781d8cd071b385add617c97cef",
                    "9eefb51d93acb107d0f480779ae747e233dd3279930df502be596174217a6530"),
    "macOS-universal": ("ac819fa6232b7cfad12f7b28a935ca8d61c1e1cf48062ebf0b55c3dcf92c6108",
                        "a3fca29bd09e0ac15577a8eeae056e1cdb7fa88df5493b61b4bef3e06f8310d9"),
    "Linux-x64": ("4d5f4f42035882092460c6138164aa3296e6b225ab1b787608458174b1b4e54e",
                  "4c8715d335d8d3ef04ad5b4eb178c006a5c491f62ff88a645d65bdfc95d95856"),
    "Linux-arm64": ("565d2acdbc8621ba7b4272d6d011cbfd8ce7392efae629410ad26e588ce333c8",
                    "60554f7bc9492b3bdb99908394f5b7c51397297bda9d32a1c57ac5401d0a6a1f"),
}
PACKAGE = ROOT / "output/ws53/fwpkg/pack_all_core" / TARGET / (TARGET + "_all_in_one.fwpkg")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def platform_name(system, machine):
    arch = machine.lower()
    if arch in ("amd64", "x86_64", "x64"):
        arch = "x64"
    if arch == "aarch64":
        arch = "arm64"
    if system == "darwin" and arch in ("arm64", "x64"):
        return "macOS-universal"
    name = {"win32": "Windows", "linux": "Linux"}.get(system, system) + "-" + arch
    if name not in ARTIFACTS:
        raise SystemExit(f"没有适用于 {system}/{machine} 的 PH3 烧录工具。")
    return name


def download(system, path):
    """优先使用已校验的课堂包，在线下载按 GitCode、GitHub 顺序尝试。"""
    name = f"hs-flash-PH3-PR42-{system}.zip"
    expected = ARTIFACTS[system][0]
    local = ROOT.parent / "ph3-assets" / name
    if local.is_file() and digest(local) == expected:
        return local
    for host in ("gitcode.com", "github.com"):
        url = f"https://{host}/sanchuanhehe/HiSpark-Badge/releases/download/hsflash-{VERSION}/{name}"
        print(f"正在从 {host} 下载 {name}", flush=True)
        try:
            with urlopen(url, timeout=30) as response, path.open("wb") as stream:
                # 最大包不足 2 MiB。拒绝意外的大文件和下载站错误页。
                stream.write(response.read(4 * 1024 * 1024))
            if digest(path) == expected:
                return path
            print(f"{host} 返回的文件 SHA-256 不符。", file=sys.stderr)
        except (OSError, HTTPException) as exc:
            print(f"{host} 下载失败，{exc}", file=sys.stderr)
    raise SystemExit(f"未取得有效的烧录工具。可手动下载 {name} 放到 {local.parent} 后重试。")


def complete(tool):
    return all(p.is_file() for p in (tool, tool.parent / "config/burn.config",
                                     tool.parent / "ChipProperties/ws53.txt"))


def verify(tool, system):
    if not complete(tool) or digest(tool) != ARTIFACTS[system][1]:
        raise SystemExit(f"PH3 工具不完整或程序校验失败，请检查 {tool.parent}")
    for arg, expected in (("--version", VERSION), ("--help", "--board hispark_badge")):
        if expected not in subprocess.check_output([tool, arg], cwd=tool.parent, text=True, errors="replace"):
            raise SystemExit(f"{tool} 未通过 {arg} 检查。")


def ensure_tool(check=False):
    system = platform_name(sys.platform, platform.machine())
    binary = "hsflash.exe" if system == "Windows-x64" else "hsflash"
    base = ROOT / ".tools" / "hs-flash" / VERSION
    tool = base / system / binary
    bundled = ROOT.parent / "hs-flash-PH3" / system / binary
    if not tool.parent.exists() and complete(bundled) and digest(bundled) == ARTIFACTS[system][1]:
        tool = bundled
    if not tool.parent.exists():
        if check:
            raise SystemExit("尚未安装 PH3 烧录工具，请先运行安装入口或 --install-flasher。")
        base.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=base) as tmp:
            archive = download(system, Path(tmp) / "release.zip")
            with ZipFile(archive) as package:
                package.extractall(tmp)
            stage = Path(tmp) / "hs-flash-PH3" / system
            (stage / binary).chmod(0o755)
            verify(stage / binary, system)
            stage.rename(tool.parent)
    verify(tool, system)
    print(f"PH3 hsflash {VERSION}  {tool}", flush=True)
    return tool


def copy_atomic(source, dest):
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        candidate = Path(tmp) / dest.name
        shutil.copy2(source, candidate)
        if digest(candidate) != digest(source):
            raise SystemExit("文件复制校验失败，原程序已保留。")
        candidate.replace(dest)


def switch_fbb(restore=False):
    """仅按显式请求切换 FBB 唯一已安装的程序。保留原配置和芯片描述。"""
    home = Path(os.environ.get("FBB_INSTALL_DIR", "~/.hs-fbb")).expanduser().resolve()
    root = home / "tools/hs-flash"
    name = "hsflash.exe" if sys.platform == "win32" else "hsflash"
    if not restore and not root.exists() and shutil.which("fbb"):
        # 仅装过 fbb setup --skip-tools 的用户还没有可备份的原版。
        env = os.environ.copy()
        env.pop("FBB_SDK_DIR", None)
        print("正在通过 FBB 补装官方通用工具，以便备份和切换。", flush=True)
        subprocess.run(["fbb", "setup", "--skip-python"], cwd=Path.home(), env=env, check=True)
    matches = [p for p in root.rglob(name) if p.is_file()]
    if len(matches) != 1:
        raise SystemExit(f"{root} 中有 {len(matches)} 个候选程序，无法唯一选择。请使用工程内的烧录入口。")
    dest = matches[0]
    if dest.is_symlink() or not dest.resolve().is_relative_to(home):
        raise SystemExit(f"拒绝改写链接目标 {dest}")
    system = platform_name(sys.platform, platform.machine())
    backup = dest.with_name(name + ".pre-ph3")
    if backup.is_symlink():
        raise SystemExit("备份路径为符号链接，已停止。")
    installed = digest(dest) == ARTIFACTS[system][1]
    if restore:
        if not installed or not backup.is_file():
            raise SystemExit("未找到备份或 FBB 已更新，未覆盖现有程序。")
        copy_atomic(backup, dest)
        backup.unlink()
        print(f"已还原 {dest}")
        return
    if installed:
        verify(dest, system)
        print(f"已经是 PH3 版，保留原备份。{dest}")
        return
    if backup.exists() or not complete(dest):
        raise SystemExit("已有备份或 FBB 目录缺少配置文件，未改动原工具。")
    tool = ensure_tool()
    copy_atomic(dest, backup)
    try:
        copy_atomic(tool, dest)
        verify(dest, system)
    except (OSError, subprocess.SubprocessError, SystemExit):
        if digest(dest) == ARTIFACTS[system][1]:
            copy_atomic(backup, dest)
        if digest(dest) == digest(backup):
            backup.unlink()
        raise
    print(f"已切换 {dest}，备份 {backup}。PH3 自动复位请用本入口的 --flash 参数。")


def serial_action(port, write=False):
    """只对用户明确给出的单一端口握手或写入，不自动探测目标。"""
    if not port.strip() or port.startswith("-"):
        raise SystemExit("请指定实际串口。")
    tool = ensure_tool(check=True)
    cmd = [tool, "write" if write else "connect", "-c", "ws53", "-p", port, "--board", "hispark_badge"]
    if write:
        if not PACKAGE.is_file():
            raise SystemExit("未找到工作坊固件，请先运行一键构建。")
        subprocess.run([tool, "parse", "-f", PACKAGE], cwd=ROOT, check=True)
        cmd.extend(["-f", PACKAGE])
    subprocess.run(cmd, cwd=ROOT, check=True)
