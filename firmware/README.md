# WS53 胸牌固件

打开 [badge-workshop](badge-workshop/README.md) 作为 FBB 工程。板型为 `hispark_badge`，构建目标为 `ws53_liteos_app`。

| 要做什么 | 从这里开始 |
| --- | --- |
| 安装工具、跑预览、编译与烧录 | [Windows、macOS 和 Linux 环境搭建](badge-workshop/docs/environment.md) |
| 看应用入口和 AT 命令 | [main/app.c](badge-workshop/main/app.c) |
| 改昵称、话题和图标 | [main/card.json](badge-workshop/main/card.json) |
| 查引脚、RGB 和串口 | [板型说明](badge-workshop/boards/hispark_badge/README.md) · [io.c](badge-workshop/boards/hispark_badge/io.c) · [uart.config](badge-workshop/boards/hispark_badge/uart.config) |
| 查任务调度、按键和电量 | [面板任务](badge-workshop/main/panel_task.c) · [按键去抖](badge-workshop/drivers/keys.h) · [电量计](badge-workshop/drivers/gauge.h) |
| 调整中文菜单 | [LVGL 名片和交流状态](badge-workshop/README.md#lvgl-93-名片和交流状态) · [界面代码](badge-workshop/ui/badge_ui.c) |
| 调试电子纸 | [整刷与局刷接口](badge-workshop/drivers/epd.h) · [窗口测试](badge-workshop/tests/epd_partial.c) |
| 核对 PH3 刷屏效果 | [连续操作与清屏](../hardware/design/reports/ph3-interaction-20261219/README.md) · [全屏差分](../hardware/design/reports/ph3-fastpage-20261219/README.md) · [四档策略与波形验证](../hardware/design/reports/ph3-lut-20261219/README.md) |
| 测量短时连刷 | [试验限制](badge-workshop/boards/hispark_badge/README.md#快速波形对照试验) · [PH3 五帧实测](../hardware/design/reports/ph3-waveform-20261219/README.md) |
| 生成 Doxygen 接口手册 | [生成步骤](badge-workshop/README.md#生成接口文档) · [工程配置](badge-workshop/Doxyfile) |
| 分享交流状态和查看附近的人 | [操作与协议](badge-workshop/docs/presence.md) · [编解码](badge-workshop/radio/presence.c) · [单板测试与双板待验项](../hardware/design/reports/ph3-presence-20261219/README.md) |
| 调试双板星闪交换 | [radio.c](badge-workshop/radio/radio.c) · [radio_sdk.c](badge-workshop/radio/radio_sdk.c) · [card_transfer.c](badge-workshop/radio/card_transfer.c) |
| 修改浏览器练习 | [host/index.html](badge-workshop/host/index.html) · [host/exchange.c](badge-workshop/host/exchange.c) |

在仓库根目录执行主机测试。测试使用模拟硬件和无线接口，无需接板。

```sh
cd firmware/badge-workshop
uv run workshop.py check
```

[构建脚本](badge-workshop/tools/firmware.py)从外部 Git 检出读取指定版本的 WS53 SDK。按[编译说明](badge-workshop/README.md#编译目标固件)准备工具链，再在同一目录执行 `uv run tools/firmware.py`。上板前看 [PH3 供电和串口排查](../docs/ph3-quick-start.md)。
