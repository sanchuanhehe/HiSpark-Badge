# 芯火胸牌工作坊

给自己做一张 200×200 的墨水屏名片，再和同桌试一次邀请、婉拒与接受。这是一个独立的 FBB 工程。解压后直接打开本目录，板型为 `hispark_badge`，FBB 芯片和构建目标分别为 `ws53`、`ws53_liteos_app`。

## 学员上手

准备 uv、Python 3.11+、系统 C 编译器和中文字体。macOS 可使用命令行工具自带的 Clang；Linux 可使用 GCC 与 Noto Sans CJK。自选字体用 `BADGE_FONT_PATH` 指向一个字体文件。首次运行时 uv 会安装 Pillow 11.3.0，讲师应在课前预热。

1. 用 AI 编程工具打开 `main/card.json`。把 `name`、`tag`、`topic` 改成自己的昵称、代号和话题。图标 `icon` 有七行，1 涂黑、0 留白。
2. 在工程根目录运行 `uv run workshop.py`，在浏览器打开终端显示的本地网址。给同桌看图三秒，再点「保存名片 PNG」。改过 JSON 后停止预览并重新启动。浏览器与固件共用同一个位图生成器。
3. 在同一页面点「邀请小林」，同桌点「模拟写入成功」。此时仍要等本人确认。第一个短码为 4821，每轮递增。60 秒无回应会超时，取消或婉拒后可重邀，同一个人只保存一张。
4. 请 AI 在 `host/index.html` 的「接受」旁加入「婉拒」按钮，沿用 `data-event="decline"`。直接刷新网页即可。在第二个终端运行 `uv run workshop.py check-lesson`，再由同桌实际点一遍。
5. 运行 `uv run workshop.py check` 可单独检查名片、交换状态机、电子纸命令、按键去抖和电量计转换。起始版刻意留给学员一个按钮；底层已实现 DECLINE 事件。

## 编译目标固件

本机已验证 Apple Silicon、FBB CLI 1.3.0、Python 3.12、CMake 3.31.10、本地构建的 HiSpark HCC 7.3.0 和 OpenSSL 3。SDK 和交叉编译器分别准备。首次构建需要 Git、tar、make、FBB 已激活的构建环境和存放 SDK 副本的空间。在 FBB 自己的构建 Python 环境安装 Pillow 11.3.0，用于 CMake 生成中文位图。

```sh
git clone --single-branch -b codex/ws53-macos-toolchain https://github.com/sanchuanhehe/fbb_ws53.git
export FBB_SDK_DIR="$PWD/fbb_ws53/src"
# 此处换成自己的 hispark/gcc 检出路径
export WS53_HCC_ROOT="/path/to/hispark/gcc/outputs/ws63-hcc-7.3.0-macos-arm64/cc_riscv32_musl"
# Apple Silicon + Homebrew OpenSSL 3
export WS53_OPENSSL="$(brew --prefix openssl@3)/bin/openssl"
# 进入解压出来的 badge-workshop 目录
cd /path/to/badge-workshop
uv run tools/firmware.py
```

脚本从锁定的 SDK 提交 `3602c850a69e67a7670db00e91223da47622e2df` 生成私有副本。供应商的打包流程会在 SDK 内生成临时参数、引导文件和中间库，副本使并行授课的不同工程互不干扰。Mac 教学构建在该副本中生成独立的临时开发根密钥。勿将 `build/` 作为课堂资料分发。工程的 FBB 原生入口仍是 `fbb build ws53_liteos_app`，在已配好编译器、字体、构建 Python 和签名配置的专用 SDK 工作副本中可以直接使用。

固件包在 `output/ws53/fwpkg/pack_all_core/ws53_liteos_app/ws53_liteos_app_all_in_one.fwpkg`。脚本核对包头、长度、应用分区及应用正文摘要。默认 SDK 使用 SignSuite=4 摘要封装。课堂源码、主机预览和目标构建均可独立于 CAD 仓库使用。真机烧录和上电结果请按[板级驱动与首件记录](boards/hispark_badge/README.md)核对。

## 从哪里读代码

| 文件 | 用途 |
| --- | --- |
| `fbb-project.toml`、`main/CMakeLists.txt` | FBB 目标、编译单元和位图生成 |
| `main/card.json`、`tools/card_image.py` | 名片内容和单色布局。白像素为 1，逐行 MSB 在前，共 5000 字节 |
| `main/exchange.c` | 双方确认、取消、婉拒、超时与旧回执过滤 |
| `main/app.c` | LiteOS 入口、单机 AT 调试命令 |
| `boards/hispark_badge/io.c` | 模组 GPIO、软件 SPI、I²C1、RGB 与附件接口 |
| `drivers/` | SSD1681 刷屏、按键去抖、电量计和板上轮询任务 |
| `host/`、`workshop.py` | 浏览器双人演练；事件交给同一份 C 状态机，程序只监听本机回环地址 |

本节课的星闪协议讲解覆盖广播与接入、SSAP 属性 UUID、句柄和写响应。浏览器通过本地事件演练；固件的 AT 邀请／取消是单机诊断。当前工程没有两块胸牌之间的无线名片传输，配对与双方确认需要真机联调。

## 素材

`host/core-face.svg` 来自 HiSpark-Badge 项目的 CORE 胸牌工程图。HiSpark、HiSilicon 标识归相关权利人所有。项目包不包含第三方 SDK、编译器、字体或私钥。标准阅读见 [OpenSparkLink 星闪标准](https://docs.opensparklink.com/sparklink-standards-myst/)。
