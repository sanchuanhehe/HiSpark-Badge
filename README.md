# HiSpark-Badge · 芯火

基于 WS53 的墨水屏开发者胸牌，选定米白 CORE 芯片轮廓，突出 HiSpark 与 HiSilicon 海思元素。

**CORE 首版结构和四层 PCB 已完成，KiCad 板级 DRC、未连接及原理图与 PCB 一致性检查均为 0 项。** [原图轮廓对照](docs/design/core-outline-overlay.png) · [结构与实尺图](hardware/design/mechanical/CORE-assembly-drawing.pdf) · [KiCad 主板](hardware/design/HiSpark-Badge.kicad_pcb) · [四层铜图](hardware/design/reports/routed-layers.pdf) · [11 页原理图](hardware/design/reports/HiSpark-Badge-schematic.pdf) · [系统框图](hardware/core/hardware-block-diagram.pdf)。首件插合、电源、USB 和装壳射频待实测。已有 34 个屏幕状态资源和本地交互演示。

工程组织参考本机 HSLink-LP；硬件、代码及验证结果独立维护。当前设计只保留一份，使用 Git 追踪历史。

[当前成本与逐项价差](hardware/bom/cost-estimate.md) · [连接器与电源首件验收](hardware/design/first-article.md)

## 从这里开始

- [PH3 首次上电与串口排查](docs/ph3-quick-start.md) · [正反面测点和 R112 补焊图](docs/HiSpark-PH3-USB快速上手与测点图.pdf)。普通电脑口首次使用前，逐板核对 CH9102F 的 500 mA 配置，再断电补焊 R112。
- [完整 UI/UX 设计稿](docs/design/HiSpark-WS53-UIUX-Design.html)
- [本版板面与佩戴设计](docs/design/finish-and-handling.md) · [胸牌交互原型](host/prototype/index.html) · [彩色装配 STEP](hardware/design/mechanical/CORE-assembly.step)
- [Y26 装配渲染图](docs/design/assets/HiSpark芯火胸牌_Y26_彩色装配渲染.png) · [已选定的 CORE 外观](docs/design/assets/core.png)
- [45 分钟 AI 编程实操课件](docs/workshops/HiSpark芯火胸牌_AI编程工作坊_45分钟实操课件.pptx) · [像素胸牌练习](docs/workshops/01-我的像素胸牌.md) · [星闪名片交换练习](docs/workshops/02-星闪名片交换.md)
- 20 块试点已按韩下三线电池座图纸改板并修订贴装坐标。制板、双面钢网及 SMT 使用同一包。[当前下单资料](hardware/design/reports/jlc-20-ph3/HiSpark-Badge-PH3-20板下单资料.zip) · [订单与核对记录](hardware/validation.json)
- [交互演示](host/prototype/index.html)：浏览器直接打开，A/B、摇杆、名牌编辑、交换确认与集章均为本地模拟。
- [需求基线](docs/requirements.md)、[架构](docs/architecture.md)、[下一阶段](docs/roadmap.md)
- [KiCad 工程](hardware/design/HiSpark-Badge.kicad_pro)
- [编辑器工作区](HiSpark-Badge.code-workspace)

## 目录

| 路径 | 用途 |
| --- | --- |
| `docs/` | 需求、架构、设计决策、验证计划与资料出处 |
| `docs/design/` | 已选定外观、完整设计书、屏幕位图与提示词 |
| `hardware/design/` | 唯一当前 KiCad 工程；含项目器件库、结构源与检查输出 |
| `hardware/reference/` | 外部参考图及来源，不直接改为本板电路 |
| `hardware/bom/` | 核心元器件完整料号、立创编码与装配状态 |
| `hardware/validation.json` | 文件检查及电气、RF、整板验证状态 |
| `firmware/` | 独立板型配置、应用分层与 SDK 接入位置 |
| `host/` | 交互原型及未来手机/桌面配套工具 |
| `tools/` | 可重复使用的设计书、屏幕与原型构建脚本 |
| `upstream.lock.json` | 参考版本、待引入依赖及来源记录 |

## 重新生成设计资源

Python 工具统一使用 uv。下列命令会安装 `tools/pyproject.toml` 声明的依赖，并覆盖对应的生成资源：

```sh
uv run --project tools python tools/build_screens.py
uv run --project tools python tools/build_design_book.py
uv run --project tools python tools/build_prototype.py
```

屏幕脚本默认使用 macOS 的 STHeiti 字体；其他系统通过 `BADGE_FONT_PATH` 指定含中文字符的字体。界面素材为概念样例，不是已接入固件的字库或驱动。

[课程固件](firmware/badge-workshop/README.md)是独立 FBB 离树工程，已锁定 WS53 SDK，支持 Apple Silicon 原生交叉编译和打包。在子工程运行 `uv run tools/firmware.py`。开发顺序见 [roadmap](docs/roadmap.md)。品牌图形仍是位置与风格示意，生产稿须替换为标准品牌资产。许可与第三方素材处理见 [NOTICE](NOTICE.md)。
