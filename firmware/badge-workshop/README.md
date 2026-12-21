# 芯火胸牌工作坊

给自己做一张 200×200 的墨水屏名片，再和同桌试一次邀请、婉拒与接受。这是一个独立的 FBB 工程。解压后直接打开本目录，板型为 `hispark_badge`，FBB 芯片和构建目标分别为 `ws53`、`ws53_liteos_app`。

## 学员上手

准备 uv、Python 3.11+、系统 C 编译器和中文字体。macOS 可使用命令行工具自带的 Clang；Linux 可使用 GCC 与 Noto Sans CJK。自选字体用 `BADGE_FONT_PATH` 指向一个字体文件。首次运行时 uv 会安装 Pillow 11.3.0，讲师应在课前预热。

1. 用 AI 编程工具打开 `main/card.json`。把 `name`、`tag`、`topic` 改成自己的昵称、代号和话题。图标 `icon` 有七行，1 涂黑、0 留白。
2. 在工程根目录运行 `uv run workshop.py`，在浏览器打开终端显示的本地网址。给同桌看图三秒，再点「保存名片 PNG」。改过 JSON 后停止预览并重新启动。浏览器与固件共用同一个位图生成器。
3. 在同一页面点「邀请小林」，同桌点「模拟写入成功」。此时仍要等本人确认。第一个短码为 4821，每轮递增。60 秒无回应会超时，取消或婉拒后可重邀，同一个人只保存一张。
4. 请 AI 在 `host/index.html` 的「接受」旁加入「婉拒」按钮，沿用 `data-event="decline"`。直接刷新网页即可。在第二个终端运行 `uv run workshop.py check-lesson`，再由同桌实际点一遍。
5. 运行 `uv run workshop.py check` 可单独检查名片、交换状态机、电子纸命令、按键去抖和电量计转换。起始版刻意留给学员一个按钮；底层已实现 DECLINE 事件。

## LVGL 9.3 名片和交流状态

开机显示本机名片。空闲时向下拨动摇杆进入菜单并采样电量，上下或左右移动焦点，A 或中键确认，B 取消。状态可选空闲、正在交流、求技术答疑、求合作。确认后显示在 HiSpark 右侧并申请星闪广播。默认不分享，选“停止分享”或断电清除，45 分钟自动到期。状态公开，不含名片。名片交换仍须双方操作，传输原始 5000 字节图。

在名片页向上拨看“附近的人”，上下或左右翻页，B 或中键返回。页面底部“我”后是本机短编号。列表每页 5 人，12 秒未收到广播则移除，60 秒无操作返回。电子纸仍受整刷保护，密集翻页会合并，显示可能滞后。详见[协议、兼容范围和双板验收](docs/presence.md)。

| 串口命令 | 界面动作 |
| --- | --- |
| `AT+BDUIMENU` | 打开菜单 |
| `AT+BDUIUP`、`AT+BDUIDOWN` | 移动焦点，首尾循环 |
| `AT+BDUIOK`、`AT+BDUIBACK` | 确认或取消 |
| `AT+BDNEAR` | 打开附近列表，用 BDUIUP、BDUIDOWN 翻页 |
| `AT+BDUICLEAR` | 停止分享并恢复初始名片 |
| `AT+BDEPD` | 查看物理刷新排队和计数 |
| `AT+BDBURST`、`AT+BDSTOP` | 开启一次短时连刷或提前结束。需已有底图且冷却结束，详见[操作步骤](boards/hispark_badge/README.md#短时连刷) |

`[ui]` 表示内存绘制已提交，`[epd] refresh complete` 表示屏幕完成刷新。快拨有下一张不同页面排队时，自动用标准表连刷。停止操作后关电。清屏候选和短脉冲默认关闭。小范围局刷，大面积自动全幅差分。局刷 4 次或累计 32,000 像素后停手 3 秒安排清屏，5 次或累计 40,000 像素后下一帧必须整刷，详见[刷新规则](boards/hispark_badge/README.md#ph3-局部刷新)。

`uv run workshop.py check` 运行真实 LVGL I1 渲染测试，在 `build/ui-preview.png` 输出名片、菜单、焦点移动和确认结果。主机只验证渲染及模拟接口。LVGL 和 WS53 面板任务共用一个线程，在 UI 操作时调用 `lv_refr_now`，不启动动画或独立的周期刷新任务。

[快速波形对照试验](boards/hispark_badge/README.md#快速波形对照试验)仅供实验样板使用。常规课程不需要输入波形试验命令。

## 编译目标固件

先运行 `fbb --version`。本工程锁定的 SDK 要求 FBB CLI 至少为 1.1.0。

本机已验证 Apple Silicon、FBB CLI 1.3.0、Python 3.12、CMake 3.31.10、本地构建的 HiSpark HCC 7.3.0 和 OpenSSL 3。SDK 和交叉编译器分别准备。首次构建需要 Git、tar、make、FBB 已激活的构建环境和存放 SDK 副本的空间。在 FBB 自己的构建 Python 环境安装 Pillow 11.3.0，用于 CMake 生成中文位图。

```sh
git clone --single-branch -b codex/ws53-macos-toolchain https://github.com/sanchuanhehe/fbb_ws53.git
export FBB_SDK_DIR="$PWD/fbb_ws53/src"
# 此处换成自己的 hispark/gcc 检出路径
export WS53_HCC_ROOT="/path/to/hispark/gcc/outputs/ws63-hcc-7.3.0-macos-arm64/cc_riscv32_musl"
# Apple Silicon + Homebrew OpenSSL 3
export WS53_OPENSSL="$(brew --prefix openssl@3)/bin/openssl"
# 进入解压出来的 badge-workshop 目录
cd /path/to/badge-workshop
uv run tools/firmware.py
```

脚本从锁定的 SDK 提交 `3602c850a69e67a7670db00e91223da47622e2df` 生成私有副本。供应商的打包流程会在 SDK 内生成临时参数、引导文件和中间库，副本使并行授课的不同工程互不干扰。Mac 教学构建在该副本中生成独立的临时开发根密钥。勿将 `build/` 作为课堂资料分发。工程的 FBB 原生入口仍是 `fbb build ws53_liteos_app`，在已配好编译器、字体、构建 Python 和签名配置的专用 SDK 工作副本中可以直接使用。

固件包在 `output/ws53/fwpkg/pack_all_core/ws53_liteos_app/ws53_liteos_app_all_in_one.fwpkg`。脚本核对包头、长度、应用分区及应用正文摘要。默认 SDK 使用 SignSuite=4 摘要封装。课堂源码、主机预览和目标构建均可独立于 CAD 仓库使用。真机烧录和上电结果请按[板级驱动与首件记录](boards/hispark_badge/README.md)核对。

## 用电池测上一轮续航

工作坊固件每次启动自动记录 LiteOS 运行时间，休眠唤醒沿用系统补偿后的 tick。面板任务在启动时保存一次，之后约每 300 秒交替写入两个用户 NV 键（`0x5B21`、`0x5B22`）。记录复用现有任务的唤醒，不单独设置唤醒定时器。

1. 充满配套电池，断开 USB，再用 SW201 开机进入要测试的低功耗工作状态。从这次开机开始计时，保持到电池耗尽。
2. 恢复供电后，在第一次启动中发 `AT+BDRUNTIME` 加 CR+LF。关闭串口流控、DTR 和 RTS，避免再触发复位。收到 `OK` 后读取两行 `[runtime]` 日志，可重复查询。
3. `last_min_s` 是上一次已记录启动的运行时长下限，单位为秒。例如 `last_min_s=43200` 表示至少运行了 12 小时。`current_s` 是本次启动已运行的秒数，`interval_s` 是正常保存间隔，`nv_status=0x0` 表示本次最近一次存储操作成功。

突然断电时只能保留最后一次成功写入的值。正常调度及写入时，尾段通常不足 5 分钟；任务长时间停调或写入失败会扩大差值。启动到内核开始计时的短暂时间也未计入。首次安装或无有效记录时显示 `none`；读取出错时显示 `unknown` 和 NV 错误码，存储操作失败后约 30 秒重试。手动复位、看门狗复位和再次上电都会开始新一轮。因此测续航时避免中途复位，并在恢复供电后的第一次启动读取结果。

## 两块胸牌互换名片

两块板使用同一套程序。在两份工程的 `main/card.json` 分别填入甲、乙的名片并各编译一次，交换后就能从屏幕上辨认出对方。两块都刷同一个预编译包时，会得到相同的示例图。课前用 USB 串口（115200、8N1）在两块板上分别发 `AT+BDSTATE`，确认进入 `idle`，并记下各自不同的本机地址。

1. **乙把摇杆向右拨一次。** 蓝灯常亮，开放接收 60 秒。甲按 A，搜索约 2 秒。只有乙时，甲自动连接。有多个候选时，串口显示所选地址，向右切换，选中乙后按 A 发邀请。
2. **甲乙核对邀请。** 从长停顿后开始看，两块板会循环闪相同的四个颜色。也可以核对两边串口的四位短码。乙按 A 接受或按 B 婉拒，甲按 B 可取消。60 秒无人回应，邀请失效。配对、发现属性及收到写响应均不会代替按键确认。
3. **接受后互传名片。** 两端传完各自的 5000 字节并核对校验值后，串口打印收到的对方地址，绿灯亮约 2 秒。对方名片排入墨水屏刷新队列。小范围变化自动局刷，普通整刷完成后至少 5 秒才可再次整刷，等待期间以最后一次翻页为准。向左看最近一张对方名片，中键看自己的，向上查看附近。
4. **换角色再试。** 婉拒、超时或传到一半断开时，原有名片保留。回到 `idle` 后，甲开放接收，由乙发起新邀请。每块板在 RAM 中保留最近一次收齐的对方名片，重启清空。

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

两台串口分别记录本机地址、邀请短码、收到的对端地址和结果。依次试接受、婉拒、掉电中断和换角色重试，核对两块墨水屏最终显示的是对方的个性化名片。主机 `uv run workshop.py check` 会运行两个固件状态机实例，覆盖这些交互和异常路径；空口收发、模组实际配对及面板时序仍需实板验收。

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
