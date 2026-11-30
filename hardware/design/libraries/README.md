# 项目器件库

Badge.kicad_sym 和 Badge.pretty 通过工程自己的 sym-lib-table、fp-lib-table 加载。BL-M353233XT1 使用模组手册顶视图，1 脚位于左上，沿左边向下递增。44 个半孔，间距 0.90 mm，主板焊盘长 1.75 mm、宽 0.60 mm。J401 及 AE301 使用 KiCad 随附的 Hirose 和 Texas 天线封装。

J501 使用 HRO 专用封装，沿用已有 USB 2.0 同脚号符号。U201 使用项目内 TPS631000 符号与标准 DRL-8 焊盘，L201 按村田推荐图绘制。[引脚与焊盘核对](../first-article.md)

Alps SKRHABE010 使用原厂电路图的 1=A、4=B、3=C、6=D、2=中心、5=公共端。板上旋转 −45° 对应 A 上、B 右、C 左、D 下。机械焊脚不接 GPIO。SKRPACE010 的 1/2 与 3/4 分别是内部同组。Everlight 19-137 的 4 为共阳，1/2/3 分别为红、绿、蓝阴极。[Alps 五向开关](https://tech.alpsalpine.com/e/products/detail/SKRHABE010/) · [Everlight 外形和端子图](https://en.everlight.com/wp-content/plugins/ItemRelationship/product_files/pdf/19-137-R6GHBHC-A01-2T.pdf)

其余项目专用焊盘以核心 BOM 的精确订货号、配套封装图及立创 EDA 封装数据核对。量产前还须确认首件方向标识、散热焊盘钢网分窗、摇杆定位柱与线束插合方向。

Q511 采用 Nexperia BSS138PS,115，SOT363 六焊盘。A 单元 G/S/D 对应 2/1/6，B 单元对应 5/4/3，符号采用 KiCad 通用 NMOS 图形。两个单元共用一只封装。[原厂引脚表及顶视图](https://assets.nexperia.com/documents/data-sheet/BSS138PS.pdf)
