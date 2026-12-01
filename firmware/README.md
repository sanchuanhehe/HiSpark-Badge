# 固件

[badge-workshop](badge-workshop/README.md) 是芯火工作坊的可编译 FBB 离树工程。主机预览和目标固件共用名片数据。主机在本地演练邀请，固件通过 WS53 SLE / SSAP 交换墨水屏位图。板级驱动、接线依据、诊断命令及硬件验收范围见[板型说明](badge-workshop/boards/hispark_badge/README.md)。

- `badge-workshop/main/` 包含 LiteOS 入口、SDK 适配、邀请与双向分块传输。
- `badge-workshop/boards/hispark_badge/` 与 `badge-workshop/drivers/` 对应国产器件版原理图和主控 SDK。
- `boards/hispark_badge/board.json` 保留早期能力规划与待实测标记。实际编译的引脚定义在课程板型的 `io.c`。
- `sdk/` 和 `upstream/` 为原工程规划目录；课堂通过子工程的构建脚本读取锁定的外置 SDK。

当前验证覆盖主机测试、编译、链接和打包。电子纸、串口、按键、电源与两板无线的结果以首件记录为准。
