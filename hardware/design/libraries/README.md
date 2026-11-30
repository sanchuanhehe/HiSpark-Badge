# 项目器件库

国产版器件使用本工程库中的 ETA6003、SGM66051、CW2015、CH9102F 和星坤 Type-C 等封装。U201 的 TSOT-23-6 焊盘采用圣邦推荐尺寸，U203 的 TMI3408 采用 KiCad 标准 SOT-23-5。U104 南京微盟 ME432AXG 使用项目封装，单边焊盘为 2（A），另一侧为 1（REF）和 3（K）。三个焊盘均为 1.15 × 0.70 mm，双脚间距 1.90 mm，两侧中心距 2.50 mm。1 脚和 3 脚在本板短接。[原厂脚位图，第 3 页](https://atta.szlcsc.com/upload/public/pdf/source/20200225/C487903_E3295F2FC1DF641782268EA2BE52212C.pdf) · [立创器件封装](https://lceda.cn/api/products/C487903/components)

本版 U105 使用圣邦 SOIC-8EP 封装。引脚 1–8 对应 GND、SS、ENUV、IN、OUT、nFLT、ILIM、OVP，裸露地焊盘编号 9。外围焊盘 1.91 × 0.61 mm、排距 5.56 mm、节距 1.27 mm，中心地焊盘 2.33 × 3.22 mm，钢网分四窗。Q102 为 CJ2305，SOT-23 的 1、2、3 脚为 G、S、D。[圣邦封装图第 15 页](https://www.sg-micro.com/rect/assets/08c56d27-c023-498c-abca-bdb5a3e4af99/SGM2531_SGM2531A.pdf) · [长晶引脚图](https://datasheet.lcsc.com/lcsc/Changjiang-Electronics-Tech-CJ-CJ2305_C8549.pdf)

## Y26 器件库记录


Badge.kicad_sym 和 Badge.pretty 通过工程自己的 sym-lib-table、fp-lib-table 加载。BL-M353233XT1 使用模组手册顶视图，1 脚位于左上，沿左边向下递增。44 个半孔，间距 0.90 mm，主板焊盘长 1.75 mm、宽 0.60 mm。J401 及 AE301 使用 KiCad 随附的 Hirose 和 Texas 天线封装。

J501 使用 HRO 专用封装，沿用已有 USB 2.0 同脚号符号。U201 使用项目内 TPS631000 符号与标准 DRL-8 焊盘，L201 按村田推荐图绘制。[引脚与焊盘核对](../first-article.md)

Alps SKRHABE010 使用原厂电路图的 1=A、4=B、3=C、6=D、2=中心、5=公共端。板上旋转 −45° 对应 A 上、B 右、C 左、D 下。机械焊脚不接 GPIO。SKRPACE010 的 1/2 与 3/4 分别是内部同组。Everlight 19-137 的 4 为共阳，1/2/3 分别为红、绿、蓝阴极。[Alps 五向开关](https://tech.alpsalpine.com/e/products/detail/SKRHABE010/) · [Everlight 外形和端子图](https://en.everlight.com/wp-content/plugins/ItemRelationship/product_files/pdf/19-137-R6GHBHC-A01-2T.pdf)

其余项目专用焊盘以核心 BOM 的精确订货号、配套封装图及立创 EDA 封装数据核对。量产前还须确认首件方向标识、散热焊盘钢网分窗、摇杆定位柱与线束插合方向。

Q511 采用 Nexperia BSS138PS,115，SOT363 六焊盘。A 单元 G/S/D 对应 2/1/6，B 单元对应 5/4/3，符号采用 KiCad 通用 NMOS 图形。两个单元共用一只封装。[原厂引脚表及顶视图](https://assets.nexperia.com/documents/data-sheet/BSS138PS.pdf)
