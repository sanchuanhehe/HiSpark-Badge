# HiSpark PH3 胸牌离树工程环境搭建

适用 Windows 11 x64、macOS Apple Silicon 和 Ubuntu 24.04 x86-64。课程工程为 `badge-workshop`，芯片 `ws53`，板型 `hispark_badge`，目标 `ws53_liteos_app`。

## 从空目录在线安装

先按第 1 节准备系统依赖。无需克隆仓库或下载课堂包。Windows 11 x64 请用 PowerShell。

```powershell
irm https://gitcode.com/sanchuanhehe/HiSpark-Badge/releases/download/ph3-setup-1.0.0/install.ps1 | iex
```

macOS Apple Silicon 和 Linux x86-64 在终端运行以下命令。

```sh
curl -fsSL https://gitcode.com/sanchuanhehe/HiSpark-Badge/releases/download/ph3-setup-1.0.0/install.sh | sh
```

GitCode 不可用时，将上面地址的 `https://gitcode.com/sanchuanhehe/HiSpark-Badge/releases/download/ph3-setup-1.0.0` 换成 `https://raw.githubusercontent.com/sanchuanhehe/HiSpark-Badge/main`。安装器从两站取回校验过的工作坊源码，Apple Silicon 还会按需下载原生 HCC。随后运行工程安装脚本。默认工作目录是用户主目录下的 `HiSpark-PH3/badge-workshop`。安装基础目录可通过 `PH3_HOME` 指定。

第一次安装需要联网。打开 `main/card.json` 修改昵称后，可在工作目录重新运行 `setup.cmd` 或 `bash setup.command`。重复执行在线命令会复用同版工程，不覆盖已修改的名片。遇到不同版本或同名未知目录时会停止，请改用空的 `PH3_HOME`。安装过程不会写入开发板。

设置 `PH3_MODE=flasher` 可以只装烧录工具，Intel Mac 和 Linux ARM64 默认使用该模式。需要切换共享 FBB 的用户可指定 `PH3_MODE=replace-fbb` 单独执行第 6 节的备份替换流程。正常构建会优先调用工程内的 PH3 工具。

## 已有课堂包或源码时安装

解压课堂包或打开仓库的 `firmware/badge-workshop` 目录。首次使用需联网。按第 1 节准备系统依赖后，在含有 `workshop.py` 的目录运行以下入口。

| 系统 | 先准备好 | 安装并编译 | 离线检查 |
| --- | --- | --- | --- |
| Windows 11 x64 | Git for Windows，保留 Git LFS，使用英文短路径 | 双击 `setup.cmd` | PowerShell 运行 `.\setup.cmd --check` |
| macOS Apple Silicon | Apple 命令行工具、Homebrew 依赖和 Mac 课堂包内的 HCC | 双击 `setup.command` 或运行 `bash setup.command` | `bash setup.command --check` |
| Ubuntu x86-64 | 第 1 节的系统依赖 | `bash setup.command` | `bash setup.command --check` |

脚本复用 FBB 1.3.0 及以上版本。缺少 uv、缺少 FBB 或版本过低时会运行海思官方安装器，获取最新正式版。若官方站下载失败且已装 uv，可使用课堂包内校验过的 FBB 1.3.0。首次安装 SDK 还需访问 GitHub 和 Git LFS。已有课程 SDK 可将 `FBB_SDK_DIR` 指向它的 `src` 目录。

Windows 和 Linux 使用 SDK 自带的 RISC-V 工具链。Mac 课堂包带有单独的 `ws63-hcc-7.3.0-macos-arm64.tar.gz`，保留在 `badge-workshop` 旁即可。使用其他源码包时，按第 4 节准备 HCC 或设置 `WS53_HCC_ROOT`。

入口会校验 SDK 和编译器，获取 PH3 烧录工具，生成 `build/card.png`，编译并解析固件整包。修改 `main/card.json` 后重新运行即可。**默认不打开串口，不写入开发板。** 只做名片预览请看第 3 节。只需烧录工具可运行 `--install-flasher`，跳过 FBB、SDK 和固件编译。缺少 uv 时，此模式先从 Astral 官方安装 uv。Intel Mac 和 Linux ARM64 可使用此模式。

## 分步安装与排障

| 你要完成的事 | 从哪里开始 | 成功标志 |
| --- | --- | --- |
| 改名片、看效果 | 有源码包和 uv 时直接看第 3 节 | 打开 `build/card.png`，无需本机 C 编译器 |
| 手动编译 WS53 固件 | 第 1～5 节，跳过可选练习 | 生成并校验 `all_in_one.fwpkg` |
| 模拟名片交换、运行完整自检 | 第 3 节的可选练习 | 浏览器显示名片，主机自检通过 |
| 已有教师提供的固件，只需烧录 | 直接看第 6 节 | 收到 AT 应答，屏幕出现名片 |

**离树的意思**是应用代码与 SDK 分开存放。用 VS Code 或 AI 编程工具打开包含 `workshop.py`、`CMakeLists.txt` 和 `fbb-project.toml` 的目录。应用保留在这里，SDK 在外面单独下载。无需把应用复制到 SDK 的 samples 目录。

## 1　准备电脑

只执行对应系统的一段。建议使用英文短路径。首次安装和第一次自检需要联网。Windows 用 PowerShell，Mac 用终端，Linux 用 Bash。

### Windows 11 x64

编译固件时，在 PowerShell 安装 [Git for Windows](https://gitforwindows.org/)，保留 [Git LFS](https://git-lfs.com/)。已有 Git 和 LFS 可以跳过安装。Windows 固件构建使用 FBB 的 Ninja 和课程 SDK 里的 RISC-V 交叉编译器，无需安装 MSYS2。

```powershell
winget install -e --id Git.Git
```

新开 PowerShell，执行下面的命令。重新开窗口时恢复前四行。最后一行应为 `True`，否则将字体路径换成本机的中文字体文件。

```powershell
$env:Path = "$HOME\.local\bin;$env:Path"
$env:PYTHONUTF8 = "1"
$env:BADGE_FONT_PATH = "C:\Windows\Fonts\msyh.ttc"
$work = "C:\ph3"
New-Item -ItemType Directory -Force $work | Out-Null
Set-Location $work
git --version
git lfs version
tar.exe --version
Test-Path $env:BADGE_FONT_PATH
```

### macOS

先安装 [Apple 命令行工具](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools/)。已能运行 `xcrun --find clang` 的电脑可以跳过第一行。确认安装完成后再继续。以下命令使用 [Homebrew](https://brew.sh/)。

```bash
xcode-select --install
```

```bash
brew install git git-lfs make openssl@3
export PATH="$HOME/.local/bin:$(brew --prefix make)/libexec/gnubin:$PATH"
work="$HOME/ph3"
mkdir -p "$work"
cd "$work"
xcrun --find clang
git lfs version
make --version
```

主机预览可用系统 Clang。编译固件还需要第 4 节的 Apple Silicon 版 HCC。Intel Mac 可以做主机练习，固件建议在 Linux x86-64 上构建。

### Ubuntu 24.04 x86-64

```bash
sudo apt-get update
sudo apt-get install -y build-essential git git-lfs curl ca-certificates tar fonts-noto-cjk libgmp10 libmpfr6 libmpc3 openssl libgl1 libglib2.0-0t64 libdigest-sha-perl
export PATH="$HOME/.local/bin:$PATH"
work="$HOME/ph3"
mkdir -p "$work"
cd "$work"
gcc --version
git lfs version
uname -m
```

固件编译需要 `x86_64`。SDK 自带的 Linux 工具面向这个架构。Windows 也可通过 [WSL 2](https://learn.microsoft.com/windows/wsl/install) 在 Ubuntu 内执行 Linux 步骤。推荐把工程放在 Linux 的 `~/ph3` 下，烧录时将固件复制到 Windows，使用 Windows 的 COM 口。

## 2　一键安装 FBB

**只做电脑预览**，装好 [uv](https://docs.astral.sh/uv/getting-started/installation/) 即可跳到第 3 节。`uv run` 会按需下载 Python 和预览依赖。

**要编译胸牌固件**，按系统执行下面一段命令。[海思官方安装脚本](https://docs.hisilicon.com/projects/fbb_ws53/master/get-started/cli/index.html)会安装 uv 和 Python，校验并安装最新正式版 FBB，再自动执行 `fbb setup`。已有可用的最新版和构建环境时，直接检查版本。

### Windows PowerShell

```powershell
irm https://dl.hispark.hisilicon.com/bootstrap.ps1 | iex
fbb --version
```

### macOS 和 Linux

```bash
curl -fsSL https://dl.hispark.hisilicon.com/bootstrap.sh | sh
export PATH="$HOME/.local/bin:$PATH"
fbb --version
```

### 安装检查

看到 `self-test passed` 和 `done` 后，检查 `fbb --version` 输出。课程使用 FBB 1.3.0 验证，默认构建环境已包含 CMake 和 Pillow。若能看到版本号但安装过程报错，请先看第 7 节。第 4 节再用 `fbb sdk install` 安装课程 SDK。

## 3　获取工程与预览名片

**已有课堂包或源码包**，解压到 `ph3` 目录。课堂包中请保留并列的 `badge-workshop`、`hs-flash-PH3` 和 `ph3-assets`。进入 `badge-workshop`，确认能看到 `workshop.py`。

**从 Git 获取**，在上述 `ph3` 目录中执行。已有源码时跳过克隆。只下载固件目录可以省去大部分硬件资料。

```sh
git clone "--filter=blob:none" --sparse https://github.com/sanchuanhehe/HiSpark-Badge.git
git -C HiSpark-Badge sparse-checkout set firmware/badge-workshop
cd HiSpark-Badge/firmware/badge-workshop
```

在 `badge-workshop` 里修改 [main/card.json](../main/card.json) 的 `name`、`tag`、`topic`。图标 `icon` 保留 7 行，每行 7 个 0 或 1。保存后运行下面的命令。

```sh
uv run --python 3.12 workshop.py card
```

打开 `build/card.png` 查看 200×200 黑白名片。这一步用的是固件名片位图生成器，不显示运行时的电量和状态。继续编译固件请直接到第 4 节，终端保持在 `badge-workshop`。

### 可选练习 · 交换模拟和完整自检

只有以下练习才需要能编译电脑本机程序的 C 编译器。Windows 可用独立的 MinGW-w64 GCC 或已配好运行库的 Clang，macOS 用系统 Clang，Linux 用 GCC。终端需能找到 `cc`、`gcc` 或 `clang`。不要用 WS53 的交叉编译器执行这些练习。

```sh
uv run --python 3.12 workshop.py check
uv run --python 3.12 workshop.py
```

- 自检会编译主机 C 程序并运行模拟测试。查看 `build/ui-preview.png` 可核对中文菜单和电量图标。LVGL 9.3.0 源码子集及校验值已随工程提供。
- 打开 <http://127.0.0.1:8765/>。使用 `Ctrl+C` 停止预览。端口冲突可加 `--port 8766`。
- 修改名片后重启预览。需要在实板生效时重新编译、烧录。
- `check-lesson` 专门验收「婉拒」按钮练习。起始版未做这道题时它会提示未完成。环境验收只运行 `check`。
- 主机预览不会连接胸牌，模拟交换成功也不能说明两块实板已完成星闪交换。

## 4　准备 SDK 和交叉编译器

用 `fbb sdk install` 安装课程 SDK。保持当前目录不变，按系统执行一段安装命令，然后做通用校验。首次安装请使用空目录 `$work/fbb_ws53`。已有课程 SDK 可直接校验，已有其他版本请换个目录，后文路径也要相应调整。

### Windows 安装 SDK

```powershell
git lfs install
$oldBase = $env:FBB_SDK_GIT_BASE
try {
    $env:FBB_SDK_GIT_BASE = "https://github.com/sanchuanhehe"
    fbb sdk install ws53@codex/ws53-macos-toolchain --dir "$work/fbb_ws53" --no-provision
    if ($LASTEXITCODE -ne 0) { throw "SDK install failed" }
} finally {
    $env:FBB_SDK_GIT_BASE = $oldBase
}
```

### macOS 和 Linux 安装 SDK

```bash
git lfs install
FBB_SDK_GIT_BASE=https://github.com/sanchuanhehe \
  fbb sdk install ws53@codex/ws53-macos-toolchain --dir "$work/fbb_ws53" --no-provision
```

### 三个平台通用校验

```sh
git -C "$work/fbb_ws53" lfs pull
git -C "$work/fbb_ws53" lfs fsck
git -C "$work/fbb_ws53" cat-file -t 3602c850a69e67a7670db00e91223da47622e2df
```

最后两条应分别显示 `Git LFS fsck OK` 和 `commit`。三个平台锁定[同一份课程 SDK](https://github.com/sanchuanhehe/fbb_ws53/commit/3602c850a69e67a7670db00e91223da47622e2df)。直接执行 `fbb sdk install ws53` 在本次测试中选中官方 `v1.10.106`，该检出目录缺少课程提交。上面的命令只对本次安装切换仓库，`--no-provision` 跳过自动安装工具链。Windows 和 Linux 用课程 SDK 自带的 HCC，Apple Silicon 需另备原生 HCC。

接下来按系统设置 `FBB_SDK_DIR`，指向 SDK 里的 `src`。确认 `-dumpmachine` 输出 `riscv32-linux-musl`。主机编译器变量 `CC` 保持原值。

### Windows PowerShell

```powershell
$env:FBB_SDK_DIR = "$work\fbb_ws53\src"
$env:WS53_OPENSSL = "$env:ProgramFiles\Git\usr\bin\openssl.exe"
& $env:WS53_OPENSSL version
$hcc = "$env:FBB_SDK_DIR\tools\bin\compiler\riscv\cc_riscv32_musl_b010\cc_riscv32_musl_win"
& "$hcc\bin\riscv32-linux-musl-gcc.exe" -dumpmachine
```

如果 Git 安装在其他路径，改为本机 OpenSSL 3 的 `openssl.exe` 完整路径。确认可执行后再编译。

### Linux x86-64

```bash
export FBB_SDK_DIR="$work/fbb_ws53/src"
export WS53_OPENSSL="$(command -v openssl)"
"$WS53_OPENSSL" version
hcc="$FBB_SDK_DIR/tools/bin/compiler/riscv/cc_riscv32_musl_b010/cc_riscv32_musl"
"$hcc/bin/riscv32-linux-musl-gcc" -dumpmachine
```

### macOS Apple Silicon

在线安装已自动准备 HCC。手动安装可从[课堂工具发布页](https://github.com/sanchuanhehe/HiSpark-Badge/releases/tag/ph3-setup-1.0.0)取得 `ws63-hcc-7.3.0-macos-arm64.tar.gz` 及同名 `.sha256`，放入 `$work`。

```bash
(cd "$work" && shasum -a 256 -c ws63-hcc-7.3.0-macos-arm64.tar.gz.sha256 &&
  tar -xzf ws63-hcc-7.3.0-macos-arm64.tar.gz)
export FBB_SDK_DIR="$work/fbb_ws53/src"
export WS53_HCC_ROOT="$work/ws63-hcc-7.3.0-macos-arm64/cc_riscv32_musl"
export WS53_OPENSSL="$(brew --prefix openssl@3)/bin/openssl"
"$WS53_HCC_ROOT/bin/riscv32-linux-musl-gcc" -dumpmachine
"$WS53_OPENSSL" version
```

包名带 WS63，本工程取其中的 `cc_riscv32_musl`，不要选 `_fp` 或把变量指向 `bin`。应看到 `riscv32-linux-musl` 和 OpenSSL 3。

## 5　编译并确认产物

### 直接使用 FBB CLI

安装新版 Windows 局域网套件后，打开安装目录中的 `fbb-shell.cmd`。默认路径下可以在 PowerShell 中执行以下命令。

```powershell
& "$HOME\PH3\fbb-shell.cmd"
```

新终端会进入 `badge-workshop`，加载工程自带的工具和独立 SDK。关闭此终端即可退出环境。手工搭建环境的用户先完成第 4 节，在能看到 `fbb-project.toml` 的目录执行一次以下准备命令。

Windows PowerShell

```powershell
$sdk = uv run --no-project --python 3.12 tools/firmware.py --prepare-only
if ($LASTEXITCODE -ne 0 -or !$sdk) { throw "PH3 SDK 准备失败" }
$env:FBB_SDK_DIR = $sdk
```

macOS 和 Linux

```bash
sdk=$(uv run --no-project --python 3.12 tools/firmware.py --prepare-only) && export FBB_SDK_DIR="$sdk"
```

准备过程将锁定的 SDK 展开到 `build/sdk/3602c850a69e`，应用胸牌 UART 和 SPI 配置，按第 4 节设置的 OpenSSL 准备开发签名。重新打开终端、修改板级配置或删除私有 SDK 后需重新准备。普通应用代码和名片修改直接重新构建即可。

```sh
fbb build
fbb run python tools/firmware.py --verify-only
```

`fbb-project.toml` 已声明芯片 `ws53` 和默认目标 `ws53_liteos_app`。可用 `fbb build -j 8` 指定并行度。烧录会覆盖板上固件，请关闭占用串口的程序，将 COM5 换成实际端口。FBB 1.3.0 的 `flash` 子命令没有 `--board` 选项，使用 `fbb run` 调用工程的 PH3 烧录入口，保留 `hispark_badge` 自动复位时序。

```sh
fbb run python tools/setup_ph3.py --flash COM5
fbb monitor --port COM5 --baud 115200
```

### 一键构建和校验

也可以在项目根目录运行以下命令，脚本会自动完成上述 SDK 准备、编译和固件校验。

```sh
fbb --version
uv run --no-project --python 3.12 tools/firmware.py
```

**验收标准**为命令成功退出，打印 `packet success!` 且最后列出下面的固件路径。脚本会进一步核对包头、分区边界和应用摘要。不要只凭旧文件存在判断本次编译成功。

```text
badge-workshop/
├── main/card.json                  名片源文件
├── boards/hispark_badge/           板型、串口和 SPI 配置
├── drivers/  radio/  ui/           硬件驱动、星闪和界面
├── build/sdk/3602c850a69e/         SDK 私有副本
├── build/ui-preview.png            主机自检的界面预览
└── output/ws53/
    ├── acore/ws53_liteos_app/compile_commands.json
    └── fwpkg/pack_all_core/ws53_liteos_app/ws53_liteos_app_all_in_one.fwpkg
```

- 始终让 `FBB_SDK_DIR` 指向已应用胸牌配置的私有副本后再直接执行 `fbb build`。一键构建会自行选择该副本。
- 只改名片时，保存 `main/card.json` 后重新执行上面的编译命令。重开终端后先恢复第 1 节的 PATH 和 `work`，再恢复第 4 节的环境变量。无需重装工具。
- 按第 4 节设置 `WS53_OPENSSL` 后，脚本只在工程私有 SDK 缺开发密钥时创建一份。首次构建应看到 `root_pubk.bin generate successfully!!!`。若出现 `generate fill root_pubk.bin`，说明 SDK 使用了占位数据，请先核对 OpenSSL 路径并重新构建，勿将此包用于实板验收。课堂包将源码和烧录工具分目录存放，排除 `build/`、`output/`、`.fbb/`、缓存和私钥。每台电脑独立生成的整包摘要可能不同。

## 6　烧录与验收

### 一键入口

FBB 1.3.0 的 `fbb flash` 不会传 `--board hispark_badge`。下表的握手和烧录入口会自动补齐此参数。先检查供电、退出串口助手，再将示例端口换成本机实际端口。新板参考[首板上电指南](https://github.com/sanchuanhehe/HiSpark-Badge/blob/main/docs/ph3-quick-start.md)核对 CH9102F 和 R112。Windows 缺驱动时安装[沁恒 CH343SER](https://www.wch.cn/downloads/CH343SER_EXE.html)。

| 操作 | Windows PowerShell | macOS / Linux |
| --- | --- | --- |
| 只装烧录工具 | `.\setup.cmd --install-flasher` | `bash setup.command --install-flasher` |
| 复位并检查握手，不写 Flash | `.\setup.cmd --connect COM5` | `bash setup.command --connect /dev/ttyUSB0` |
| **写入当前工作坊已编译的整包** | `.\setup.cmd --flash COM5` | `bash setup.command --flash /dev/ttyUSB0` |

Mac 端口通常为 `/dev/cu.wchusbserialXXXX`。握手成功会显示 `BootROM handshake succeeded`。只测连接可按 SW301 重启原应用。烧录前确认本工程的整包和目标板，`--flash` 会先解析整包，再覆盖目标分区。

**下载与校验**　版本锁定为 `26.12.24-ph3.1`。优先复用工程缓存或匹配的课堂工具。缺少时按系统和架构依次尝试 [GitCode](https://gitcode.com/sanchuanhehe/HiSpark-Badge/releases) 和 [GitHub](https://github.com/sanchuanhehe/HiSpark-Badge/releases/tag/hsflash-26.12.24-ph3.1)，校验 ZIP 及程序 SHA-256，验证版本和板型参数。安装位置为 `badge-workshop/.tools/hs-flash/26.12.24-ph3.1/<平台>/`。可将对应平台的小包原样放入与 `badge-workshop` 并列的 `ph3-assets`，或在其上级目录解压[全平台合集](https://gitcode.com/sanchuanhehe/HiSpark-Badge/releases/download/hsflash-26.12.24-ph3.1/hs-flash-PH3-PR42-all.zip)。请保留 `config` 和 `ChipProperties`。工程缓存校验失败时，将提示中的平台目录移走，再运行安装入口。

### 可选的 FBB 共享工具切换

正常上课无需改动共享安装。确有需要时可用下表命令替换 `FBB_INSTALL_DIR`（默认 `~/.hs-fbb`）下的程序。这会影响共用该版本的其他项目。若缺少 FBB 或尚未安装通用工具，切换命令会先安装。脚本要求 `tools/hs-flash` 下只有一个可执行文件候选，保留原有配置和芯片描述，在原程序旁备份为 `hsflash.pre-ph3` 或 `hsflash.exe.pre-ph3`。重复执行不会覆盖备份。若 FBB 已自行更新，恢复命令会停止以保护新版本。

| 操作 | Windows PowerShell | macOS / Linux |
| --- | --- | --- |
| 备份并切换 | `.\setup.cmd --replace-fbb` | `bash setup.command --replace-fbb` |
| 恢复原程序 | `.\setup.cmd --restore-fbb` | `bash setup.command --restore-fbb` |

### 手动使用全平台合集

以下路径按全平台合集解压到 `ph3` 目录举例。也可以直接使用脚本打印的程序路径。第一段检查串口，第二段会写入固件。只烧录成品时可将 `pkg` 换成教师提供的 .fwpkg 绝对路径。

### Windows PowerShell

```powershell
$flash = "C:\ph3\hs-flash-PH3\Windows-x64\hsflash.exe"
& $flash --help | Select-String -SimpleMatch "--board hispark_badge"
& $flash list serial
```

```powershell
$port = "COM5"
$pkg = ".\output\ws53\fwpkg\pack_all_core\ws53_liteos_app\ws53_liteos_app_all_in_one.fwpkg"
& $flash write -c ws53 -p $port --board hispark_badge -f $pkg
```

### macOS 或 Linux

```bash
case "$(uname -s)-$(uname -m)" in
  Darwin-*) flash="$HOME/ph3/hs-flash-PH3/macOS-universal/hsflash" ;;
  Linux-x86_64) flash="$HOME/ph3/hs-flash-PH3/Linux-x64/hsflash" ;;
  Linux-aarch64|Linux-arm64) flash="$HOME/ph3/hs-flash-PH3/Linux-arm64/hsflash" ;;
esac
"$flash" --help | grep -F -- '--board hispark_badge'
"$flash" list serial
```

```bash
port="/dev/cu.wchusbserialXXXX"  # Linux 示例为 /dev/ttyUSB0
pkg="./output/ws53/fwpkg/pack_all_core/ws53_liteos_app/ws53_liteos_app_all_in_one.fwpkg"
"$flash" write -c ws53 -p "$port" --board hispark_badge -f "$pkg"
```

### 检查上电结果

看到 `Write successfully.` 后，再以 **115200、8N1、无流控、DTR/RTS 均不置位**打开串口。每条命令以 CR+LF 结束。

| 操作 | 预期 |
| --- | --- |
| 观察开机画面 | 中文名片正读，串口出现 `[ui] lvgl ready=1` 和 `[epd] refresh complete` |
| `AT+BDBAT` | 返回电压和 SOC，或 `no reading`。没有有效读数时界面显示双横线 |
| `AT+BDEPD` | 刷新结束后核对 `full`、`errors=0` 和 `pending=0` |
| 向下拨摇杆、按 B | 进入中文状态菜单并能返回名片。星闪交换需要两块板另外验证 |

## 7　常见问题

| 现象 | 排查方法 |
| --- | --- |
| `fbb` 找不到或版本仍旧 | 运行 `uv tool update-shell` 后重开终端。Windows 用 `Get-Command fbb -All`，Mac/Linux 用 `type -a fbb` 找到 PATH 中排在前面的旧程序 |
| 已有版本号，构建环境未装完 | 若第 2 节在 `fbb setup` 时报错，检查网络后执行 `fbb setup --skip-tools`，确认 `self-test passed`。课程工具链按第 4 节配置 |
| 固件编译提示缺少 `PIL` | 在 FBB 构建环境中补装 Pillow。默认路径下，Windows 执行 `uv pip install --python "$HOME\.hs-fbb\venv\Scripts\python.exe" pillow==11.3.0`，macOS 和 Linux 执行 `uv pip install --python "$HOME/.hs-fbb/venv/bin/python" pillow==11.3.0` |
| 中文乱码、方框或找不到字体 | `BADGE_FONT_PATH` 要指向实际中文字体文件。默认依次尝试 STHeiti、PingFang、Noto Sans CJK 和微软雅黑。更换字体后重新生成位图 |
| `not a tree object` 或 `not a valid object name` | 按第 4 节核对课程仓库、分支和 `git cat-file` 结果。若课程分支已前移且浅克隆缺少锁定提交，在课程 SDK 目录执行 `git fetch --unshallow`，再做通用校验 |
| `hcc: required tool is unavailable for darwin-arm64` | 在空目录按第 4 节带 `--no-provision` 安装课程 SDK，另行配置原生 HCC |
| `cc1` 无法运行或只有约 130 字节 | 运行 `git -C "$work/fbb_ws53" lfs pull` 和 `lfs fsck`。备份后移走工作坊内旧的 `build/sdk/3602c850a69e` 及 `output`，再用新版脚本构建 |
| CMake 仍引用其他电脑的目录 | 备份后移走工程的 `output`，不要复用其他电脑的构建缓存。不要修改共享 SDK |
| 看不到 `--board hispark_badge` | 检查第 6 节工具路径。请保留整个适配版目录，避免误用 PATH 中的同名程序 |
| Linux 提示串口权限不足 | 用 `ls -l /dev/ttyUSB0` 查看实际设备所属组。若为 `dialout`，执行 `sudo usermod -aG dialout "$USER"` 并注销后重新登录 |
| 能打开串口但握手超时 | 确认工具支持 PH3 自动复位、串口未占用、主控供电正常。参考[串口排查](https://github.com/sanchuanhehe/HiSpark-Badge/blob/main/docs/ph3-uart-troubleshooting.md) |

**讲师课前检查**　提前在每种电脑上做一次主机自检、打开名片预览和固件编译。备好对应架构的烧录工具、macOS HCC 工具包及一份实板验收过的固件。45 分钟课堂内可先完成名片创作与交换模拟，再按设备数量轮流烧录。
