# HiSpark PH3 局域网安装站

## 准备站点

本目录保存安装站源码和校验清单。需要一套已有的 Windows 课堂资源才能构建。仓库不包含安装程序、SDK 二进制、缓存或签名私钥。

1. 在本目录创建 `public/`。按 [inputs.sha256](inputs.sha256) 从讲师资源目录复制 12 个文件，保持文件名和内容一致。除 DSH 外，也可以从匹配的完整课堂包解出这些资源。DSH 单独提供。
2. 在本目录用 `uv run --no-project --python 3.12 python build.py` 生成站点和完整离线包。需要支持 `git archive --mtime` 的 Git。构建器会检查输入摘要，并从当前提交的 `firmware/badge-workshop` 生成项目包。
3. 在 macOS 双击 `Start.command`。如有其他课堂站点已在运行，请先在原站点执行 `Stop.command`。同一用户只运行一个课堂服务。

## 在 Mac 上管理

- 双击 Start.command 启动，已启动时显示当前地址。双击 Stop.command 停止。服务由当前用户的 launchd 托管，关闭终端后仍可下载，注销或重启后需再次启动。
- 让 Mac 保持唤醒。服务只绑定 en0 的私有 IPv4 地址和 TCP 8765，约每 4 秒跟随 Wi-Fi 地址变化。换网后重新查看地址。Mac 与学员电脑须能互访，访客网络、热点隔离或防火墙可能阻止连接。
- 只在可信课堂网络运行。只读白名单位于 allowed.txt，public 是本地分发目录。服务使用 /private/tmp 中的独立快照，logs/runtime 记录位置。更新资源后停止再启动。服务没有登录限制，课程结束请停止。
- 本地完整离线包在 public/PH3-Windows-x64.zip。public/SHA256SUMS.txt 记录分发文件校验值，建议通过独立可信渠道提供给学员。

## Windows 10/11 x64

局域网安装页提供两个入口，选用一个即可。

- 开启 64 位 PowerShell，执行 `irm http://<当前Mac地址>:8765/setup.ps1 | iex`。直接从首页复制即可获得实际地址。
- 在首页下载 `PH3-Install.cmd` 并双击运行。该文件需要连着课堂局域网，离线包中的 `Install.cmd` 可脱网使用。

两个入口都由服务按当前网络地址生成，校验主脚本 install.ps1 和所需资源。自动复用带 LFS 的正式版 Git，未检测到时调用 Git for Windows 官方安装程序，可能出现系统授权提示。不自动烧录。地址变化后重新获取入口。仅在可信网络使用。

默认安装到 `D:\PH3`。要安装到 **`C:\PH3`**，在安装页点击「复制 C 盘命令」，或在 PowerShell 中任选一条执行。在线命令请替换 Mac 的实际地址。

```powershell
& ([scriptblock]::Create((irm http://<当前Mac地址>:8765/setup.ps1))) -Drive C
.\PH3-Install.cmd -Drive C
.\Install.cmd -Drive C
```

第二条在下载目录执行，第三条在离线包解压目录执行。`-Drive` 接受单个盘符，优先于 `$env:PH3_HOME`，仅对本次生效。未传参数时优先使用已有的 PH3_HOME。请选择可写的本地 NTFS 分区，预留 5 GB 空间。下文的 D 盘路径按实际安装目录替换。

换盘安装会在目标盘新建工程，复用经过 SHA-256 校验的下载文件。旧目录中的代码和名片仍在原处，不会自动合并。已有 Git for Windows 继续复用。缺少 Git 时，官方安装程序的目标为所选盘的 Git 目录，例如 `C:\Git`。课堂环境的临时目录为安装目录下的 tmp，只在构建及安装工具进程中生效。

### 在原目录升级

旧脚本提示 `A different kit is installed here` 时，先关闭正在编译或占用工程目录的程序，再从当前安装页重新获取命令或启动器。保留原盘符和原来的 `PH3_HOME`，无需删除 `.ph3-lan` 或清空目录。安装器会复用校验通过的下载文件，将旧工程连同 Git 历史移至 `old-xxxxxxxx`，再安装干净源码。

目录标记只标识 PH3 的目录结构。已发布的旧版摘要标记会自动迁移，源码和工具包仍分别校验 SHA-256。若提示 `Unrecognized PH3 kit`，请先核对目标路径，脚本不会接管无法识别的目录。

### 直接使用官方 FBB CLI

在执行安装命令的 PowerShell 或新开的终端中运行以下命令。已打开的 VS Code 请完全退出再启动。自定义安装目录时，把第二行换成实际工程路径。

```powershell
Get-Command fbb | Select-Object -ExpandProperty Source
Set-Location "D:\PH3\badge-workshop"
fbb --version
fbb build
```

默认入口是 `D:\PH3\ph3-cli\fbb.cmd`。安装程序仅将这个专用目录加入当前用户 PATH，保留原有条目。其他项目仍可在原目录调用 FBB。仅在安装的 `badge-workshop` 根目录运行时，入口会为该次命令准备项目 SDK、UART、SPI、开发签名、OpenSSL 和 GCC 运行库。不会全局替换 Python 或指定系统 SDK。

若找不到命令，请注销后重新登录。若系统 PATH 中已有其他 FBB 或终端配置了同名别名，请核对上面第一行的结果。可执行 `& "D:\PH3\fbb-shell.cmd"` 进入专用终端，或在工程目录用 `..\ph3-cli\fbb.cmd build`。如需停用用户入口，在 Windows 的用户环境变量 Path 中仅移除安装目录下的 `ph3-cli` 条目。

| 命令 | 用途 |
|---|---|
| fbb build | 按 fbb-project.toml 的 ws53_liteos_app 目标编译 |
| fbb run python tools/firmware.py --verify-only | 检查固件包与本次应用镜像 |
| fbb run python tools/setup_ph3.py --flash COM5 | 使用 PH3 板型自动复位和烧录，替换实际端口 |
| fbb monitor --port COM5 --baud 115200 | 在烧录完成后查看串口，下一次烧录前先关闭 |

### 独立的 Git 工程

安装器将已校验的源码解压到临时目录，自动初始化独立的本地 Git 仓库，在 `main` 分支创建一次初始提交。安装前校验 Git 目录树与打包时的 `firmware/badge-workshop` 一致。首次提交使用临时作者 PH3 Workshop，不改变学员的 Git 用户配置，不关联远端。SDK、工具链、构建缓存均不在初始提交中。

进入工程目录执行 `git status` 和 `git log -1 --oneline`。修改名片后执行 `git diff -- main/card.json`。后续自行提交时使用自己的 Git 身份。

### 干净工程和构建缓存

- 新装时只解压 Git 中的源码。打包时拒绝构建目录、CMake 缓存、开发私钥和固件产物。安装预览在 `D:\PH3\ph3-preview.png`。安装和查看版本不提前生成工程的 `build` 或 `output`。
- 需要一份未经修改的原始工程，可在首页单独下载 `badge-workshop.zip` 检查。需要开箱即用的全新环境，请在一键安装前指定新的短路径空目录，例如 `$env:PH3_HOME='D:\PH3-fresh'`，并用实际可写的路径。
- **重装替换整个工程。** 先停止编译、退出工程目录，再重新运行安装命令。原工程连同名片、Git 历史、私有 SDK 和构建结果移到同级的 `old-xxxxxxxx`，不自动合并。需要原名片时只复制备份里的 `main\card.json`。日常编译直接使用 `fbb build`，不必重装。
- Windows FBB 1.3.0 构建时用 `subst` 将 SDK 和工程的父目录映射到空闲盘符，优先从 Z 向前选择。构建结束后映射会解除，CMake 缓存仍可记录这些盘符。只有出现实际的路径不匹配错误才需要处理缓存。不要手动占用或删除映射盘。
- 请选择支持目录联接的本地 NTFS 分区。首次构建会在工程的 build\sdk 下建立短路径 s，指向同一目录下的课程 SDK 副本，避免 Wi-Fi 编译命令过长。每次构建前会核对联接目标。LVGL 的单文件编译选项使用源列表中的实际路径。
- 使用 [Ninja 1.13.2 上游发行版](https://github.com/ninja-build/ninja/releases/tag/v1.13.2) 的 `ninja-win.zip` 和 [COPYING](https://github.com/ninja-build/ninja/blob/v1.13.2/COPYING)（保存为 ninja-LICENSE.txt）。安装时先在工程外运行一条非交互构建规则并检查输出，限时 15 秒。通过后优先使用 `fbb\bin\ninja.exe`，保留 wheel 自带文件。验证时在工程目录运行 `fbb run where.exe ninja`，第一项应为课堂安装目录下的 `fbb\bin\ninja.exe`。

### 兼容入口

在安装目录的 PowerShell 中也可以运行以下命令。

| 命令 | 用途 |
|---|---|
| .\ph3.cmd --check | 检查环境 |
| .\ph3.cmd --card | 根据 badge-workshop\main\card.json 更新 build\card.png |
| .\ph3.cmd | 编译固件 |
| .\ph3.cmd --shell | 打开带 Git for Windows、Python、FBB 的终端 |
| .\ph3.cmd --flash COM5 | 替换为实际端口并关闭串口工具后烧录 |

CH343SER 驱动和 DeepSeek Harness 0.3.0-rc.5 是单独下载项，不自动安装。若没有 COM 端口，解压驱动包，设备管理器中选择对应的 CH9102 设备，更新驱动并指向 CH343SER\Driver，包含子文件夹。驱动 INF 包含 VID_1A86&PID_55D4。

## 资源与验证

- 课堂源码来自仓库当前提交的 firmware/badge-workshop。SDK 取自 github.com/sanchuanhehe/fbb_ws53 提交 3602c850a69e67a7670db00e91223da47622e2df，保留单提交和 7 个 LFS 对象，无原始远端配置。开发时通过脚本恢复 SDK。
- Git for Windows 2.56.1.2 来自 git-for-windows/git，Python 3.12.16 来自 astral-sh/python-build-standalone 20261215。uv、FBB CLI 1.3.0、组件管理器来自海思工具源，另有 Windows x64 的 PyPI wheel。hsflash 使用 PH3 26.12.24-ph3.1 构建包。驱动取自 HiSpark/hi_aiot_solution_cv610_ev_board，驱动文件提交 a86c7848e214f477b40a39d694a851cf9541d0c8。
- 已完成 Mac PowerShell 下载校验、离线读取校验、SDK 还原和归档、Win x64 的 21 项 wheel 离线目标目录安装、Ubuntu 虚拟机整包下载校验。Windows x64 实机已验证 D:\PH3 安装、FBB CLI 构建及固件包与应用镜像一致性。该机复用已有 Git，未测试全新安装 Git 或烧录。


## OpenSSL 3 报错与升级

旧版套件的便携 Git 内含 OpenSSL 4。胸牌要求 3.x。新版从 conda-forge 的 openssl-3.5.10-hcddeb53_0.conda 提取 Windows x64 运行文件和许可证，使用工作坊目录中的 openssl-3.5.10，ph3.cmd 会独立设置 WS53_OPENSSL。系统上的 OpenSSL 不会被替换。

已装旧版时，在相同 PH3_HOME 重新复制执行首页的一键命令，或重新下载 PH3-Install.cmd。脚本识别旧版本标记，备份原工程并保留已有便携 Git 目录，切换到正式版 Git。打开安装目录执行 .\ph3.cmd --check 检查环境。若为自定义路径，请先设置与首次安装时相同的 PH3_HOME。

DSH 官方下载地址为 https://download.deepseek.com/desktop/dsh-latest-windows-x64.exe ，当前站点的安装文件 SHA-512 已与官方 Win x64 更新清单核对。脚本、Git 和 OpenSSL 的文件摘要见 public/SHA256SUMS.txt。

## Windows GCC 启动错误 3221225781

对应 0xC0000135。WS53 交叉工具是 Win32 x86 程序。升级后，安装脚本和 ph3.cmd 在各自进程中优先使用 ws53-host-x86-v1\bin，提供 libssp-0.dll、libgcc_s_dw2-1.dll、libwinpthread-1.dll。不写入 System32、SysWOW64、Git 或 SDK。旧版用户在原 PH3_HOME 重跑首页命令即可，下载过的 CMD 入口需要重新获取。

安装检查包括 gcc -dumpmachine 和编译空依赖 C 文件。看到 WS53 GCC compile OK (RISC-V ELF32) 代表编译器和汇编器已生成符合预期的目标文件。继续执行 .\ph3.cmd 才会构建完整固件。已静态核对 45 个交叉工具和配套文件的导入符号，未包含 GDB 专属运行库。补丁归档内有来源、校验值和许可证。
