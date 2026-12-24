# 芯火胸牌工作坊

给自己做一张 200×200 的墨水屏名片，再和同桌试一次邀请、婉拒与接受。这是一个独立的 FBB 工程。解压后直接打开本目录，板型为 `hispark_badge`，FBB 芯片和构建目标分别为 `ws53`、`ws53_liteos_app`。

**第一次搭建**　[Windows、macOS 和 Linux 环境指南](docs/environment.md) · [编译脚本](tools/firmware.py)

**直接使用 FBB CLI**　新版 Windows 局域网套件可双击安装目录的 `fbb-shell.cmd`，在打开的工程终端执行 `fbb build`。其他安装方式见[准备工程专属 SDK 和直接构建](docs/environment.md#直接使用-fbb-cli)。修改 `main/card.json` 后再执行 `fbb build` 即可。

**一键安装并编译**　按[系统准备](docs/environment.md)装好依赖后，Windows 双击 `setup.cmd`，Mac 使用含 HCC 的课堂包并双击 `setup.command`，Linux 运行 `bash setup.command`。自动准备 FBB、课程 SDK 和 PH3 版 hsflash，生成名片并校验固件。默认不烧录。追加 `--check` 离线检查，`--install-flasher` 只装烧录工具。

**实板操作**　先用 `--connect 端口` 检测握手，再用 `--flash 端口` 写入已编译的整包。两个命令均启用 PH3 自动复位。共享 FBB 的备份、替换与还原见[烧录指南](docs/environment.md)。

## 学员上手

**只看名片**　修改 `main/card.json` 后运行 `uv run --python 3.12 workshop.py card`，打开 `build/card.png`。这一步只需 uv 和中文字体，uv 会按需安装 Python 和 Pillow。自选字体用 `BADGE_FONT_PATH` 指向字体文件。

**可选的交互练习**　以下浏览器模拟和完整自检需要本机 C 编译器。Windows 可用 MinGW-w64，macOS 可用命令行工具自带的 Clang，Linux 可用 GCC。编译胸牌固件和烧录可以跳过这组练习。

1. 用 AI 编程工具打开 `main/card.json`。把 `name`、`tag`、`topic` 改成自己的昵称、代号和话题。图标 `icon` 有七行，1 涂黑、0 留白。
2. 在工程根目录运行 `uv run workshop.py`，在浏览器打开终端显示的本地网址。给同桌看图三秒，再点「保存名片 PNG」。改过 JSON 后停止预览并重新启动。浏览器与固件共用同一个位图生成器。
3. 在同一页面点「邀请小林」，同桌点「模拟写入成功」。此时仍要等本人确认。第一个短码为 4821，每轮递增。60 秒无回应会超时，取消或婉拒后可重邀，同一个人只保存一张。
4. 请 AI 在 `host/index.html` 的「接受」旁加入「婉拒」按钮，沿用 `data-event="decline"`。直接刷新网页即可。在第二个终端运行 `uv run workshop.py check-lesson`，再由同桌实际点一遍。
5. 运行 `uv run workshop.py check` 可单独检查名片、交换状态机、电子纸命令、按键去抖和电量计转换。起始版刻意留给学员一个按钮；底层已实现 DECLINE 事件。

## LVGL 9.3 名片和交流状态

本机名片和状态菜单右上角显示电池估算百分比。10% 及以下反白，双横线表示读数不可用。约每 30 秒采样，数值不变时不触发刷新。电量只显示在本机，不写入交换名片或状态广播。[电量核对与校准](boards/hispark_badge/README.md#电量显示与校准)

开机显示本机名片。空闲时向下拨动摇杆进入菜单并采样电量，上下或左右移动焦点，A 或中键确认，B 取消。状态可选空闲、正在交流、求技术答疑、求合作。确认后显示在 HiSpark 右侧并申请星闪广播。默认不分享，选“停止分享”或断电清除，45 分钟自动到期。状态公开，不含名片。名片交换仍须双方操作，传输原始 5000 字节图。

在名片页向上拨看“附近的人”，上下或左右翻页，B 或中键返回。页面底部“我”后是本机短编号。列表每页 5 人，12 秒未收到广播则移除，60 秒无操作返回。电子纸仍受整刷保护，密集翻页会合并，显示可能滞后。详见[协议、兼容范围和双板验收](docs/presence.md)。

| 串口命令 | 界面动作 |
| --- | --- |
| `AT+BDUIMENU` | 打开菜单 |
| `AT+BDUIUP`、`AT+BDUIDOWN` | 移动焦点，首尾循环 |
| `AT+BDUIOK`、`AT+BDUIBACK` | 确认或取消 |
| `AT+BDNEAR` | 打开附近列表，用 BDUIUP、BDUIDOWN 翻页 |
| `AT+BDUICLEAR` | 停止分享并恢复初始名片 |
| `AT+BDBAT` | 立即采样，在串口查看毫伏、电量、配置标志及告警。保留当前页面 |
| `AT+BDEPD` | 查看物理刷新排队和计数 |
| `AT+BDBURST`、`AT+BDSTOP` | 开启一次短时连刷或提前结束。需已有底图且冷却结束，详见[操作步骤](boards/hispark_badge/README.md#手动短时连刷) |

`[ui]` 表示内存绘制已提交，`[epd] refresh complete` 表示屏幕完成刷新。快拨有下一张不同页面排队时，自动用标准表连刷。停止操作后关电。清屏候选和短脉冲默认关闭。小范围局刷，大面积自动全幅差分。局刷 4 次或累计 32,000 像素后停手 3 秒安排清屏，5 次或累计 40,000 像素后下一帧必须整刷，详见[刷新规则](boards/hispark_badge/README.md#ph3-局部刷新)。

`uv run workshop.py check` 运行真实 LVGL I1 渲染测试，在 `build/ui-preview.png` 输出名片、菜单、焦点移动和确认结果。主机只验证渲染及模拟接口。LVGL 和 WS53 面板任务共用一个线程，在 UI 操作时调用 `lv_refr_now`，不启动动画或独立的周期刷新任务。

[快速波形对照试验](boards/hispark_badge/README.md#快速波形对照试验)仅供实验样板使用。常规课程不需要输入波形试验命令。

## 编译目标固件

先按[三平台搭建指南](docs/environment.md)用官方脚本一键安装 FBB，再用 `fbb sdk install` 指定课程分支。脚本会安装 uv、Python、FBB 和构建依赖。请另备 Git LFS 和对应平台的工具链。工程锁定 SDK 提交 `3602c850a69e67a7670db00e91223da47622e2df`，`FBB_SDK_DIR` 指向 SDK Git 检出目录的 `src`。

在当前目录执行。脚本按提交导出 SDK 私有副本，应用板型的 UART、SPI 配置，调用 `fbb build ws53_liteos_app -j8`，最后校验分区和应用摘要。每个工作坊独立使用自己的 `build/` 和 `output/`，不要分发开发私钥和构建缓存。

```sh
uv run --no-project --python 3.12 tools/firmware.py
```

固件包在 `output/ws53/fwpkg/pack_all_core/ws53_liteos_app/ws53_liteos_app_all_in_one.fwpkg`。脚本核对包头、长度、应用分区及应用正文摘要。默认 SDK 使用 SignSuite=4 摘要封装。课堂源码、主机预览和目标构建均可独立于 CAD 仓库使用。真机烧录和上电结果请按[板级驱动与首件记录](boards/hispark_badge/README.md)核对。

## 两块胸牌互换名片

两块板使用同一套程序。在两份工程的 `main/card.json` 分别填入甲、乙的名片并各编译一次，交换后就能从屏幕上辨认出对方。两块都刷同一个预编译包时，会得到相同的示例图。课前用 USB 串口（115200、8N1）在两块板上分别发 `AT+BDSTATE`，确认进入 `idle`，并记下各自不同的本机地址。

1. **乙把摇杆向右拨一次。** 蓝灯常亮，开放接收 60 秒。甲按 A，搜索约 2 秒。只有乙时，甲自动连接。有多个候选时，串口显示所选地址，向右切换，选中乙后按 A 发邀请。
2. **甲乙核对邀请。** 连接时蓝灯会短暂熄灭。进入待确认后，两块板每 3.6 秒闪四次。各自从长停顿后开始看，颜色顺序应相同，允许重复，无需同步起闪。也可以用 `AT+BDSTATE` 核对双方的四位短码。核对后乙按 A 接受或按 B 婉拒，甲按 B 可取消。60 秒无人回应，邀请失效。配对、发现属性及收到写响应均不会代替按键确认。
3. **接受后互传名片。** 两端传完各自的 5000 字节并核对校验值后，串口打印收到的对方地址，绿灯亮约 2 秒。对方名片排入墨水屏刷新队列。小范围变化自动局刷，普通整刷完成后至少 5 秒才可再次整刷，等待期间以最后一次翻页为准。向左查看最近一张对方名片，**按 B 或摇杆中键返回自己的名片**，再次向左仍可查看。交换进行中，B 优先用于婉拒或取消。
4. **换角色再试。** 婉拒、超时或传到一半断开时，原有名片保留。回到 `idle` 后，甲开放接收，由乙发起新邀请。每块板在 RAM 中保留最近一次收齐的对方名片，重启清空。

蓝灯灭后一直不闪时，先查两边串口。若甲长时间停在 `mtu` 或 `discover`，乙停在 `server` 且没有 `invitation: check code`，请更新发起方固件。互换角色时两块都要更新。若双方已进入 `client`、`server` 且乙打印了邀请提示，等待确认时 `offset=0` 属于正常现象。若仍缺色或不亮，按 B 退出后做 [D601 分色自检](boards/hispark_badge/README.md#d601-红蓝互换绿色不亮)。

| 串口命令 | 用途 |
| --- | --- |
| `AT+BDLISTEN` / `AT+BDINVITE` | 开放接收 / 搜索或邀请所选胸牌 |
| `AT+BDNEXT` / `AT+BDSTATE` | 切换候选 / 查看本机、对端、邀请号短码和传输位置 |
| `AT+BDACCEPT` / `AT+BDCANCEL` | 接受 / 婉拒或取消当前邀请 |
| `AT+BDPEER` / `AT+BDSHOW` | 看最近收到的名片 / 看自己的名片 |
| `AT+BDPART` / `AT+BDFULL` | 在当前页右上角画 16×16 黑方块 / 请求整刷当前画面 |

[单板局刷验收及绘图接口](boards/hispark_badge/README.md#ph3-局部刷新)。上电首刷完成后发 `AT+BDPART`，看到方块和 `mode=partial` 后发 `AT+BDSHOW` 恢复名片。普通模式断电后至少等 300 ms，连续 5 次局刷或累计覆盖一屏后排队整刷。用 `AT+BDEPD` 查看队列、等待时间和错误计数。`AT+BDMULTI` 演示双窗口，`AT+BDFAST` 用全幅差分恢复名片。

### 名片怎样到达同桌的屏幕

状态广播和名片接收分时使用同一广播句柄。仅名片接收开放连接并携带工作坊标记。连接和配对完成后，发起方协商 SSAP MTU，先按私有 128 位服务 UUID 确定句柄范围，再在范围内匹配读写属性 UUID。接收方用自己的按键决定是否允许传图。双方在同一条连接上交替写、读，按照邀请号和偏移核对 40 块数据，每块最多 128 字节，末块 8 字节。协议版本、帧长度、偏移或整图 CRC32 不符就终止本次交换。

发起方收齐后在最后一笔写请求中带上两张图的 CRC32。接收方复核并提交写响应后保存本地副本，发起方收到该响应后保存。如果恰在最后的响应途中掉线，接收方可能已经保存，发起方会保留上一张。重新邀请并完成一轮即可让两端一致。短码和灯色用来当面认人。

### 首件验收

两台串口分别记录本机地址、邀请短码、收到的对端地址和结果。依次试接受、婉拒、掉电中断和换角色重试，核对两块墨水屏最终显示的是对方的个性化名片。主机 `uv run workshop.py check` 会运行两个固件状态机实例，覆盖这些交互和异常路径。

**PH3 双板实测（WS53 SDK `3602c850a69e`）**。注册的 SSAP 客户端编号为 1，实际 MTU、发现、读写回调的编号均为 0。单属性读确认也出现过句柄为 0、类型为 10 的情况。固件仅在单客户端下兼容编号 0，缺省读句柄由同一连接上唯一的在途读请求关联，仍检查服务和属性 UUID、邀请号、偏移、长度及 CRC。服务端请求和写确认仍要求句柄一致。

两块示例板通过串口触发真实星闪收发。一轮接收方婉拒，双方回到待机，原有状态分享恢复。换向后接受一次，约 3.37 秒后两端均报告 `received 5000 bytes, CRC OK`，`AT+BDSTATE` 均显示 `idle` 和对端的 `saved` 地址。计时从接受到传输完成，不含屏幕刷新。

更换灯珠正常的接收板后，现场确认两端闪灯顺序一致，按实体 A 键接受，两端再次各收齐 5000 字节并通过 CRC 校验。新板用旧固件能接收，主动邀请却停在 `mtu`。只更新应用分区后，新板主动邀请成功，双方短码一致，主动取消后均返回待机。该方向只测到取消。两板均用同一示例图，个性化画面互换和传输中掉电仍待实板复核。

## 从哪里读代码

| 文件 | 用途 |
| --- | --- |
| `fbb-project.toml`、`main/CMakeLists.txt` | FBB 目标、编译单元和位图生成 |
| `main/card.json`、`tools/card_image.py` | 名片内容和单色布局。白像素为 1，逐行 MSB 在前，共 5000 字节 |
| `host/exchange.c` | 浏览器练习的邀请状态机，仅在电脑上编译 |
| `radio/presence.c` | SLE 设备公开信息和 WS53 编解码 |
| `radio/radio.c`、`radio/radio_sdk.c` | 固件交互、超时与 WS53 SLE / SSAP 回调 |
| `radio/card_transfer.c` | 两端共用的邀请帧、分块收发和整图校验 |
| `main/app.c` | LiteOS 入口、板级和星闪 AT 命令 |
| `main/panel_task.c` | 轮询按键与状态机，消费 AT 信箱，调度显示和电量采样 |
| `boards/board_io.h`、`boards/hispark_badge/io.c` | 模组 GPIO、硬件 SPI0、I²C1、RGB 与附件接口 |
| `drivers/` | SSD1681 刷屏、按键去抖和 CW2015 电量计 |
| `host/`、`workshop.py` | 浏览器双人演练，程序只监听本机回环地址 |
| `ui/`、`tools/ui_assets.py` | LVGL 中文标签、选择焦点、I1 名片与分块直写 |
| [LVGL 离线源码](third_party/lvgl/README.md) | 固定上游提交、许可和校验摘要 |
| `tests/` | 模拟 SPI、I²C 和双板星闪，在电脑上验证协议与驱动 |

## 生成接口文档

在本目录运行 `doxygen Doxyfile`，打开 `build/doxygen/html/index.html`。从[开发指南源文件](docs/overview.dox)进入七组接口，按任务查看参数、返回值、状态转换和源码。文档生成独立于固件编译，无需安装 WS53 SDK。配置见 [Doxyfile](Doxyfile)，不扫描构建目录、厂商 SDK 和测试桩。

维护接口时，在头文件写明调用上下文、数据所有权、单位和失败行为。驱动测试使用 `boards/board_io.h` 替代真实 GPIO。星闪测试将 `radio/radio.c` 编译成两份独立实例，使用模拟 SDK 收发。修改目录时同步更新 `main/CMakeLists.txt` 和 `workshop.py`。

## 素材

`host/core-face.svg` 来自 HiSpark-Badge 项目的 CORE 胸牌工程图。HiSpark、HiSilicon 标识归相关权利人所有。项目包不包含第三方 SDK、编译器、字体或私钥。标准阅读见 [OpenSparkLink 星闪标准](https://docs.opensparklink.com/sparklink-standards-myst/)。
