# 系统架构

## PH3 主板

[主板设计](../hardware/design/README.md)使用 CH9102F 提供下载串口。USB 和电池经电源管理为主控、电子纸和交互器件供电，20 板试点的附件区留空。查线时对照[模组焊盘](../hardware/core/module-pinmap.csv)和[板级 GPIO](../firmware/badge-workshop/boards/hispark_badge/io.c)，模组脚号和 SDK 枚举值分开使用。

## WS53 应用

[固件工程](../firmware/README.md)的构建入口是 [main/CMakeLists.txt](../firmware/badge-workshop/main/CMakeLists.txt)。以下路径相对 `firmware/badge-workshop/`。

- `main/app.c` 启动面板任务并注册 AT 命令。`main/panel_task.c` 处理按键、命令、显示、指示灯和电量采样。
- `boards/board_io.h` 声明板级操作，`boards/hispark_badge/` 维护引脚定义、外设操作和串口配置。`drivers/` 负责按键去抖、SSD1681 刷新和 CW2015 读数。
- `radio/radio.c` 管理邀请、同意、取消和超时。`radio/radio_sdk.c` 接入 SLE 和 SSAP。`radio/card_transfer.c` 分块传输并校验位图。收到的最近一张对方名片保存在 RAM，重启清空。
- `tools/card_image.py` 将 `main/card.json` 转为 200×200 黑白位图。浏览器预览和固件共用位图生成逻辑，修改后需要重新构建和烧录才能更新实板。

[Doxygen 开发指南](../firmware/badge-workshop/README.md#生成接口文档)按任务组织接口。AT 回调只投递命令，SDK 回调复制事件。面板任务推进星闪状态机和显示状态机。局刷坐标沿用预览方向，SPI 写入按行倒序，每行从左向右。

## 两种本地演示

- [课堂预览](../firmware/badge-workshop/README.md#学员上手)通过 `workshop.py` 启动，使用子工程的 `host/exchange.c` 模拟邀请。此文件只在电脑上编译。
- [整机交互原型](../host/README.md)展示菜单、模拟手机编辑和集章等设计。根目录 `tools/build_prototype.py` 将 `docs/design/screens.json` 嵌入 `host/prototype/template.html` 生成页面。

两种演示均不连接设备。手机改卡、名片持久化、集章和日程仍属产品规划。串口、屏幕、配对和双板传输按[首件计划](validation.md)单独验收。
