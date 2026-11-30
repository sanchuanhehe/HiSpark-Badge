# 胸牌电源 SPICE 仿真

当前电源链路为 两路 SGM2551A（U102/U106）、U105 SGM2531A、U101 ETA6003、U201 SGM66051-ADJ、U203 TMI3408。仿真从 KiCad XML 读取在板电阻、电感和电容，检查器件型号、关键引脚网络与 R112 补焊后的连接，并从当前四层 PCB 提取 VBUS、USB_GATED、CHG_IN 和 SYS_3V3 的走线电阻。每组工况生成一个自包含的 ngspice 网表。[本版仿真报告](../../reports/power-spice/仿真报告.md) · [首件测量步骤](../../first-article.md)

## 复跑

在工程根目录运行。整套工具需要 ngspice、uv 和 KiCad 10，绘图使用 Matplotlib。普通 Python 通过 uv 执行。第一个命令的 Python 须为能导入 `pcbnew` 的 KiCad 10 解释器。下面给出与本次提取相同的容器版本。

```sh
mkdir -p hardware/design/reports/power-spice
docker run --rm --network none --platform linux/amd64 \
  -v "$PWD/hardware/design:/cad:ro" \
  -v "$PWD/hardware/design/reports/power-spice:/out" \
  ghcr.io/kicad/kicad:10.0.7 /usr/bin/python3 \
  /cad/sim/power/pcb_feed.py /cad/HiSpark-Badge.kicad_pcb /out/pcb_feed.inc

uv run --no-project python hardware/design/sim/power/run.py
uv run --no-project python hardware/design/sim/power/verify.py
uv run hardware/design/sim/power/plot.py
```

`run.py` 优先使用与当前原理图、符号库及文件 SHA-256 均匹配的工程 XML。缺少匹配导出时，通过 PATH 上的 `kicad-cli` 导出网表。也可将同一版 KiCad 的新导出文件传给 `--netlist`。PCB 改版后需要重新提取铜网。

全新检出且仅容器内装有 KiCad 时，在运行仿真前用同一镜像导出 XML，再执行下面的 `run.py`。后面的验证工具会自动复用这份 XML 快照。

```sh
docker run --rm --network none --platform linux/amd64 \
  -v "$PWD/hardware/design:/repo/hardware/design:ro" \
  -v "$PWD/hardware/design/reports/power-spice:/out" \
  -w /repo ghcr.io/kicad/kicad:10.0.7 kicad-cli sch export netlist \
  --format kicadxml -o /out/netlist.xml hardware/design/HiSpark-Badge.kicad_sch
uv run --no-project python hardware/design/sim/power/run.py \
  --netlist hardware/design/reports/power-spice/netlist.xml
```

只复核某一组工况时，切到有写权限的临时目录，执行 `ngspice -n -b <该工况 .cir 的绝对路径>`。ngspice 会在当前目录写出带原生采样点的 `.dat`。批量运行默认保留各工况网表、CSV 波形、全部指标和文件哈希。极值和越界时间取自原生采样点，CSV 为绘图抽样，保留负载跳变附近的采样点。验证工具还会自动用一半步长复跑关键工况。

## 模型读法

| 文件 | 电路与用途 |
|---|---|
| [control.inc](control.inc) | U104 分流基准、R109/R110/R111、U103 双路开漏比较、ACT#、D101/D102 和 Q101/Q102，计算两种插头方向及元件偏差下的充电准入。|
| [frontend.inc](frontend.inc) | U102 高档直通、U106/U105 低档限流、ETA6003 动态供电路径、有限内阻电池，计算 USB 插拔和充放电方向。NTC 的开路、短路和分压另做直流扫描。|
| [regulators.inc](regulators.inc) | 两级平均电流模式等效模型，接入实板反馈分压、R210/C209、并联输出电容 C210 和使能延时 R209/C206。有效电容、效率、控制环响应及电池内阻可独立扫描。|
| [loop.inc](loop.inc) | 对降压级等效电流环作小信号 AC 扫频；输出包含半个 PWM 周期采样延时的敏感性估计。 |
| [switching.inc](switching.inc) | 以伏秒平衡求占空比，显式开关两颗电感，检查满载稳态电流与电容纹波。|
| [pcb_feed.py](pcb_feed.py) | 根据走线、过孔、焊盘和叠层提取正电源网。扫描模组两只电源脚的电流分配，屏幕支路独立取电。瞬态采用 60 ℃ 铜温下主电源脚 U301.9 的直流等效压降。|
| [run.py](run.py) · [results.py](results.py) · [verify.py](verify.py) | 将每个工况展开为自包含网表，执行 ngspice，按原生时间点测量，并与分压、电感伏秒平衡、温度系数及半步长结果交叉检查。|

`pcb_*` 瞬态是带实际 PCB 正向压降的模组 VDD33 估计。`battery_*` 等基础工况使用假设的 35 mΩ 分配电阻，`rail_low_corner` 使用 70 mΩ 进行附加压力测试。两者均在 `results.json` 的 `parameters.rtrace` 中标明。模型中的 3.0 V 以下负载按电阻折减，以免欠压设备仍被强迫拉取恒定大电流。充电状态机、稳压器内部补偿、PCB 地回路寄生和实际负载时序均需样机波形校准。


普通 USB 口按连接器的 VBUS 总电流验收。输入铜网取自两组三端口星形等效及一段级间铜阻。USB 枚举和挂起由 ACT# 事件激励，时序从该状态变化起算。配置描述符、总线协议、缓慢过门限的抖动以及长时发热在首件上验证。仅运行原理图工况且未提供 PCB 导出时，程序使用注明的示例铜阻。
