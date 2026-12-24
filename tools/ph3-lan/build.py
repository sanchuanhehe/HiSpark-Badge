"""将核对过的本地课堂资源和当前离树源码打包，不上传第三方二进制。"""

import hashlib
import html
import os
import subprocess
import zipfile
from pathlib import Path

from server import cmd_launcher

os.chdir(Path(__file__).resolve().parent)
p = Path("public")
p.mkdir(exist_ok=True)


def sha(f):
    with f.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


packages = {
    "Git-2.56.1.2-64-bit.exe": (
        "Git for Windows · 安装版",
        "官方安装程序，含 Git LFS。已安装且 LFS 可用时直接复用",
    ),
    "CH343SER-CH9102.zip": (
        "CH9102 串口驱动",
        "缺少串口时解压，在设备管理器选择 Driver 文件夹并包含子文件夹",
    ),
    "badge-workshop.zip": ("胸牌纯源码工程", "含 LVGL 9.3 与 FBB CLI 环境准备功能，不含构建缓存"),
    "ninja-win.zip": ("Ninja 1.13.2 · Windows x64", "上游发行版，安装时执行非交互构建测试"),
    "ninja-LICENSE.txt": ("Ninja 许可", "Apache License 2.0"),
    "ws53-gcc-runtime-x86.zip": (
        "WS53 交叉编译器运行库 · x86",
        "补齐 32 位 GCC 依赖，已包含在安装脚本中",
    ),
    "ws53-sdk.tar.gz": (
        "WS53 SDK 与交叉编译器",
        "提交 3602c850，含 Git LFS 对象，由脚本还原",
    ),
    "hs-flash-PH3-PR42-Windows-x64.zip": (
        "PH3 烧录工具",
        "hsflash 26.12.24-ph3.1，含配置文件",
    ),
    "fbb-1.3.0-win64.zip": (
        "FBB 1.3.0 与离线依赖",
        "21 个 wheel，含 CMake、Ninja、Pillow 和串口库",
    ),
    "python-3.12.16-win64.tar.gz": ("Python 3.12.16", "Windows x64 独立运行环境"),
    "uv-0.11.17-windows-x86_64.zip": ("uv 0.11.17", "Python 环境管理工具"),
    "openssl-3.5.10-win-x64.zip": (
        "OpenSSL 3.5.10 · Windows x64",
        "工程专用运行文件，来自 conda-forge，含许可",
    ),
}
for line in Path("inputs.sha256").read_text().splitlines():
    expected, name = line.split("  ", 1)
    f = p / name
    if not f.is_file() or f.is_symlink() or sha(f) != expected:
        raise SystemExit(f"缺少资源或校验失败: {f}")

# 仅导出提交过的离树工程，不读取工作区的 SDK、签名私钥或本地输出。
mtime = subprocess.check_output(
    [
        "git",
        "-C",
        "../..",
        "log",
        "-1",
        "--format=%cI",
        "HEAD",
        "--",
        "firmware/badge-workshop",
    ],
    text=True,
).strip()
subprocess.run(
    [
        "git",
        "-C",
        "../..",
        "archive",
        "--format=zip",
        "--mtime=" + mtime,
        "--prefix=badge-workshop/",
        "-o",
        str((p / "badge-workshop.zip").resolve()),
        "HEAD:firmware/badge-workshop",
    ],
    check=True,
)


def validate_sources(workshop):
    """阻止误提交的构建目录、开发密钥和本机中间文件进入学员包。"""
    blocked = {
        "build", "output", ".fbb", ".cache", "interim_binary", "logs",
        "__pycache__", ".tools", ".venv", ".git", "cmakefiles",
        "cmakecache.txt", "build.ninja", ".ninja_log", ".ninja_deps",
        "compile_commands.json", "cmake_install.cmake", ".ds_store",
    }
    for name in workshop.namelist():
        parts = name.lower().replace("\\", "/").rstrip("/").split("/")
        if (
            parts[0] != "badge-workshop"
            or {"..", ""}.intersection(parts)
            or blocked.intersection(parts)
            or parts[-1].endswith((".pyc", ".pyo", ".o", ".obj", ".elf", ".fwpkg", ".pem"))
        ):
            raise SystemExit(f"工程包包含非源码文件或非法路径: {name}")
    for name in ("main/card.json", "fbb-project.toml", "tools/setup_ph3.py"):
        workshop.getinfo("badge-workshop/" + name)


with zipfile.ZipFile(p / "badge-workshop.zip") as workshop:
    validate_sources(workshop)
    workshop.getinfo("badge-workshop/.gitignore")
tree = subprocess.check_output(
    ["git", "-C", "../..", "rev-parse", "HEAD:firmware/badge-workshop"], text=True
).strip()
source = subprocess.check_output(
    ["git", "-C", "../..", "log", "-1", "--format=%h", "HEAD", "--", "firmware/badge-workshop"], text=True
).strip()
hashes = {key: sha(p / key) for key in packages}
main = [k for k in packages if k != "CH343SER-CH9102.zip"]
block = "\n".join(f"    '{name}' = '{hashes[name]}'" for name in main)
script = (
    Path("installer.in")
    .read_text()
    .replace("__TREE__", tree)
    .replace("__SOURCE__", source)
    .replace("__NINJA_CHECK__", Path("check_ninja.py").read_text().rstrip())
    .replace("__ENV_CMD__", Path("ph3-env.cmd").read_text().rstrip())
    .replace("__FBB_CMD__", Path("fbb.cmd").read_text().rstrip())
    .replace("__CMD__", Path("ph3.cmd").read_text().rstrip())
    .replace("__HASHES__", block)
    .replace("__VERSION__", hashlib.sha256(block.encode()).hexdigest()[:16])
)
(p / "install.ps1").write_bytes(script.encode("ascii"))
digest = sha(p / "install.ps1")
cmd = cmd_launcher(
    "$ErrorActionPreference='Stop'; $ph3Local=(Get-Location).Path; "
    f"if ((Get-FileHash -Algorithm SHA256 .\\install.ps1).Hash -ne '{digest}') {{throw 'Wrong script digest'}}; "
    "& ([ScriptBlock]::Create((Get-Content .\\install.ps1 -Raw))) @selected"
)
zipname = "PH3-Windows-x64.zip"
guide = """HiSpark PH3  |  Windows 10/11 x64
先将完整压缩包解压到短路径，双击 Install.cmd。无需联网，不需要预装 Git。
默认安装在 D:\\PH3。如需安装到 C:\\PH3，打开 PowerShell，在解压目录执行
.\\Install.cmd -Drive C
显式盘符优先于 PH3_HOME。请选择可写的 NTFS 分区，预留至少 5 GB 空间。
重装前请停止编译并退出工程目录。重装会用全新源码替换 badge-workshop，原工程连同名片、Git 历史和构建目录移至同级 old-xxxxxxxx。\n安装时自动创建本地 Git 仓库并在 main 分支提交原始源码，不设置远端，也不修改全局 Git 身份。
安装成功后，在新开的 PowerShell 中执行以下命令。已打开的 VS Code 请完全退出后重开。自定义安装目录时替换第一行路径。
Set-Location "D:\\PH3\\badge-workshop"
git status
git log -1 --oneline
fbb --version
fbb build
fbb run python tools/firmware.py --verify-only
烧录使用 fbb run python tools/setup_ph3.py --flash COM5，替换实际端口。
也可以在安装目录打开 PowerShell。修改 badge-workshop\\main\\card.json 后执行
.\\ph3.cmd --card      预览 badge-workshop\\build\\card.png
.\\ph3.cmd --check     检查环境
.\\ph3.cmd             编译固件
.\\ph3.cmd --shell     打开带 Git 和 FBB 的终端
.\\ph3.cmd --flash COM5  烧录，先替换实际端口号并关闭串口工具
如没有中文字体，请指定 BADGE_FONT_PATH 为本机中文字体文件。
复用已安装且含 LFS 的 Git for Windows，缺失时调用官方安装程序。OpenSSL 3.5.10 和 32 位 GCC 运行库由工程独立提供。若旧版报错 3221225781，请在同一安装目录重跑新版安装脚本。
若设备管理器已出现串口，可跳过驱动。缺驱动时解压 CH343SER-CH9102.zip，
在设备管理器对该设备更新驱动，选择解压后的 CH343SER\\Driver 并包含子文件夹。
脚本将安装目录的 ph3-cli 加入当前用户 PATH，只在本工程中自动配置胸牌 SDK。若其他 FBB 优先，双击 fbb-shell.cmd。Git 安装程序也可能更新 PATH。脚本不会自动烧录。
"""
with zipfile.ZipFile(p / zipname, "w", compression=zipfile.ZIP_STORED) as z:
    for key in [*packages, "install.ps1"]:
        z.write(p / key, key)
    z.writestr("Install.cmd", cmd)
    z.writestr("README.txt", guide.replace("\n", "\r\n").encode("utf-8-sig"))
    z.writestr(
        "SHA256SUMS.txt",
        "".join(f"{v}  {k}\n" for k, v in hashes.items()) + f"{digest}  install.ps1\n",
    )
hashes.update({"install.ps1": digest, zipname: sha(p / zipname)})
packages = {
    "deepseek-harness-0.3.0-rc.5-win-x64.exe": (
        "DeepSeek Harness · DSH 0.3.0-rc.5",
        "Windows x64 桌面安装包，单独下载后运行",
    ),
    **packages,
}
hashes["deepseek-harness-0.3.0-rc.5-win-x64.exe"] = sha(
    p / "deepseek-harness-0.3.0-rc.5-win-x64.exe"
)
(p / "SHA256SUMS.txt").write_text("".join(f"{v}  {k}\n" for k, v in hashes.items()))


def size(k):
    return (p / k).stat().st_size / 1048576


links = "".join(
    f'<a class="line" href="{k}" download><div><b>{v[0]}</b><small>{v[1]}</small></div><span>{size(k):.1f} MiB　↓</span></a>'
    for k, v in packages.items()
)
online = (
    """$ph3='__URL__'; $s=irm "$ph3/install.ps1"; if ([BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([Text.Encoding]::UTF8.GetBytes($s))).Replace('-','') -ne '"""
    + digest
    + """') { throw 'Check downloaded file' }; iex $s"""
)
page = (
    Path("page.in")
    .read_text()
    .replace("__SOURCE__", source)
    .replace("__HASH__", digest)
    .replace("__ZIP__", zipname)
    .replace("__SIZE__", str(round(size(zipname))))
    .replace("__TOTAL__", str(round(sum(map(size, main)))))
    .replace("__LINKS__", links)
    .replace("__INSTALL__", html.escape(online, quote=False))
)
(p / "index.html").write_text(page)
print(digest, hashes[zipname])
