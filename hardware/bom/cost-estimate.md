# CORE 胸牌单板物料成本

核价日期为 2026-11-21，设计基线为 Git `0186ac6`。单板实装 98 件、51 个料号；C310、C311、印制天线与铜测试点的采购数量均为零。[逐位号 BOM](schematic-bom.csv)

## 按生产数量折算的每板成本

单位为人民币元。49 个料号按立创国际站公开美元阶梯核算；1 个停产电容按候选价占位；另 1 个 WS53 模组尚需询价。以同料号总用量选择阶梯，低于最小起订量时使用最低可购数量档的单价。小计只计上板消耗，订单的整包余料、税费、损耗、运费、PCB、焊接、挂绳及结构件均另计。折算采用 2026-11-20 中间价 1 美元＝6.7131 元。[中国外汇交易中心公布值](https://fec.mofcom.gov.cn/article/zyfw/jrfw/jrfwywzn/jrfwwh/hlfxglzy/202611/9514.html)

| 生产数量 | 板上元件，每板 | 加微雪裸屏，每台 | 再加电池 |
|---:|---|---|---|
| 1 块 | 164.83 + 模组价 | 194.12 + 模组价 | 另加电池包实价 |
| 10 块 | 149.05 + 模组价 | 178.34 + 模组价 | 另加电池包实价 |
| 100 块 | 124.22 + 模组价 | 153.51 + 模组价 | 另加电池包实价 |

国内立创商品页同时提供人民币展示价。按 49 个精确料号乘装机数量，合计 **83.76 元/板**，还需加入 C103 和 WS53 模组。页面展示价的采购阶梯未确认，因此该合计只用于对照；上表采用有明确件数的阶梯。两套来源分别合计。

原版 C103（GRM21BR71A475KA73L）已停产，核算中以 DigiKey 列出的 GRM21BR71C475KE51L 每颗 0.12 美元作为估算，各档均用同价。原理图和采购 BOM 仍列原型号。7 个精确料号在立创国际站为零库存，其公开价只能作预算，其中包括 J701 和 U201。[DigiKey 原料号与替代料](https://www.digikey.com/en/products/detail/murata-electronics/GRM21BR71A475KA73L/2546948) · [Samtec SAO 母座参考价](https://www.lcsc.com/product-detail/female-headers_samtec-ssw-103-01-f-d-003_C6236140.html)

每台另需一块微雪黑白裸屏 SKU 12561，采用公开零售价 29.29 元，在各数量档均按同价估算。电池包为带保护板、10 kΩ NTC、PH 三针的 1S 定制规格，准确型号与单价待供应商确认。[裸屏报价](https://shop.aerpu.com/product/1-54inch-e-paper/) · [整机选型](core-parts.csv)

## 逐料号明细

国内栏为目录展示的人民币单价；1、10、100 块栏为相应批量下每块板所消耗该行物料的人民币金额。合计使用未四舍五入的逐行金额。供货状态取自本次读取的国际站目录。

| 位号 | 制造商料号 | 每板用量 | 国内展示单价 | 1 块 | 10 块 | 100 块 | 价格状态 | 商品页 |
|---|---|---:|---:|---:|---:|---:|---|---|
| J701 | SSW-103-01-F-D-003 | 1 | 10.47 | 29.42 | 29.42 | 29.42 | 缺货参考价 | [国内](https://item.szlcsc.com/7181417.html) · [国际](https://www.lcsc.com/product-detail/C6236140.html) |
| U201 | TPS63021DSJR | 1 | 13.9024 | 22.27 | 19.12 | 15.11 | 缺货参考价 | [国内](https://item.szlcsc.com/203339.html) · [国际](https://www.lcsc.com/product-detail/C202140.html) |
| U101 | BQ24074RGTR | 1 | 7.85 | 14.64 | 12.76 | 10.37 | 目录现货 | [国内](https://item.szlcsc.com/55331.html) · [国际](https://www.lcsc.com/product-detail/C54313.html) |
| U202 | MAX17048G+T10 | 1 | 7.08 | 13.17 | 11.52 | 9.30 | 目录现货 | [国内](https://item.szlcsc.com/2777647.html) · [国际](https://www.lcsc.com/product-detail/C2682616.html) |
| U511 | CP2102N-A02-GQFN28R | 1 | 7.15 | 12.22 | 10.66 | 8.55 | 目录现货 | [国内](https://item.szlcsc.com/1049893.html) · [国际](https://www.lcsc.com/product-detail/C964632.html) |
| L201 | SRP5030TA-1R5M | 1 | 5.31 | 10.73 | 8.84 | 6.64 | 目录现货 | [国内](https://item.szlcsc.com/7786603.html) · [国际](https://www.lcsc.com/product-detail/C6824575.html) |
| J501 | USB4105-GF-A | 1 | 3.36 | 6.93 | 5.62 | 4.32 | 目录现货 | [国内](https://item.szlcsc.com/3542626.html) · [国际](https://www.lcsc.com/product-detail/C3020560.html) |
| SW601 | SKRHABE010 | 1 | 2.34 | 5.24 | 4.31 | 3.38 | 目录现货 | [国内](https://item.szlcsc.com/151119.html) · [国际](https://www.lcsc.com/product-detail/C139794.html) |
| U512 | TXU0202DCUR | 1 | 2.92 | 5.00 | 4.24 | 3.24 | 目录现货 | [国内](https://item.szlcsc.com/5858466.html) · [国际](https://www.lcsc.com/product-detail/C5186957.html) |
| Y301 | ABS07-32.768KHZ-7-T | 1 | 2.21 | 4.60 | 3.79 | 2.97 | 目录现货 | [国内](https://item.szlcsc.com/264088.html) · [国际](https://www.lcsc.com/product-detail/C276424.html) |
| C204, C205, C206, C306, C702 | GRM31CR71A226KE15L | 5 | 0.45 | 4.54 | 3.68 | 2.88 | 目录现货 | [国内](https://item.szlcsc.com/92793.html) · [国际](https://www.lcsc.com/product-detail/C91604.html) |
| U701 | TPS2553DBVR | 1 | 1.89 | 3.77 | 3.13 | 2.30 | 目录现货 | [国内](https://item.szlcsc.com/56292.html) · [国际](https://www.lcsc.com/product-detail/C55266.html) |
| J401 | FH12-24S-0.5SH(55) | 1 | 2.36 | 3.47 | 3.13 | 2.79 | 目录现货 | [国内](https://item.szlcsc.com/203289.html) · [国际](https://www.lcsc.com/product-detail/C202112.html) |
| C102, C202, C203, C305 | GRM21BR71A106KE51L | 4 | 0.3779 | 3.06 | 3.06 | 2.16 | 目录现货 | [国内](https://item.szlcsc.com/87214.html) · [国际](https://www.lcsc.com/product-detail/C86038.html) |
| L401 | SRN4018-100M | 1 | 1.1953 | 2.55 | 2.55 | 1.99 | 目录现货 | [国内](https://item.szlcsc.com/515965.html) · [国际](https://www.lcsc.com/product-detail/C503307.html) |
| C402, C405, C406, C407, C409, C410, C411, C412 | GRM21BR71H105KA12L | 8 | 0.1504 | 2.38 | 2.38 | 1.66 | 目录现货 | [国内](https://item.szlcsc.com/78210.html) · [国际](https://www.lcsc.com/product-detail/C77083.html) |
| SW201 | SSSS810701 | 1 | 1.4697 | 2.27 | 2.27 | 1.82 | 目录现货 | [国内](https://item.szlcsc.com/98641.html) · [国际](https://www.lcsc.com/product-detail/C97433.html) |
| J101 | S3B-PH-SM4-TB(LF)(SN) | 1 | 0.8929 | 1.79 | 1.79 | 1.45 | 目录现货 | [国内](https://item.szlcsc.com/255472.html) · [国际](https://www.lcsc.com/product-detail/C265101.html) |
| U702 | SN74LVC2G66DCUR | 1 | 1.5384 | 1.77 | 1.77 | 1.74 | 缺货参考价 | [国内](https://item.szlcsc.com/193367.html) · [国际](https://www.lcsc.com/product-detail/C181970.html) |
| U402 | SN74LVC244APWR | 1 | 0.7854 | 1.77 | 1.77 | 1.35 | 目录现货 | [国内](https://item.szlcsc.com/8145.html) · [国际](https://www.lcsc.com/product-detail/C7668.html) |
| Q401 | Si1308EDL-T1-GE3 | 1 | 0.7077 | 1.76 | 1.76 | 1.39 | 目录现货 | [国内](https://item.szlcsc.com/475518.html) · [国际](https://www.lcsc.com/product-detail/C469327.html) |
| J702 | SM04B-SRSS-TB(LF)(SN) | 1 | 0.7777 | 1.45 | 1.45 | 1.18 | 目录现货 | [国内](https://item.szlcsc.com/171784.html) · [国际](https://www.lcsc.com/product-detail/C160404.html) |
| SW301, SW602, SW603 | SKRPACE010 | 3 | 0.2025 | 1.35 | 1.35 | 0.97 | 目录现货 | [国内](https://item.szlcsc.com/151122.html) · [国际](https://www.lcsc.com/product-detail/C139797.html) |
| D601 | 19-137/R6GHBHC-A01/2T | 1 | 0.8389 | 1.31 | 1.31 | 1.04 | 目录现货 | [国内](https://item.szlcsc.com/3232218.html) · [国际](https://www.lcsc.com/product-detail/C2922369.html) |
| D401, D402, D403 | MBR0530T1G | 3 | 0.1899 | 1.19 | 1.19 | 0.82 | 目录现货 | [国内](https://item.szlcsc.com/83201.html) · [国际](https://www.lcsc.com/product-detail/C82046.html) |
| C403, C404 | GRM31CR71H475KA12L | 2 | 0.3005 | 1.13 | 1.13 | 0.83 | 目录现货 | [国内](https://item.szlcsc.com/78223.html) · [国际](https://www.lcsc.com/product-detail/C77096.html) |
| D501 | USBLC6-2SC6 | 1 | 0.4766 | 1.06 | 1.06 | 0.81 | 目录现货 | [国内](https://item.szlcsc.com/7996.html) · [国际](https://www.lcsc.com/product-detail/C7519.html) |
| U401 | TPS22919DCKR | 1 | 0.3818 | 0.86 | 0.86 | 0.68 | 目录现货 | [国内](https://item.szlcsc.com/2241843.html) · [国际](https://www.lcsc.com/product-detail/C2149796.html) |
| C103 | GRM21BR71A475KA73L | 1 | — | 0.81 | 0.81 | 0.81 | 原型号停产；按候选 GRM21BR71C475KE51L 展示价估算 | [停产及替代参考](https://www.digikey.com/en/products/detail/murata-electronics/GRM21BR71A475KA73L/2546948) |
| C101, C420, C421, C511 | CL10A105KA8NNNC | 4 | 0.0987 | 0.79 | 0.79 | 0.79 | 目录现货 | [国内](https://item.szlcsc.com/6132.html) · [国际](https://www.lcsc.com/product-detail/C5673.html) |
| C201, C207, C303, C304, C422, C513, C514, C515, C701, C703 | CC0603KRX7R9BB104 | 10 | 0.0162 | 0.38 | 0.38 | 0.30 | 缺货参考价 | [国内](https://item.szlcsc.com/15331.html) · [国际](https://www.lcsc.com/product-detail/C14663.html) |
| C301, C302 | GRM1885C1H100JA01D | 2 | 0.046 | 0.22 | 0.22 | 0.22 | 目录现货 | [国内](https://item.szlcsc.com/85668.html) · [国际](https://www.lcsc.com/product-detail/C84498.html) |
| C512 | GRM188R61A475KE15D | 1 | 0.0895 | 0.21 | 0.21 | 0.21 | 目录现货 | [国内](https://item.szlcsc.com/72741.html) · [国际](https://www.lcsc.com/product-detail/C71633.html) |
| R402 | RC1206FR-073RL | 1 | 0.073 | 0.13 | 0.13 | 0.13 | 目录现货 | [国内](https://item.szlcsc.com/148595.html) · [国际](https://www.lcsc.com/product-detail/C137279.html) |
| Q101 | 2N7002,215 | 1 | 0.0539 | 0.11 | 0.11 | 0.11 | 目录现货 | [国内](https://item.szlcsc.com/66260.html) · [国际](https://www.lcsc.com/product-detail/C65189.html) |
| R102, R203, R301, R302, R303, R401, R703, R706, R707 | 0603WAF1002T5E | 9 | 0.0058 | 0.10 | 0.10 | 0.10 | 目录现货 | [国内](https://item.szlcsc.com/26547.html) · [国际](https://www.lcsc.com/product-detail/C25804.html) |
| R201, R403, R701 | 0603WAF1003T5E | 3 | 0.0088 | 0.06 | 0.06 | 0.06 | 目录现货 | [国内](https://item.szlcsc.com/26546.html) · [国际](https://www.lcsc.com/product-detail/C25803.html) |
| R704, R705 | RC0603FR-074K7L | 2 | 0.0087 | 0.04 | 0.04 | 0.04 | 目录现货 | [国内](https://item.szlcsc.com/100996.html) · [国际](https://www.lcsc.com/product-detail/C99782.html) |
| R202 | RC0603FR-071RL | 1 | 0.0237 | 0.04 | 0.04 | 0.04 | 缺货参考价 | [国内](https://item.szlcsc.com/113537.html) · [国际](https://www.lcsc.com/product-detail/C112305.html) |
| R101, R404, R405 | 0603WAF4702T5E | 3 | 0.0047 | 0.03 | 0.03 | 0.03 | 缺货参考价 | [国内](https://item.szlcsc.com/26562.html) · [国际](https://www.lcsc.com/product-detail/C25819.html) |
| R104 | RC0603FR-074K42L | 1 | 0.0229 | 0.03 | 0.03 | 0.03 | 目录现货 | [国内](https://item.szlcsc.com/490719.html) · [国际](https://www.lcsc.com/product-detail/C482858.html) |
| R602, R603 | RC0603FR-07330RL | 2 | 0.0065 | 0.03 | 0.03 | 0.03 | 目录现货 | [国内](https://item.szlcsc.com/107096.html) · [国际](https://www.lcsc.com/product-detail/C105881.html) |
| R513 | RC0603FR-071KL | 1 | 0.0098 | 0.02 | 0.02 | 0.02 | 目录现货 | [国内](https://item.szlcsc.com/23274.html) · [国际](https://www.lcsc.com/product-detail/C22548.html) |
| R501, R502 | RC0603FR-075K1L | 2 | 0.0047 | 0.02 | 0.02 | 0.02 | 目录现货 | [国内](https://item.szlcsc.com/106795.html) · [国际](https://www.lcsc.com/product-detail/C105580.html) |
| R601 | RC0603FR-07680RL | 1 | 0.0088 | 0.02 | 0.02 | 0.02 | 目录现货 | [国内](https://item.szlcsc.com/113542.html) · [国际](https://www.lcsc.com/product-detail/C112310.html) |
| R511 | RC0603FR-0722K1L | 1 | 0.0111 | 0.02 | 0.02 | 0.02 | 目录现货 | [国内](https://item.szlcsc.com/149084.html) · [国际](https://www.lcsc.com/product-detail/C137768.html) |
| R103 | RC0603FR-074K12L | 1 | 0.0128 | 0.02 | 0.02 | 0.02 | 缺货参考价 | [国内](https://item.szlcsc.com/177133.html) · [国际](https://www.lcsc.com/product-detail/C165750.html) |
| R512 | RC0603FR-0747K5L | 1 | 0.0109 | 0.02 | 0.02 | 0.02 | 目录现货 | [国内](https://item.szlcsc.com/149031.html) · [国际](https://www.lcsc.com/product-detail/C137715.html) |
| R310 | RC0402JR-070RL | 1 | 0.0067 | 0.02 | 0.02 | 0.02 | 目录现货 | [国内](https://item.szlcsc.com/61537.html) · [国际](https://www.lcsc.com/product-detail/C60485.html) |
| R702 | RC0603FR-07133KL | 1 | 0.008 | 0.01 | 0.01 | 0.01 | 目录现货 | [国内](https://item.szlcsc.com/262203.html) · [国际](https://www.lcsc.com/product-detail/C273788.html) |
| U301 | BL-M353233XT1 | 1 | — | 待询价 | 待询价 | 待询价 | 待询价 | [LB-LINK](https://www.lb-link.com/Empower-Smart-Doorbell-Manufacturers-LB-LINK-BL-M353233XT1-Solves-Core-Challenges-of-HD-Long-Battery-Life-Outdoor-Adaptation-id41991565.html) |
