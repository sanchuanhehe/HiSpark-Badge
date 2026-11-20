# HiSpark 胸牌主板

使用 KiCad 10 打开 HiSpark-Badge.kicad_pro。[整机原理图 PDF](reports/HiSpark-Badge-schematic.pdf) 第 1 页为分区索引，点击图框可在编辑器内进入子页。

| 页 | 电路 | 查看重点 |
| --- | --- | --- |
| 2–3 | 充电、电源路径、3.3 V 升降压和电量计 | BQ24074 的两个限流设定、L201 开关回路、MAX17048 的报警和供电 |
| 4–5 | 无线模组和印制天线 | 44 个焊盘、上电绑带、32 kHz 晶体、π 匹配和倒 F 短路臂 |
| 6–7 | USB-C 与下载串口 | 双 Rd、ESD、CP2102N 供电、USB 与电池域之间的双向 UART 通道 |
| 8–9 | 电子纸逻辑电平和面板偏压 | 可关断屏电源、五路缓冲、FPC、正升压和负电荷泵 |
| 10–11 | 按键、RGB 和附件 | 摇杆方向和实体脚号、限流开关、I²C 隔离和接口顺序 |

PCB 保留 76 × 86 mm CORE 板框和已有显示布线。110 个封装已经放入板内。板顶右侧是 AE301 顶层铜箔、馈线、π 匹配和全铜层辐射区净空；模组、其余器件和接口为初步布局。布线进度和规则检查见[验证摘要](../validation.json)。[天线铜形与匹配详图](reports/pcb-antenna.pdf) · [当前顶层铜箔](reports/top-copper.pdf)

原生网表含 110 个位号，379 个有效引脚端点已逐项核对。 PCB 目前有 218 处待布线连接。J501 的四个外侧地焊盘到定位孔的铜间距为 0.1944 mm，当前工程规则为 0.2500 mm，需和板厂及 GCT 推荐焊盘图复核。PCB 已将 AE301 排除采购、将 C310/C311 标为 DNP。原理图用 Population 字段表达这三项装配意图，KiCad 的原生装配属性一致性检查仍报 3 项差异。

当前原生导出为 [ERC](reports/full-erc.json)、[DRC](reports/full-drc.json)、[网表](reports/badge-netlist.xml)。reports 里原有的 display 系列文件、pcb-drc.json 和 sch-erc.json 是旧版显示支路的独立检查快照。
