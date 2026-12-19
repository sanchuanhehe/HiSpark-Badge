# HiSpark 胸牌国产器件版 · 20 板试点

**D601 返修与复投**　正面挂孔向上，灯珠绿标应在左。实物绿标在右且红蓝互换、绿色不亮时，先断电，在板面内旋转灯珠 180° 重焊。请按[返修图与机台零度说明](reports/jlc-20-ph3-d601/README.md)选择唯一一份 CPL，下方原包保留首批坐标。

本版工厂每板贴 127 个位号，共 55 个立创料号。BL-M353233XT1 模组收板后自行焊接，200×200 黑白墨水屏和三线保护电池包另行装配。附件区、天线调谐电容 C310/C311 留空。R112 在串口配置验收后补焊。[工程原理图](reports/domestic-pilot/原理图.pdf) · [完整装配明细](../bom/schematic-bom.csv) · [贴片坐标](reports/jlc-20-ph3/HiSpark-Badge-PH3-CPL.csv)

**20 板下单资料**　压缩包含 Gerber、钻孔、SMT BOM、坐标和双面贴装说明。KiCad 10.0.7 的 ERC、DRC、未连接项和板图一致性问题均为 0。已逐位号核对钢网开口，正面 20 个、背面 107 个。升压和降压的开关线均在背面，长度分别为 3.996 mm 和 2.075 mm，各使用 0.65 mm 线宽和 0 个过孔。功能、充电温升和射频性能待首件实测。[下载同版下单包](reports/jlc-20-ph3/HiSpark-Badge-PH3-20板下单资料.zip) · [制造文件核对](reports/jlc-20-ph3/制造核对.json)

**电池座与贴装方向**　J101 的两只固定耳中心相距 9.50 mm，耳排和信号排中心相距 5.70 mm。背面贴装图的下排从左往右为 GND、NTC、BAT+。J501 的贴装中心按两定位柱校准为 (138.000, −140.970) mm，开口朝板外。贴片坐标已按器件安装面转换，导入时由工厂核对实际机台模板。若重新导出，先用 KiCad 按绝对坐标导出双面毫米 CSV，再用 KiCad 自带 Python 运行坐标工具，依次传入 PCB、该 CSV、工厂 BOM 及输出路径。[J101 背面贴装图](reports/jlc-20-ph3/J101-背面贴装图.svg) · [坐标导出工具](../../tools/export_jlc_positions.py)

| 电路 | 本版器件与设计 | 首件检查 |
| --- | --- | --- |
| 充电与供电切换 | U101 ETA6003 配 L101，R103/R104 各 5.1 kΩ，电池恒流约 196 mA。U105 精密限制默认电流端口。CC 声明高电流时 U102 并联供电，充电与负载共同使用输入预算。 | 在 USB 接头量整机电流，在电池端量双向电流，同时观察模组 3.3 V。 |
| 本地升压 | U201 圣邦 SGM66051-ADJYTN6G/TR。SW201 控制 EN。R207 / R208 为 887 kΩ / 100 kΩ，标称输出 4.886 V，低高端反馈组合约 4.671–5.084 V。C201 靠近升压输出，C203 靠近下一级输入。 | 上电观察 C201 波形和电池侧电流，记录启动、稳态、关机放电与温升。 |
| 系统 3.3 V 降压 | U203 拓尔微 TMI3408。R202 / R204 采用 100 kΩ / 22.1 kΩ、0.1% 电阻，标称输出 3.315 V。R210（8.2 kΩ）串 C209（4.7 nF）跨接上臂，C210（三环 47 µF / 10 V）接在降压输出端。R209 / C206 延时使能，RC 时间常数 10 ms。L201、L202 均为顺翔诺 2.2 µH，与充电电感 L101 同料。 | 逐级加到试点预算 720 mA，示波器同时观察本地 5 V 和模组近端 3.3 V，检查刷屏与无线发射叠加时的瞬态。 |
| 电量计 | U202 赛微 CW2015CHBD。CELL 与 VDD 分别经 470 Ω、100 Ω 滤波，I²C 接系统电源域。 | 用电池包供应商的电芯曲线配置 CW2015，验证上电读数、充放电百分比和休眠恢复。 |
| 下载串口 | U511 沁恒 CH9102F，U512/U513 长晶 CJ74LVC1T45 分别负责发送、接收。Q511 双 MOS 配合 DTR/RTS 复位主控。 | 正反插各跑一次枚举、自动复位、烧录和串口回读。拔掉 USB，检查串口侧静态电流。 |
| 屏幕、按键和接口 | U401 圣邦 SGM2578 控制屏幕供电，U402 在屏幕断电时隔离五路输出。J501 采用星坤 U262-161N-4BVC11，定位孔中心到板边 6.25 mm，前壳脚中心到板边 2.60 mm，口面名义外凸约 0.02 mm。 | 先试装排线、USB 插头和背壳。核对电池 J101 的 1 脚 BAT+、2 脚 NTC、3 脚 GND，再接电池。测试五向键、RGB 颜色和白黑整屏刷新。 |

**低电量带载**　试点按模组 600 mA、屏幕刷新 100 mA、其余 20 mA 合计 720 mA 估算。假设降压效率 90%，5 V 级约需 0.53 A。圣邦手册第 6 页的典型曲线表明，输入 2.7 V、输出 5 V 时可带约 0.76 A。实板须测低压冷启动、两级环路的负载阶跃、静态电流和温升。附件满配的 954 mA 需另验。[圣邦 SGM66051 手册](https://www.sg-micro.com/rect/assets/eda31bac-7dd0-47c6-8b39-d7f833382093/SGM66051.pdf) · [拓尔微 TMI3408 手册](https://datasheet.lcsc.com/datasheet/pdf/6a495e1bbf2f30e39d15b783a22317be.pdf?productCode=C478951)

### 一根数据线烧录、看串口和慢充

| 端口状态 | 供电支路 | 学员能做什么 |
| --- | --- | --- |
| 普通电脑口，未配置、被拒或挂起 | U102、U106、U105 关闭。桥及检测电路由 VBUS 供电，已装电池供胸牌 | 配置前可枚举。主机恢复并重新允许后继续下载、看串口 |
| 普通电脑口，接受 500 mA 配置 | U106 和 U105 开。U102 关 | 一线下载、看串口、慢充。峰值电流由电池补足 |
| USB-C 声明 1.5 A 或 3 A | U102 和精密限流支路并联向 CHG_IN 供电，典型合计约 0.925 A | 无电池可运行 720 mA 测试。有数据功能的端口同时支持串口 |
| CC 从高档降至默认 | 已配置且活动时退至低档，未配置或挂起则关闭两路 | 电池接手差额。拔线后由电池供电 |

U103 比较 CC1/CC2 与约 0.687 V 的门限。Q101 只让高电流声明开启 U102。D101 接主机 ACT#，D102 接 CC 检测，两者经 Q102 控制 LOW_ALLOW，同时驱动 U106.EN 和 U105.ENUV。U102 和 U106 均为带反向阻断的 SGM2551A，R107/R116 各 68 kΩ，单路典型约 549 mA。U105 在 U106 后把低档进一步限制到约 375 mA。C108 为 4.7 nF 软启动电容，C109 为 1 µF 局部旁路，R114/R115 设定控制节点的默认电平。[圣邦双支路开关](https://www.sg-micro.com/rect/assets/46f9936a-1c54-4045-952c-4e3647b9d7c5/SGM2551A_SGM2551C.pdf) · [精密限流器及引脚](https://www.sg-micro.com/rect/assets/08c56d27-c023-498c-abca-bdb5a3e4af99/SGM2531_SGM2531A.pdf)

R113 选 34.8 kΩ、1%。按 ±100 ppm/℃ 的保守温漂计，其最大约 35.38 kΩ，低于圣邦 SOIC-8EP 在 −40 至 85 ℃给出 440 mA 上限的 35.7 kΩ 测试点。按电阻增大、限流增大的特性取 440 mA 作设计上界，为桥、检测和静态电流预留 40 mA，距 500 mA 还留 20 mA。瞬态电流另在 USB 接头测量。[圣邦电气特性表](https://www.sg-micro.com/rect/assets/08c56d27-c023-498c-abca-bdb5a3e4af99/SGM2531_SGM2531A.pdf) · [R113 订货规格](https://jlcpcb.com/partdetail/697000-TD03G3482FT/C667700)

**装配工序**　R112 先不随 SMT 回流。使用可写 EEPROM 的 CH9102F 批次，逐板写入 USB 2.0 单一配置的 500 mA 最大电流，重新插拔，用 USBView 或 Linux 的 `lsusb -v` 确认 `bMaxPower = 250`（工具可能显示 `MaxPower 500mA`）。回读通过后补焊 R112（0402、0 Ω、C2906858），再验收挂起和恢复。20 板另备 20 颗净用量。ACT# 表示主机已接受配置，因此每块桥的描述符须先核准。[沁恒 CH9102F 手册](https://datasheet.lcsc.com/datasheet/pdf/f55392464765af6a493e3d4f966c474e.pdf?productCode=C2858418) · [首件测量步骤](first-article.md)

**制板与装配**　四层 1.6 mm，采用嘉立创 JLC04161H-7628，L1–L2 和 L3–L4 的介质均为 0.2104 mm，射频馈线宽 0.320 mm。首件装上模组、电池和背壳后测 S11，再决定 C310/C311 的调谐值。U101、U105、U202、U511 的裸露焊盘采用四窗钢网。钢网应按本版工厂贴装清单开口。[嘉立创四层叠层](https://cart.jlcpcb.com/client/template/placeOrder/impedance.html) · [星坤原厂图纸](https://datasheet.lcsc.com/datasheet/pdf/6ab4574fae21ebac789092d44ed82bb5.pdf?productCode=C319148)

**供料**　11 月 30 日嘉立创中国 SMT 料库显示，U201（C699554）库存 2,649 颗，U203（C478951）库存 17,152 颗。20 板各净需 20 颗，三个电感位合计净需 60 颗。新增 U104、R210、C210 各需 20 颗。C210 的 C5448950 可在立创商城按型号核对，国内 SMT 库存以该单备料页为准。[三环 C210](https://item.szlcsc.com/6350913.html)贴装库存和整单审核以提交时的结果为准。生产须使用本次导出的 Gerber、BOM 和 CPL，旧 Y26 铜板与新版稳压器焊盘不兼容。[U201 SMT 料库](https://www.jlc-smt.com/lcsc/search?q=C699554) · [U203 SMT 料库](https://www.jlc-smt.com/lcsc/search?q=C478951) · [历史 Y26 试提记录](reports/y26-domestic-smt/订单试提记录.md)

器件引脚及外围设计依据 [ETA6003 原厂手册](https://datasheet.lcsc.com/datasheet/pdf/08ea3471edbadef961acd36bc3a0ba79.pdf?productCode=C5455585) · [SGM2551A 原厂手册](https://www.sg-micro.com/rect/assets/46f9936a-1c54-4045-952c-4e3647b9d7c5/SGM2551A_SGM2551C.pdf) · [CW2015 原厂手册](https://datasheet.lcsc.com/datasheet/pdf/79d345fcfd2ee12112c42f3bd7f90599.pdf?productCode=C881838) · [CJ74LVC1T45 原厂手册](https://datasheet.lcsc.com/datasheet/pdf/741f9b32638f5a51cb0257b1396e83f8.pdf?productCode=C52145673)。

