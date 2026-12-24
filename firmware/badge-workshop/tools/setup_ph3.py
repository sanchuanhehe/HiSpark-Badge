"""PH3 课堂环境准备与构建。只在当前进程里选择 SDK 和工具链，默认不连接串口。"""
import argparse
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile

from firmware import ROOT, SDK_REVISION, check_compiler
from ph3_flash import PACKAGE, digest, ensure_tool, serial_action, switch_fbb

WIN = sys.platform == "win32"
MAC = sys.platform == "darwin"
EXE = ".exe" if WIN else ""
# 课堂压缩包里 SDK 与工程并列。Git 工作区内的下载只进入已忽略的目录。
WORK = ROOT / ".tools" if (ROOT.parent.parent / ".git").exists() else ROOT.parent
HCC_NAME = "ws63-hcc-7.3.0-macos-arm64"
HCC_SHA256 = "13bc7be12af316a5a92a76f39d17a416bf7ef190df7b4156823b2b4a79db52f8"
BRANCH = "codex/ws53-macos-toolchain"
FBB_WHEEL_SHA256 = "7636b647d63521c2aae4bdd9fc2414224aa7c55aabfbceaa3337ce11c49a92eb"


def run(*cmd, capture=False, **env):
    proc = subprocess.run(cmd, cwd=ROOT, check=True, env={**os.environ, **env},
                          stdout=subprocess.PIPE if capture else None, text=True, errors="replace")
    return proc.stdout.strip() if capture else None


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def prepare_host(check):
    print("[1/5] 检查 FBB 和本机工具", flush=True)
    if not shutil.which("fbb"):
        wheel = ROOT.parent / "ph3-assets/hs_fbb_cli-1.3.0-py3-none-any.whl"
        require(not check and wheel.is_file(), "缺少 FBB，请按指南第 2 节安装。")
        require(digest(wheel) == FBB_WHEEL_SHA256, "课堂包的 FBB 校验失败，已停止安装。")
        print("官方在线安装未完成，改用课堂包中已校验的 FBB 1.3.0。", flush=True)
        run("uv", "tool", "install", "--python", sys.executable, wheel)
        require(shutil.which("fbb"), "请运行 uv tool update-shell 并重启终端。")
    version = run("fbb", "--version", capture=True)
    match = re.search(r"(\d+)\.(\d+)\.(\d+)", version)
    require(match and tuple(map(int, match.groups())) >= (1, 3, 0),
            f"当前是 {version}。请先按指南第 2 节更新 FBB。")
    print(version, flush=True)
    home = Path(os.getenv("FBB_INSTALL_DIR", Path.home() / ".hs-fbb")).expanduser().resolve()
    python = home / "venv" / ("Scripts/python.exe" if WIN else "bin/python")
    probe = "import PIL, kconfiglib, pycparser; print('Pillow', PIL.__version__)"

    def ready():
        paths = str(python.parent) + os.pathsep + os.environ["PATH"]
        return (python.is_file() and shutil.which("cmake", path=paths)
                and (not WIN or shutil.which("ninja", path=paths))
                and subprocess.run([python, "-c", probe], stderr=subprocess.DEVNULL).returncode == 0)

    if not ready():
        require(not check, "FBB 构建环境不完整，请执行 fbb setup。")
        run("fbb", "setup", "--skip-tools")
        require(ready(), "请核对 FBB 构建环境中的 CMake、Pillow、kconfiglib 和 pycparser，Windows 还需要 Ninja。")
    # 用固件的字体选择规则提前暴露缺字库、路径错误或名片内容无效。
    run(python, "-c", "from tools.card_image import card_image; card_image()")
    require(shutil.which("git") and shutil.which("tar"), "请先按指南第 1 节安装 Git 和 tar。")
    try:
        run("git", "lfs", "version")
    except subprocess.CalledProcessError:
        raise SystemExit("请先安装 Git LFS，确认 git lfs version 可用。") from None
    candidates = []
    if MAC:
        require(platform.machine() == "arm64", "本课程的 Mac 交叉编译器需要 Apple Silicon 原生终端。")
        brew = Path("/opt/homebrew/opt")
        make_dir = brew / "make/libexec/gnubin"
        require((make_dir / "make").is_file(), "请先执行 brew install make openssl@3。")
        os.environ["PATH"] = str(make_dir) + os.pathsep + os.environ["PATH"]
        candidates.append(brew / "openssl@3/bin/openssl")
    elif WIN:
        candidates.append(Path(shutil.which("git")).resolve().parents[1] / "usr/bin/openssl.exe")
        candidates.append(Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Git/usr/bin/openssl.exe")
    else:
        require(sys.platform == "linux" and platform.machine() == "x86_64" and shutil.which("make"),
                "Linux 固件构建需要 x86-64 和 make，请查看指南第 1 节。")
    if shutil.which("openssl"):
        candidates.append(Path(shutil.which("openssl")))
    if os.getenv("WS53_OPENSSL"):
        candidates = [Path(os.environ["WS53_OPENSSL"])]
    openssl = next((p for p in candidates if p.is_file()), None)
    require(openssl and run(openssl, "version", capture=True).startswith("OpenSSL 3."),
            "需要 OpenSSL 3，请用 WS53_OPENSSL 指定可执行文件路径。")
    os.environ["WS53_OPENSSL"] = str(openssl.resolve())


def mac_hcc(work, check):
    """校验讲师提供的原始压缩包，只在空位置解包。"""
    target = work / HCC_NAME
    if os.getenv("WS53_HCC_ROOT"):
        return Path(os.environ["WS53_HCC_ROOT"]).expanduser().resolve()
    if not target.exists() and not check:
        archive = work / (HCC_NAME + ".tar.gz")
        if not archive.is_file():
            archive = ROOT.parent / archive.name
        require(archive.is_file(), f"请将 {archive.name} 放在 {work} 再重试，或设置 WS53_HCC_ROOT。")
        require(digest(archive) == HCC_SHA256, "Mac HCC 安装包校验失败，未解压。")
        work.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=work) as temp:
            with tarfile.open(archive, "r:gz") as tar:
                tar.extractall(temp, filter="data")
            (Path(temp) / HCC_NAME).rename(target)
    return target / "cc_riscv32_musl"


def validate_sdk(repo):
    require((repo / ".git").exists() and (repo / "src/build.py").is_file(),
            f"{repo} 不是完整的课程 SDK。请另选空目录，现有文件已保留。")
    head = run("git", "-C", repo, "rev-parse", "HEAD", capture=True)
    require(head == SDK_REVISION, f"SDK 版本不符：{head}。需要 {SDK_REVISION}，未切换或覆盖 {repo}。")
    # 直接核对 LFS 工作树文件，不对已有仓库执行会改写对象的修复操作。
    records = run("git", "-C", repo, "lfs", "ls-files", "--long", capture=True).splitlines()
    require(records, "课程 SDK 未检测到 LFS 文件，请检查 Git LFS。")
    for row in records:
        sha, mark, name = row.split(" ", 2)
        path = repo / name
        require(mark == "*" and path.is_file() and digest(path) == sha,
                f"SDK 文件不完整：{name}，请核对 SDK 后执行 git lfs pull。")
    check_compiler(repo / "src")


def prepare_sdk(check):
    print("[2/5] 核对课程 SDK、LFS 和交叉编译器", flush=True)
    repo = WORK / "fbb_ws53"
    if os.getenv("FBB_SDK_DIR"):
        src = Path(os.environ["FBB_SDK_DIR"]).expanduser().resolve()
        require(src.name == "src" and src.is_dir(), "FBB_SDK_DIR 应指向已有课程 SDK 的 src。")
        repo = src.parent
    if MAC:
        hcc = mac_hcc(WORK, check)
        os.environ["WS53_HCC_ROOT"] = str(hcc)
    if not repo.exists() and not check:
        # 临时目录验收后再就位。中断下载不会留下看似完整的 SDK。
        WORK.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=WORK) as temp:
            stage = Path(temp) / "sdk"
            run("fbb", "sdk", "install", "ws53@" + BRANCH, "--dir", stage, "--no-provision",
                FBB_SDK_GIT_BASE="https://github.com/sanchuanhehe", GIT_LFS_SKIP_SMUDGE="1")
            run("git", "-C", stage, "lfs", "install", "--local", "--skip-repo")
            run("git", "-C", stage, "lfs", "pull")
            validate_sdk(stage)
            stage.rename(repo)
    else:
        validate_sdk(repo)
    os.environ["FBB_SDK_DIR"] = str(repo / "src")
    if not MAC:
        hcc = repo / "src/tools/bin/compiler/riscv/cc_riscv32_musl_b010" / (
            "cc_riscv32_musl_win" if WIN else "cc_riscv32_musl")
    gcc = hcc / "bin" / ("riscv32-linux-musl-gcc" + EXE)
    require(gcc.is_file() and run(gcc, "-dumpmachine", capture=True) == "riscv32-linux-musl",
            f"未找到有效的 WS53 编译器：{gcc}")
    print(f"SDK {SDK_REVISION[:12]} / riscv32-linux-musl", flush=True)


def main():
    parser = argparse.ArgumentParser(allow_abbrev=False, description="PH3 课堂一键安装、构建与烧录。默认只构建。")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true", help="离线检查已有环境，不编译")
    mode.add_argument("--install-flasher", action="store_true", help="只安装工程内的 PH3 烧录工具")
    mode.add_argument("--replace-fbb", action="store_true", help="备份并替换共享 FBB 内唯一的 hsflash")
    mode.add_argument("--restore-fbb", action="store_true", help="还原上次备份的 FBB 烧录工具")
    mode.add_argument("--connect", metavar="PORT", help="仅复位并检测指定串口的 BootROM 握手")
    mode.add_argument("--flash", metavar="PORT", help="将已构建的工作坊整包写入指定串口的胸牌")
    args = parser.parse_args()
    if args.install_flasher:
        ensure_tool()
        return
    if args.replace_fbb or args.restore_fbb:
        return switch_fbb(restore=args.restore_fbb)
    if args.connect is not None or args.flash is not None:
        return serial_action(args.flash if args.flash is not None else args.connect, args.flash is not None)
    prepare_host(args.check)
    prepare_sdk(args.check)
    print("[3/5] 检查 PH3 烧录工具", flush=True)
    tool = ensure_tool(args.check)
    if args.check:
        print("环境检查通过，未编译或烧录。")
        return
    print("[4/5] 生成名片预览", flush=True)
    run("uv", "run", "--python", "3.12", "workshop.py", "card")
    print("[5/5] 构建并校验固件", flush=True)
    run(sys.executable, "tools/firmware.py")
    run(tool, "parse", "-f", PACKAGE)
    print(f"完成。名片 build/card.png，固件 {PACKAGE.relative_to(ROOT)}。未连接或烧录开发板。")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.CalledProcessError, tarfile.TarError) as exc:
        raise SystemExit(f"PH3 环境准备失败，请检查上方输出并重试。{exc}") from None
