# hispark_badge 板级驱动

对应当前 20 块国产器件方案，模组 BL-M353233XT1，面板为 Waveshare 1.54 英寸黑白 V2。接线依据主工程 `hardware/design/reports/domestic-pilot/netlist.xml` 的 U301 和 `hardware/core/module-pinmap.csv`。这里使用 SDK 命名的引脚枚举，例如 MIO_11 的 `S_MGPIO11` 实际枚举值是 39；禁止把模组焊盘号直接传给 GPIO。固定为低的启动绑带 MIO_14、MIO_15 保持专用。

| 部件 | U301 引脚和接口 | 固件行为与实板检查 |
| --- | --- | --- |
| 电子纸 SSD1681 | 19/AIO5 供电；17/MIO3 CLK、18/MIO4 DIN、8/MIO10 CS、6/MIO12 DC、7/MIO13 RESET、5/MIO11 BUSY | 4 线硬件 SPI0（8 MHz、模式 0）、上电和硬复位、OTP 温度波形、两块 RAM、整屏触发、深睡断电。BUSY 高时等待，刷新必须看到 BUSY 拉高再释放。超时关电。用逻辑分析仪核对命令、时序、方向与黑白。 |
| 五向摇杆、A/B | 上14/MIO0、下15/MIO1、左16/MIO2、右41/MIO5、中21/MIO6、A39/AIO3、B40/AIO4 | 低有效，连续三次一致采样后只报告一次按下。按序看日志掩码 01/02/04/08/10/20/40；长按、松开重按、组合键分别测。 |
| D601 共阳 RGB | 27/MIO17 红、28/MIO18 绿、29/MIO19 蓝 | 拉低点亮，空闲熄灭。依次发 AT+BDRED、AT+BDGREEN、AT+BDBLUE 核对颜色。 |
| U202 CW2015 | 4/MIO8 SCL、11/MIO9 SDA，I²C1 模式 3、100 kHz。34/MIO16 ALRT# | 从睡眠唤醒；读电压、SOC、配置标志、低电量告警并清除锁存。发 AT+BDBAT，用万用表核对毫伏读数。SOC 需用实际电芯曲线校准；驱动不写未知曲线。 |
| 选装 SAO／四针 I²C | 30/MIO20 ACC_EN、32/MIO7 FAULT#、26/MIO21 IO1、23/MIO22 IO2，复用 I²C1 | 默认断电，GPIO 高阻；过流关断。已装配附件的板可用 AT+BDACCON／AT+BDACCOFF／AT+BDSAO。读写支持 `board_ext_transfer` 和 `board_sao_drive`。20 板该区留空。 |
| USB 串口和复位 | 37/UART_L0_TXD，38/UART_L0_RXD；CH9102F、DTR/RTS 复位为硬件电路 | 使用独立板型的 L0 串口配置，115200、8N1。关闭 SDK 默认 HSO H0 和 NV 串口重映射，避免占用 RGB 或覆盖 USB 串口。发 AT+BDCARD 查看名片和点阵。用数据线核对枚举、下载、复位、复位后日志。硬开关、充电、稳压和 RTC 晶体按电路工作。 |

上电后默认请求名片。A 搜索、邀请或接受，B 婉拒或取消并关闭附件。右拨开放接收或切换候选，左拨看对方名片，中键或上拨看自己的，下拨读电量。白屏和黑屏诊断使用 AT+BDWHITE 和 AT+BDBLACK。两板流程见[工作坊说明](../../README.md#两块胸牌互换名片)。按键和 AT 更新待显示页，刷新中的画面使用独立快照。屏幕常显时断开面板电源，按键日志和灯效继续响应。首件先测待机和刷屏供电，再测排线方向、温度范围和刷新耗时。

显示驱动使用 OTP 整刷和微雪 V2 局刷波形，等待 BUSY 拉高再释放。桌面测试使用伪 GPIO/I²C 与 BUSY，已覆盖命令传输、每平面 5000 字节、卡高／卡低、去抖、超时和计量换算。编译链接与固件包校验不能证明模组 SDK 兼容性或硬件工作正常。首件记录应填写样板编号、面板批次、固件摘要、七键、电量、两板无线结果和示波器截图。

[微雪面板数据手册 §4.2](https://files.waveshare.com/upload/e/e5/1.54inch_e-paper_V2_Datasheet.pdf) · [微雪整刷建议](https://www.waveshare.com/wiki/1.54inch_e-Paper_Module_Manual) · [赛微 CW2015 寄存器手册](https://datasheet.lcsc.com/datasheet/pdf/79d345fcfd2ee12112c42f3bd7f90599.pdf?productCode=C881838)

## PH3 屏幕方向

正面挂孔朝上、USB-C 朝下时，名片左上角应显示 HiSpark，右下角应显示像素图标。全刷、局刷都按从下到上的行序发送，行内字节和位序保持从左到右。逻辑像素 `(x, y)` 对应发送流中的 `(x, 199 - y)`。预览、原始位图和星闪传输保持原方向。验收时先看上电名片，再用 `AT+BDPEER` 查看已收到的对端名片。

## PH3 局部刷新

**单板验收**　串口 115200、8N1、无流控，命令以 CR+LF 结束。上电等到 `[epd] refresh complete mode=full`。每步等前一次刷新完成再继续。串口 OK 只表示命令入队。

1. 发 `AT+BDPART`，在名片右上角显示黑方块。检查日志 `mode=partial x=168 y=8 w=16 h=16 partial_count=1`。检查 HiSpark 文字从左向右正读，方块位于右上角。用逻辑分析仪可核对 0x44 参数为 0x15、0x16（第 21、22 字节列）。观察窗口外是否闪烁、偏移或留下残影。
2. 再发一次相同命令，画面不变，预期不会上电刷屏。发 `AT+BDSHOW` 恢复本机名片，黑方块应局部擦除。
3. 交替显示、擦除方块，累计 5 次局刷。驱动会在整刷间隔允许时用最新画面整刷一次，日志应为 `mode=full`、`partial_count=0`。可用 `AT+BDFULL` 单独请求一次整刷当前画面，该命令不负责移除方块。
4. 记录从命令入队到显示完成的时间、面板批次、环境温度和窗口外残影。用逻辑分析仪核对 TP409 的 BUSY 高、低两个边沿，完成后确认 TP403 断电。主机模拟不验证实际光学效果和时序。

**策略**　同一画面自动跳过。正常翻页比较新旧图像，横向按 8 像素对齐变化矩形。局刷间隔暂取 2 秒，从前一次刷新完成算起。首帧、黑白诊断页、变化矩形超过全屏 75%、强制整刷和连续 5 次局刷后的清理使用整刷。两次整刷至少相隔 180 秒，等待中保留最新内容。BUSY 超时立即断电并丢弃底图有效标记，再次请求需等 180 秒并整刷。以上间隔、面积和次数为 PH3 试用参数，待结合实屏调整。

**开发接口**　在面板任务中先调用 `epd_request` 选择页面，再用 `epd_patch(x, y, width, height, pixels, length)` 合成任意矩形。左上角为 (0,0)，按行从高位开始，白为 1，每行占 `(width + 7) / 8` 字节。越界、空图或长度不符返回 false。成功时输入已复制，多个区域可以连续叠加，重新选页会清除临时修改。图层只影响显示，不写入星闪交换的名片。

**断电恢复**　每次局刷上电后将上次成功显示的图像写回 0x24 和 0x26 两个 RAM，再加载[微雪 V2 局刷波形](https://github.com/waveshareteam/e-Paper/blob/d28b3c4cfc78eef1c6cd6e6e3013654e449d2864/RaspberryPi_JetsonNano/c/lib/e-Paper/EPD_1in54_V2.c)，设置变化窗口，写入新像素并以 0xCF 触发。以 16×16 方块为例，恢复底图需传 10000 字节，另传 32 字节更新窗口。仍有整帧传输开销。驱动新增两张 5000 字节的静态缓冲区。

## 电子纸 BUSY 超时排查

例如 `[epd] BUSY timeout stage=REFRESH busy=0 wait=high; rail off` 表示发出刷新命令后，驱动在 10 秒内未采到 BUSY 高电平，随后主动关闭屏幕电源。`busy` 是断电前最后一次采样，`wait` 是驱动等待的电平。短脉冲可能落在两次采样之间。

| 日志中的阶段和电平 | 超时位置 | 优先检查 |
| --- | --- | --- |
| `RESET_HIGH busy=1 wait=low` | 硬复位释放后，尚未发 0x12 | C404 屏电源、TP408 复位脉冲与屏座 J401.10 |
| `SOFT_RESET busy=1 wait=low` | 发出 0x12 软件复位后 | SPI 命令是否经过 U402 到达屏座，TP409 有无回落 |
| `LOAD_OTP busy=1 wait=low` | 发出 0x22 / 0xB1 和 0x20，等待加载波形 | 核对命令、屏幕型号和供电稳定性 |
| `PARTIAL_LUT busy=1 wait=low` | 写入 0x32 局刷波形后未释放 | 查 SPI 波形数据长度 153 字节和 TP409 |
| `PARTIAL_POWER busy=1 wait=low` | 局刷 0xC0 上电后未释放 | 检查屏电源、升压支路和 TP409 |
| `REFRESH busy=0 wait=high` | 发出 0x22 / 0xC7（整刷）或 0xCF（局刷）和 0x20，未采到高电平 | 排线接触、屏端 SPI、J401.9 到 TP409 和 U301.5 的通路 |
| `REFRESH busy=1 wait=low` | 已采到高电平，未等到释放 | 同步看 TP409、屏电源及 C405、C411 的正负偏压 |

在上电前接好探头，地夹接 TP402。用 TP403 上升沿触发，抓取 TP409 和屏电源。TP404 至 TP408 在 U402 输入侧，需要时对照屏座侧信号。日志出现时驱动已执行关电，事后测到 0 V 无法判断刷新期间的供电。超时后再次请求刷新仍受 180 秒间隔限制。
