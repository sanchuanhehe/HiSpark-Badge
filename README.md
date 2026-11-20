# HiSpark-Badge · 芯火

基于 WS53 的墨水屏开发者胸牌，选定米白 CORE 芯片轮廓，突出 HiSpark 与 HiSilicon 海思元素。

**整机原理图及板载天线初版已完成。** [11 页原理图](hardware/design/reports/HiSpark-Badge-schematic.pdf)、[PCB 天线详图](hardware/design/reports/pcb-antenna.pdf)、[整体框图](hardware/core/hardware-block-diagram.pdf)和[逐位号 BOM](hardware/bom/schematic-bom.csv)可直接评审。板上已接通显示和射频支路，其余布线、射频调谐和样机验证待完成。已有 34 个屏幕状态资源和本地交互演示。

工程组织参考本机 HSLink-LP；硬件、代码及验证结果独立维护。当前设计只保留一份，使用 Git 追踪历史。

## 从这里开始

- [完整 UI/UX 设计稿](docs/design/HiSpark-WS53-UIUX-Design.html)
- [已选定的 CORE 外观](docs/design/assets/core.png)
- [交互演示](host/prototype/index.html)：浏览器直接打开，A/B、摇杆、名牌编辑、交换确认与集章均为本地模拟。
- [需求基线](docs/requirements.md)、[架构](docs/architecture.md)、[下一阶段](docs/roadmap.md)
- [KiCad 工程](hardware/design/HiSpark-Badge.kicad_pro)
- [编辑器工作区](HiSpark-Badge.code-workspace)

## 目录

| 路径 | 用途 |
| --- | --- |
| `docs/` | 需求、架构、设计决策、验证计划与资料出处 |
| `docs/design/` | 已选定外观、完整设计书、屏幕位图与提示词 |
| `hardware/design/` | 唯一当前 KiCad 工程；后续加入项目库与结构源 |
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

SDK 尚未下载、锁定或集成，当前没有固件构建命令。开发顺序见 [roadmap](docs/roadmap.md)。品牌图形仍是位置与风格示意，生产稿须替换为标准品牌资产。许可与第三方素材处理见 [NOTICE](NOTICE.md)。
