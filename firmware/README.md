# WS53 胸牌固件

打开 [badge-workshop](badge-workshop/README.md) 作为 FBB 工程。板型为 `hispark_badge`，构建目标为 `ws53_liteos_app`。

| 要做什么 | 从这里开始 |
| --- | --- |
| 看应用入口和 AT 命令 | [main/app.c](badge-workshop/main/app.c) |
| 改昵称、话题和图标 | [main/card.json](badge-workshop/main/card.json) |
| 查引脚、RGB 和串口 | [板型说明](badge-workshop/boards/hispark_badge/README.md) · [io.c](badge-workshop/boards/hispark_badge/io.c) · [uart.config](badge-workshop/boards/hispark_badge/uart.config) |
| 查按键、墨水屏和电量 | [drivers/panel_task.c](badge-workshop/drivers/panel_task.c) |
| 调试双板星闪交换 | [radio.c](badge-workshop/main/radio.c) · [radio_sdk.c](badge-workshop/main/radio_sdk.c) · [card_transfer.c](badge-workshop/main/card_transfer.c) |
| 修改浏览器练习 | [host/index.html](badge-workshop/host/index.html) · [host/exchange.c](badge-workshop/host/exchange.c) |

在仓库根目录执行主机测试。测试使用模拟硬件和无线接口，无需接板。

```sh
cd firmware/badge-workshop
uv run workshop.py check
```

[构建脚本](badge-workshop/tools/firmware.py)从外部 Git 检出读取指定版本的 WS53 SDK。按[编译说明](badge-workshop/README.md#编译目标固件)准备工具链，再在同一目录执行 `uv run tools/firmware.py`。上板前看 [PH3 供电和串口排查](../docs/ph3-quick-start.md)。
