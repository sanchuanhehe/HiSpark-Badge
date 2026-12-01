# 系统架构

## 硬件分区（规划）

USB-C 输入接充电/电源路径与 USB-UART；受保护电池经电源管理供 WS53、电子纸和交互器件。附件通过可关断、限流的电源支路供电。主控、射频、屏幕、电池与人体之间的净空由实际器件和天线要求确定。

功能分区为 Power、Core/RF、Display/Input、Expansion/Debug。整机 KiCad 原理图分为 11 页，显示与印制天线支路已接入 PCB。整机电源域以及模组 44 脚分配见[核心设计](../hardware/core/README.md)。

## 固件分层（规划）

| 层 | 职责 |
| --- | --- |
| board | 精确板型、引脚、上电默认状态、可选外设能力 |
| drivers | 电子纸、按键、灯、电池与附件供电 |
| services | 资源存储、设备配置、低功耗、BLE 编辑、SLE 发现与交换 |
| app | 名牌、伙伴、集章、日程、工具、设置及状态机 |

[工作坊固件](../firmware/badge-workshop/README.md)已锁定 WS53 SDK。同一份程序可发起或接收邀请，通过 SSAP 交换整张名片，校验后替换 RAM 中的对端图。两块实板的射频、配对和屏显列入首件验收。

## 配套工具

host/prototype 是交互设计模拟；当前无蓝牙、串口、网络通信及设备权限请求。未来真实手机端负责编辑、预览、资源写入和维护，胸牌负责常显与短交互。协议确定之前不新增虚假的设备驱动接口。

## 资源源头

docs/design/screens.json 与 assets/screens 提供 UI 交接资源；tools/build_screens.py 是屏幕绘图源。host/prototype/template.html 为交互模板，tools/build_prototype.py 将同一份 screens.json 嵌入原型。docs/design/HiSpark-WS53-UIUX-Design.html 为自包含设计书。
