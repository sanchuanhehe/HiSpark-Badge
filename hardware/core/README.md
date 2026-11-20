# 芯火胸牌核心硬件

[整机框图与电子纸偏压图](hardware-block-diagram.pdf) · [核心物料与立创编码](../bom/core-parts.csv) · [模组 44 脚分配](module-pinmap.csv) · [KiCad 工程](../design/HiSpark-Badge.kicad_pro)

米白 CORE 胸牌采用正面裸屏、板上驱动、底部 USB-C 和背面电池。屏上 SSD1681 负责行列波形，主板提供 SPI、可关断的 3.3 V 和刷新所需正负偏压。整机分为 11 页原理图。[完整原理图](../design/reports/HiSpark-Badge-schematic.pdf) · [天线铜形及净空](../design/reports/pcb-antenna.pdf) · [逐位号 BOM](../bom/schematic-bom.csv)

## 主控、启动与射频

用户提供的模组为 LB-LINK BL-M353233XT1，手册标注芯片 Q353233N1100，12 × 12 × 1.8 mm，44 个半孔引脚，4 MB Flash，支持 BLE、SLE 1.0 与 2.4 GHz Wi-Fi。供应商资料尚未证明该具体模组可直接运行 HiSpark WS53 的现成固件。下载工具、SDK 版本及星闪示例需用该模组验证。HiSpark 与海思元素沿用现有 CORE 外观设计。[模组规格书，第 4–8、15–18 页](../reference/datasheets/BL-M353233XT1-v1.0.2.pdf)

- 焊盘 9 VDD33 与 22 VDDIO 共用 SYS_3V3，分别就近布 100 nF 去耦，模组入口预留 10 µF 与 22 µF。主电源以 3.16–3.46 V 和 600 mA 供电能力校核。检查上升时间、发射时瞬态和锂电低压时的最差压降。
- 焊盘 10、13 各 10 kΩ 下拉，启动阶段保持低电平，专用保留。焊盘 12 为低有效复位，手动复位拉低至少 10 ms，预留测点。37/38 为默认 UART_L0 TX/RX，连接 USB 桥的 RX/TX。量产前实测冷启动、下载和恢复。
- 内置 32 MHz，低功耗 RTC 在 24/25 脚外接 32.768 kHz 无源晶体。首选 ABS07-32.768KHZ-7-T，CL 7 pF。两侧初值 10 pF，假设每侧相等且等效杂散 2 pF，负载约为 10/2 + 2 = 7 pF。验证起振裕量、驱动功率、低温冷启动及走时，再确定负载和驱动挡位。
- 模组 2 脚经 R310 接板顶右侧的 2.4 GHz 印制倒 F 天线 AE301。相邻的 1、3 脚就近接地，天线短路臂由 AE301.2 接地。R310 首装 0 Ω，C310/C311 是并联调试位。顶层铜形采用 KiCad 随附的 Texas_SWRA117D_2.4GHz_Right。四层净空覆盖辐射臂，馈线下方有内层参考地。0.28 mm 馈线宽为初值，50 Ω 阻抗须用板厂实际叠层复核。天线周围避开挂绳扣、屏框、电池和装饰铜边。实板测裸板、装壳以及实际佩戴三种状态的 S11 和通信距离。[TI SWRA117D 参考设计](https://www.ti.com/lit/an/swra117d/swra117d.pdf)

## 供电与 USB

USB-C 的 VBUS 同时进充电芯片和 USB 桥。CC1、CC2 各自接 5.1 kΩ 到地，同名 USB 2.0 数据脚在插座处合并后经 USBLC6-2SC6 到 CP2102N。USB 桥从 VBUS 供电，QFN28 的 VDD 直接供桥内逻辑及 TXU0202 的 A 域。VBUS 检测按原厂 22.1 kΩ 上臂、47.5 kΩ 下臂接入。TXU0202 的 A、B 电源分别来自 USB 和系统，OE 由 A 域使能，两条通道方向相反。关机插线与电池供电拔线都要检查串口脚的反灌电流。[CP2102N 原厂资料](https://www.silabs.com/documents/public/data-sheets/cp2102n-datasheet.pdf) · [TXU0202](https://www.ti.com/lit/ds/symlink/txu0202.pdf)

| 支路 | 首版电路与核验条件 |
| --- | --- |
| 充电与供电切换 | BQ24074 的 IN 接 5 V，BAT 接 1S 保护包，OUT 接主稳压输入。USB 有效且有足够压差时 OUT 典型 4.4 V，拔线后由电池供电。ISET 4.42 kΩ 得约 201 mA，TS 接匹配原厂温阻曲线的 10 kΩ NTC，CE 拉低。ITERM、TMR 采用手册允许的开路默认值。按手册就近布置 IN/OUT/BAT 电容与裸露焊盘散热。 |
| USB 输入预算 | CP2102N 选 28 针并配置充电检测和 USB 配置描述符。EN2 拉高，EN1 经 47 kΩ 上拉，由 CHR0 经 2N7002 拉低，栅极 10 kΩ 下拉。只允许 ≥500 mA 的端口启用充电路径。其余状态均挂起 BQ 输入，系统依靠电池。ILIM 4.12 kΩ，200–500 mA 档典型 K=1525 AΩ，约 370 mA。按 K=1720、阻值 −1% 计算最坏约 422 mA，余下预算留给 USB 桥。验证上电默认 GPIO、枚举、充电口识别、USB 挂起及任意插拔顺序。 |
| 主稳压 | TPS63021 固定 3.3 V，1.5 µH 电感。起始输入 2×10 µF、输出 3×22 µF，校核偏压下的有效电容量，按资料安排 VINA 去耦、FB 到 VOUT、PS/SYNC 低进省电模式。滑键控制 EN 并加默认下拉，关机后仍可 USB 充电。 |
| 电池与峰值 | 500 mAh 为目标，面向带保护板和 10 kΩ NTC 的 1S 4.2 V 包。保守叠加 600 mA 模组、234 mA 附件上界、100 mA 刷新预留与 20 mA 其他，为 954 mA@3.3 V。电池 3.0 V、转换效率假设 85% 时约需 1.24 A。向电池厂确认连续电流、≥1.5 A 的脉冲持续能力、保护阈值、温升、尺寸和插头极性，再冻结型号。若首样电芯能力较低，限制附件、刷新与发射并发。 |
| 扩展口 | TPS2553 限流开关由 ACC_EN 控制，默认下拉，133 kΩ 设定约 200 mA；按 TI 公式估算约 174–234 mA。两接口共用限额。U702 双路模拟开关由 ACC_EN 控制，主机侧各 4.7 kΩ 上拉至 SYS_3V3，附件侧各 10 kΩ 上拉至 ACC_3V3。外接自供电设备需有总线隔离方可支持热插拔，首版按由胸牌供电的附件设计。 |

数据来自 [BQ24074](https://www.ti.com/lit/ds/symlink/bq24074.pdf)、[TPS63021](https://www.ti.com/lit/ds/symlink/tps63021.pdf) 与 [TPS2553](https://www.ti.com/lit/ds/symlink/tps2553.pdf)。休眠目标按电池端计量。若以 500 mAh、80% 可用容量和 7 天为目标，整机平均电流预算约 2.38 mA。静态显示、刷新、星闪广播和附件使用需分别测量后按实际占空比加权。

U202 MAX17048 直接由 1S 电池供电，CELL 接电池正端，QSTRT 和 CTG 接地。SDA/SCL 在内部总线上，低有效 ALRT 用 10 kΩ 上拉至系统电源后送模组 34 脚。附件断电时仍可读取电池状态。[MAX17048 应用图 14](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX17048-MAX17049.pdf)

## 电子纸与装配

采购描述写为 **Waveshare 1.54inch e-Paper，裸屏 SKU 12561，黑白 V2 / SSD1681**。立创 C5374685 的商城条目省略了控制器版本，要求供应商确认排线版本。屏玻璃 37.32 × 31.80 × 1.05 mm，有效区 27 × 27 mm。J401 选 Hirose FH12-24S-0.5SH(55)，0.5 mm 间距、下接触。按来料正面图、排线实际弯折方向与连接器 1 脚做纸样/实物插接。先核 15/16/17 的电源地及 1/24 方位，再通电。玻璃靠边框支撑，排线留弯曲余量，背面电池及键柱避开玻璃受力区。[微雪裸屏](https://www.waveshare.com/1.54inch-e-paper.htm) · [面板引脚及外围电路，PDF 第 5–8 页](../reference/datasheets/Waveshare-1.54-EPD-V2.pdf)

- Q401 的 1/2/3 分别为 G/S/D，D401–D403 的 1/2 为阴极/阳极。J401 的 24 个电气焊盘从 1 到 24 连续编号，两只 MP 为机械固定。检查过独立验证板的封装焊盘和本工程导出的原生网表。J401.8 接地选 4-wire SPI，.19 VPP 按面板外围图悬空。[Si1308EDL](https://www.vishay.com/docs/63399/si1308edl.pdf) · [MBR0530T1G](https://www.onsemi.com/pdf/datasheet/mbr0530t1-d.pdf)
- U401 给整条显示支路配电，100 kΩ 使上电默认关闭。U402 用屏电源供电，五路输入在屏断电时具有 Ioff。模组 3.3 V I/O 的 VOH 保证值为 2.4 V，裸屏的 VIH 要求 0.8×VDDIO，3.3 V 时为 2.64 V。缓冲器输入门限 2.0 V，轻载输出满足屏端门限。BUSY 由屏直接输出，47 kΩ 下拉，MCU 按高有效读取。U402 的两个使能端接地，未用输入固定在地，未用输出悬空。[SN74LVC244A](https://www.ti.com/lit/ds/symlink/sn74lvc244a.pdf) · [TPS22919 关断放电接法](https://www.ti.com/lit/ds/symlink/tps22919.pdf)
- 刷新时先置 CS 高、CLK 低，建立控制脚状态，开 EPD_EN。待 EPD_3V3 稳定后硬复位，再按 V2 流程软复位、等待 BUSY、设置窗口并写一帧 5,000 字节。触发全刷，待 BUSY 回落，发深睡命令再关电。异常超时记录一次失败，按冷启动流程做一次恢复。局刷波形、温度修正及全刷清残影间隔以实际裸屏批次为准。[微雪 V2 示例](https://github.com/waveshareteam/e-Paper/blob/master/RaspberryPi_JetsonNano/c/lib/e-Paper/EPD_1in54_V2.c)
- 首次验证从 TP401/402 供限流 3.3 V。关屏测 EPD_3V3、静态电流与信号反灌。插屏后先验证供电和复位，再用高阻探头核对 VGH/VGL 极性、与屏规格相符的工作范围及 BUSY。显示黑、白、棋盘格和中文名牌，记录全刷/局刷时间、电池端能量和掉电保图。排线版本、RESE、飞跨电容和肖特基方向影响首刷，须按同批样品核验。
- 如供应商只能提供带 PCB 的 SKU 12955，可用于台架对照。若换其他 1.54 英寸裸屏，即使分辨率相同，也先重核 FPC、驱动芯片、偏压外围及 LUT，再更新 J401 和 BOM。

## 交互与结构

A/B 使用 AGPIO3/4，摇杆中心使用支持深睡输入唤醒的 MGPIO6，按键按下接地。摇杆四向和 A/B 分别读取，软件去抖；刷新忙时合并输入。RGB 各色单独串阻，按器件 Vf 与轻载亮度定值。SAO 和 JST-SH 共用 I²C1，SAO 另有两路 GPIO。JST-SH 按 Qwiic 对接线序 1 GND、2 3V3、3 SDA、4 SCL，最终以配对线束与座体端子号验证；SAO 使用官方插合视图核 pin 1、丝印与防反方向。[SAO 接口规范](https://badge.team/docs/standards/sao/)

PCB 按 76 × 86 mm 工程外廓布置屏座、正面按键、扩展接口和背面电源器件。印制天线占据板顶右侧，最终结构须留足天线与金属挂绳件的距离。电池及开关高度、屏幕受力和佩戴无线性能等待样机核对。

## 当前设计检查

原生网表含 110 个位号，379 个有效引脚端点已逐项核对。 模组全部 44 脚及显示支路原有 97 个有效端点均在核对范围内。ERC 保留 U401 的 QOD 与 OUT 直连一项，这是 TI 直接放电接法与标准库引脚类型之间的提示。PCB 目前有 218 处待布线连接。J501 的四个外侧地焊盘到定位孔的铜间距为 0.1944 mm，当前工程规则为 0.2500 mm，需和板厂及 GCT 推荐焊盘图复核。PCB 已将 AE301 排除采购、将 C310/C311 标为 DNP。原理图用 Population 字段表达这三项装配意图，KiCad 的原生装配属性一致性检查仍报 3 项差异。
