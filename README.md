# HiSpark-Badge · 芯火

基于 WS53 的墨水屏开发者胸牌，选定米白 CORE 芯片轮廓，突出 HiSpark 与 HiSilicon 海思元素。

当前版本为 **PH3，20 板试点**。WS53 工作坊应用已通过主机测试和目标编译打包。实板功能、射频和续航按[验证计划](docs/validation.md)分别验收。

## 一条命令安装工作坊

先按[搭建指南](firmware/badge-workshop/docs/environment.md)准备系统工具。无需下载仓库。安装器会获取并校验工程和对应平台的工具，自动安装 FBB、WS53 SDK 和 PH3 版 hsflash，生成名片并编译固件。不会自动烧录。

**Windows 11 x64 · PowerShell**

```powershell
irm https://gitcode.com/sanchuanhehe/HiSpark-Badge/releases/download/ph3-setup-1.0.0/install.ps1 | iex
```

**macOS Apple Silicon / Linux x86-64**

```sh
curl -fsSL https://gitcode.com/sanchuanhehe/HiSpark-Badge/releases/download/ph3-setup-1.0.0/install.sh | sh
```

备用入口可将命令中的 `https://gitcode.com/sanchuanhehe/HiSpark-Badge/releases/download/ph3-setup-1.0.0` 替换为 `https://raw.githubusercontent.com/sanchuanhehe/HiSpark-Badge/main`。

工作目录在用户主目录下的 `HiSpark-PH3/badge-workshop`。编辑 `main/card.json` 后，执行 `.\setup.cmd` 或 `bash setup.command` 重新构建。Intel Mac 和 Linux ARM64 只安装烧录工具。可先查看 [Shell 脚本](install.sh) 或 [PowerShell 脚本](install.ps1)。

## 从这里开始

- **开发固件**　[三平台搭建指南](firmware/badge-workshop/docs/environment.md) · [工程入口与代码导航](firmware/README.md) · [应用入口](firmware/badge-workshop/main/app.c) · [板级引脚](firmware/badge-workshop/boards/hispark_badge/io.c) · [编译与双板练习](firmware/badge-workshop/README.md)
- **首次上电**　[PH3 供电与串口排查](docs/ph3-quick-start.md) · [正反面测点和 R112 补焊图](docs/HiSpark-PH3-USB快速上手与测点图.pdf) · [首件验收](hardware/design/first-article.md)
- **烧录排障**　[Windows 串口自动复位测试](docs/ph3-windows-reset.md) · [COM 口能打开但烧录握手失败](docs/ph3-uart-troubleshooting.md)
- **查看主板**　[KiCad 工程](hardware/design/HiSpark-Badge.kicad_pro) · [当前原理图](hardware/design/reports/domestic-pilot/原理图.pdf) · [供电与 USB](hardware/design/domestic-pilot.md) · [模组 44 脚](hardware/core/module-pinmap.csv)
- **制板与贴片**　先核对 [D601 绿标方向及返修方法](hardware/design/reports/jlc-20-ph3-d601/README.md)，再按机台零度选择坐标。[PH3 原下单包](hardware/design/reports/jlc-20-ph3/HiSpark-Badge-PH3-20板下单资料.zip) · [装配说明](hardware/design/reports/jlc-20-ph3/下单说明.txt) · [检查与订单记录](hardware/validation.json)
- **项目进度**　[需求基线](docs/requirements.md) · [系统架构](docs/architecture.md) · [下一阶段](docs/roadmap.md) · [编辑器工作区](HiSpark-Badge.code-workspace)

## 设计与教学资料

- [CORE 外观](docs/design/assets/core.png) · [轮廓对照](docs/design/core-outline-overlay.png) · [佩戴设计](docs/design/finish-and-handling.md) · [UI/UX 设计稿](docs/design/HiSpark-WS53-UIUX-Design.html)
- [浏览器原型](host/prototype/index.html) · [45 分钟原型课件](docs/workshops/HiSpark芯火胸牌_AI编程工作坊_45分钟实操课件.pptx) · [像素胸牌练习](docs/workshops/01-我的像素胸牌.md) · [交换模拟练习](docs/workshops/02-星闪名片交换.md)
- 早期版本对照　[核价记录](hardware/bom/cost-estimate.md) · [系统框图](hardware/core/hardware-block-diagram.pdf) · [原理图](hardware/design/reports/HiSpark-Badge-schematic.pdf) · [铜层图](hardware/design/reports/routed-layers.pdf) · [结构图](hardware/design/mechanical/CORE-assembly-drawing.pdf) · [装配 STEP](hardware/design/mechanical/CORE-assembly.step) · [Y26 渲染](docs/design/assets/HiSpark芯火胸牌_Y26_彩色装配渲染.png)

## 目录

| 路径 | 用途 |
| --- | --- |
| `docs/` | 需求、架构、设计决策、验证计划与资料出处 |
| `docs/design/` | 已选定外观、完整设计书、屏幕位图与提示词 |
| `hardware/design/` | 唯一当前 KiCad 工程；含项目器件库、结构源与检查输出 |
| `hardware/reference/` | 外部参考图及来源，不直接改为本板电路 |
| `hardware/bom/` | 核心元器件完整料号、立创编码与装配状态 |
| `hardware/validation.json` | 文件检查及电气、RF、整板验证状态 |
| `firmware/` | [badge-workshop](firmware/badge-workshop/) 为唯一 FBB 工程，含应用、板型、驱动与测试 |
| `host/` | 整机交互原型，仅在浏览器本地运行 |
| `tools/` | 可重复使用的设计书、屏幕与原型构建脚本 |
| `upstream.lock.json` | 外置 WS53 SDK 提交、工具链版本及参考来源 |

## 重新生成设计资源

Python 工具统一使用 uv。下列命令会安装 `tools/pyproject.toml` 声明的依赖，并覆盖对应的生成资源：

```sh
uv run --project tools python tools/build_screens.py
uv run --project tools python tools/build_design_book.py
uv run --project tools python tools/build_prototype.py
```

屏幕脚本默认使用 macOS 的 STHeiti 字体；其他系统通过 `BADGE_FONT_PATH` 指定含中文字符的字体。界面素材为概念样例，不是已接入固件的字库或驱动。

许可与第三方素材处理见 [NOTICE](NOTICE.md)。
