# HiSpark 胸牌主板

使用 KiCad 10 打开 HiSpark-Badge.kicad_pro。[整机原理图 PDF](reports/HiSpark-Badge-schematic.pdf) 第 1 页为分区索引，点击图框可在编辑器内进入子页。

| 页 | 电路 | 查看重点 |
| --- | --- | --- |
| 2–3 | 充电、电源路径、3.3 V 升降压和电量计 | BQ24074 的两个限流设定、L201 开关回路、MAX17048 的报警和供电 |
| 4–5 | 无线模组和印制天线 | 44 个焊盘、上电绑带、32 kHz 晶体、π 匹配和倒 F 短路臂 |
| 6–7 | USB-C 与下载串口 | 双 Rd、ESD、CP2102N 供电、USB 与电池域之间的双向 UART 通道 |
| 8–9 | 电子纸逻辑电平和面板偏压 | 可关断屏电源、五路缓冲、FPC、正升压和负电荷泵 |
| 10–11 | 按键、RGB 和附件 | 摇杆方向和实体脚号、限流开关、I²C 隔离和接口顺序 |

## 主板与装配

板框从 CORE 正视图等比提取。以 86.00 mm 高为基准，宽 85.00 mm；双挂孔 Ø7.40 mm，中心距 52.31 mm。PCB、STEP 和后盖引用相同的十段直线与十段圆弧。器件位置与装配数据逐个比对，110 个位置、转角、面别均一致。细小器件、连接器以装配包络表示。[轮廓对照](../../docs/design/core-outline-overlay.png) · [装配说明与源模型](mechanical/README.md) · [双面器件布局](reports/assembly-placement.pdf) · [逐位号坐标](reports/layout-register.csv)

四层板厚 1.60 mm。L1、L4 用于器件与局部布线并铺地，L2 主要作参考地，在下半部有局部信号穿越，L3 用于信号与电源。无线区四层净空，天线位置、短接臂和匹配焊盘按 TI 参考铜形。U201 靠近升降压电感和输入/输出电容，背面下部的升压和电荷泵直连屏座。USB 电池域、PH 线束和充电器在底部。电源主干以 0.43 mm 为主；USB 与 QFN 引脚处保留局部收窄。USB 为 CP2102N 全速链路，走线包含换层，尚未验证差分阻抗与信号质量。[四层铜图](reports/routed-layers.pdf) · [射频参考与匹配](reports/pcb-antenna.pdf)

GCT USB4105 的四个外侧地焊盘保留 0.60 mm 宽，长度改为 1.105 mm，中心沿 Y 外移 0.043 mm，铜到定位孔满足工程 0.25 mm 规则。一般线距 0.20 mm，U511、U101、J401、D501 的焊盘到过孔局部允许 0.15 mm。最小过孔为 0.40/0.20 mm；U101.6、U101.17、U201.15 焊盘内有过孔，试制注明树脂填孔、电镀盖铜。外观选白阻焊、黑丝印、沉金。[GCT 焊盘图](https://gct.co/files/drawings/usb4105.pdf) · [嘉立创填孔与盖铜工艺](https://jlcpcb.com/help/article/pcb-via-covering)

原生 DRC 板级 0 违规、0 未连接。一致性另列 3 项：两颗匹配电容 C310/C311 的 DNP 和印制天线 AE301 的 BOM 排除，原理图以 Population 字段记录、PCB 以原生属性记录。98 项贴装表按 BOM 装配状态过滤。ERC 保留 U401 QOD 与 OUT 按 TI 直接放电接法连接的引脚类型提示。首件仍需试装真实面板、电池和附件，测电源热耗、USB 枚举/传输及天线装壳后的 S11。[ERC](reports/full-erc.json) · [DRC](reports/full-drc.json) · [网表](reports/badge-netlist.xml) · [验证摘要](../validation.json)

[制造评审包](reports/HiSpark-Badge-fabrication-review.zip) 含 11 个 Gerber、PTH/NPTH 钻孔、工艺说明、BOM 和 98 项装配坐标。KiCad 装配坐标使用 Y 向上；人工审核表 layout-register.csv 使用正视工程坐标、Y 向下。双挂孔、四个壳螺孔与排线铣槽位于 Edge.Cuts。以上为首版样机工程数据。
