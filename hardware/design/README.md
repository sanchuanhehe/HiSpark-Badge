# HiSpark 胸牌主板

首次装配先看 [PH3 快速上手和串口排查](../../docs/ph3-quick-start.md)。普通电脑口下述慢充功能要求先核准 USB 配置并补焊 R112。

当前工作区为国产器件版。20 板贴装基线为每板 127 个位号、55 个料号。普通电脑枚举后提供限流慢充，声明高电流的 USB-C 电源自动开启并联支路。U201 输出标称 4.886 V，U203 输出系统 3.315 V。[电路变更、供电条件与首件检查](domestic-pilot.md) · [当前原理图](reports/domestic-pilot/原理图.pdf) · [当前 DRC](reports/jlc-20-ph3/drc.json)

本版 PCB 已完成布线。ERC、DRC、未连接项和原理图一致性问题均为 0。打样使用同一套 Gerber、BOM 和坐标。[20 板电池座修订版下单包](reports/jlc-20-ph3/HiSpark-Badge-PH3-20板下单资料.zip) · [电池座背面贴装图](reports/jlc-20-ph3/J101-背面贴装图.svg)

## Y26 已提交版本记录


使用 KiCad 10 打开 HiSpark-Badge.kicad_pro。[整机原理图 PDF](reports/HiSpark-Badge-schematic.pdf) 第 1 页为分区索引，点击图框可在编辑器内进入子页。

| 页 | 电路 | 查看重点 |
| --- | --- | --- |
| 2–3 | 充电、电源路径、3.3 V 升降压和电量计 | BQ24074 的两个限流设定、L201 开关回路、MAX17048 的报警和供电 |
| 4–5 | 无线模组和印制天线 | 44 个焊盘、上电绑带、32 kHz 晶体、π 匹配和倒 F 短路臂 |
| 6–7 | USB-C 与下载串口 | 双 Rd、ESD、CP2102N 供电、USB 与电池域之间的 UART 通道、DTR/RTS 主控复位 |
| 8–9 | 电子纸逻辑电平和面板偏压 | 可关断屏电源、五路缓冲、FPC、正升压和负电荷泵 |
| 10–11 | 按键、RGB 和附件 | 摇杆方向和实体脚号、限流开关、I²C 隔离和接口顺序 |

## 主板与装配

板框从 CORE 正视图等比提取。以 86.00 mm 高为基准，宽 85.00 mm；双挂孔 Ø7.40 mm，中心距 52.31 mm。PCB 与装配中的板体共用十段直线、十段相切圆弧。后盖在板边内收，贴衣面采用 R2.4 mm 滚圆，壳体肩角 R4 mm。[板面与佩戴设计](../../docs/design/finish-and-handling.md)现版坐标表含 111 个位号。复位电路更新了背面 Q511、R513–R515 的装配输入，结构模型与干涉报告对应 11 月 24 日版。细小器件、连接器以装配包络表示。[轮廓对照](../../docs/design/core-outline-overlay.png) · [装配说明与源模型](mechanical/README.md) · [双面器件布局](reports/assembly-placement.pdf) · [逐位号坐标](reports/layout-register.csv)

四层板厚 1.60 mm。L1、L4 用于器件与局部布线并铺地，L2 主要作参考地，在下半部有局部信号穿越，L3 用于信号与电源。倒 F 辐射臂采用 TI 参考铜形，四层横向净空左侧为 5.00 mm、右侧为 6.00 mm。C310 和 C311 信号焊盘直接接入馈线，叠层采用 JLC04161H-7628。U201 靠近升降压电感和输入/输出电容，背面下部的升压和电荷泵直连屏座。USB 电池域、PH 线束和充电器在底部。电源主干以 0.43 mm 为主；USB 与 QFN 引脚处保留局部收窄。USB 为 CP2102N 全速链路，走线包含换层，尚未验证差分阻抗与信号质量。[四层铜图](reports/routed-layers.pdf) · [射频参考与匹配](reports/pcb-antenna.pdf)

J501 按 HRO TYPE-C-31-M-12 推荐板边安装，定位孔到板边 5.79 mm、口面外凸 0.49 mm。四个外壳槽与两个定位孔已核对。20 块精简配置使用[射频修订版制板文件](reports/jlc-20-rf/HiSpark-Badge-RF-Gerber.zip)和[配套 SMT 坐标](reports/jlc-20-rf/HiSpark-Badge-RF-CPL.csv)。U201、L201 和本地三只 22 µF 改布在背面，反馈自 C205 引回。一般线距 0.20 mm，U511、U101、J401、D501 的焊盘到过孔局部允许 0.15 mm。全板 275 个过孔的钻孔均为 0.30 mm。U511 的 USB_DM、USB_CHR0 和 J401、D501 的接地过孔采用 0.55 mm 外径。U101 的 EN1 与裸露散热焊盘均从背层引到盘外盖油通孔，VSS 另以 0.30 mm 铜线直接连到 C102 地端的大面积背层地铜。C204、U301 模组地焊盘、C311 和 J401 附近也移开了贴近焊盘的过孔。[U101 焊盘与钻孔位置图](reports/u101-fanout.png)外观选白阻焊、黑丝印、沉金。[电源核算、连接器尺寸与首件验收](first-article.md) · [嘉立创四层板制程](https://www.jlc.com/portal/1/serviceGuide)

最小线宽为 0.15 mm，默认线宽和网络间距均为 0.20 mm。U101 第 6、17 脚的焊盘边缘与任何过孔铜环须有至少 0.15 mm 的物理间距，此项覆盖同网铜。完整 DRC 为 0 违规、0 未连接、0 一致性问题。原理图与 PCB 均使用原生属性记录 C310/C311 空贴以及 AE301 排除采购 BOM。99 项贴装表按 BOM 装配状态过滤。ERC 保留 U401 QOD 与 OUT 按 TI 直接放电接法连接的引脚类型错误（KiCad 标为 error；基线同项）。首件仍需试装真实面板、电池和附件，测电源热耗、USB 枚举/传输及天线装壳后的 S11。[ERC](reports/full-erc.json) · [DRC](reports/full-drc.json) · [网表](reports/badge-netlist.xml) · [验证摘要](../validation.json)

[制造评审包](reports/HiSpark-Badge-fabrication-review.zip) 含 11 个 Gerber、PTH/NPTH 钻孔、工艺说明、BOM 和 99 项装配坐标。KiCad 装配坐标使用 Y 向上；人工审核表 layout-register.csv 使用正视工程坐标、Y 向下。双挂孔、四个壳螺孔与排线铣槽位于 Edge.Cuts。以上为首版样机工程数据。
