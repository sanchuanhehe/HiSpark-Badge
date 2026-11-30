# /// script
# requires-python = ">=3.11"
# dependencies = ["matplotlib==3.10.8"]
# ///
"""Plot exported ngspice vectors. Run from any directory with uv run plot.py."""

import argparse
import csv
import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib import font_manager
from matplotlib.ticker import MaxNLocator

BASE = Path(__file__).resolve().parents[2] / "reports/power-spice"
INK, BLUE, RED, GREEN, GREY = "#24323a", "#12638a", "#bd3d36", "#27715f", "#6c727a"


def read(folder, name):
    with (folder / "waveforms" / (name + ".csv")).open() as fp:
        reader = csv.DictReader(fp)
        result = {k: [] for k in reader.fieldnames}
        for row in reader:
            for k in result:
                result[k].append(float(row[k]))
        return result


def draw(ax, vectors, channel, label, color, *, scale=1e3, offset=0, style="-"):
    times = [(t - offset) * scale for t in vectors["time"]]
    ax.plot(times, vectors[channel], label=label, color=color, lw=1.45, ls=style)


def book(z, title, xlabel, ylabel):
    z.set_title(title, loc="left", fontweight="bold", fontsize=12, color=INK, pad=8)
    z.set_xlabel(xlabel)
    z.set_ylabel(ylabel)
    z.grid(axis="y", color="#dddfe2", linewidth=0.65)
    z.spines[["top", "right"]].set_visible(False)
    z.yaxis.set_major_locator(MaxNLocator(6))
    z.spines[["left", "bottom"]].set_color("#c4c9cc")
    z.tick_params(color="#c4c9cc")


def legend(a, location="best"):
    a.legend(
        loc=location,
        fontsize=8,
        frameon=True,
        edgecolor="none",
        framealpha=0.94,
        ncol=2,
    )


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", type=Path, default=BASE)
    out = parser.parse_args().out
    families = {f.name for f in font_manager.fontManager.ttflist}
    fonts = [
        "Hiragino Sans GB",
        "HarmonyOS Sans SC",
        "PingFang SC",
        "Noto Sans CJK SC",
        "Microsoft YaHei",
        "SimHei",
    ]
    font = next((f for f in fonts if f in families), None)
    plt.rcParams.update(
        {
            "font.family": [font, "DejaVu Sans"] if font else ["DejaVu Sans"],
            "axes.unicode_minus": False,
            "font.size": 9,
            "figure.facecolor": "white",
            "axes.labelcolor": INK,
            "xtick.color": INK,
            "ytick.color": INK,
            "savefig.dpi": 155,
            "path.simplify": False,
        }
    )

    def t(zh, en):
        return zh if font else en

    def get(name):
        return read(out, name)

    fig, axes = plt.subplots(2, 2, figsize=(12, 7.6), layout="constrained")
    fig.suptitle(
        t("胸牌电源路径 · 瞬态仿真", "Badge power path | transient simulation"),
        fontsize=18,
        fontweight="bold",
        color=INK,
    )
    a = axes[0, 0]
    d = get("pcb_nominal")
    for channel, label, c in [
        ("v(raw)", "VSYS_RAW", GREY),
        ("v(mid)", "PWR_5V", BLUE),
        ("v(en3)", "U203 EN", GREEN),
        ("v(mod)", "VDD (module)", RED),
    ]:
        draw(a, d, channel, label, c)
    a.set_xlim(0, 6.0)
    a.set_ylim(-0.1, 5.5)
    book(a, t("电池冷启动", "Battery cold start"), t("时间 (ms)", "Time (ms)"), "V")
    legend(a, "lower right")
    a = axes[0, 1]
    for n, label, c, sty in [
        ("pcb_nominal", t("标称 / 10 µs", "Nominal / 10 µs"), BLUE, "-"),
        ("pcb_low_setpoint", t("低设定 / 10 µs", "Low / 10 µs"), RED, "-"),
        ("pcb_low_slow_edge", t("低设定 / 100 µs", "Low / 100 µs"), GREEN, "--"),
    ]:
        draw(a, get(n), "v(mod)", label, c, scale=1e6, offset=0.014, style=sty)
    a.axhline(
        3.16, color=GREY, ls=":", label=t("模组下限 3.16 V", "Module min. 3.16 V")
    )
    a.set_xlim(-20, 220)
    a.set_ylim(3.12, 3.34)
    book(
        a,
        t("100 → 720 mA，模组 VDD33", "100 → 720 mA at module VDD33"),
        t("相对加载时刻 (µs)", "Time from load step (µs)"),
        "V",
    )
    legend(a, "upper right")
    a = axes[1, 0]
    d = get("usb_battery")
    draw(a, d, "i(vusense)", t("USB 稳压支路", "USB power branch"), BLUE)
    draw(a, d, "i(vpack)", t("电池 (+ 放电)", "Battery (+ discharge)"), RED)
    a.axhline(0, color=GREY, lw=0.7)
    for e in (8, 14, 20, 22):
        a.axvline(e, color=GREY, ls=":", lw=0.75)
    a.set_xlim(6, 24)
    a.set_ylim(-0.29, 1.0)
    book(
        a,
        t("8 ms 接 USB，20 ms 拔 USB", "USB attached at 8 ms, removed at 20 ms"),
        t("时间 (ms)", "Time (ms)"),
        "A",
    )
    legend(a, "upper left")
    a = axes[1, 1]
    draw(a, get("usb_battery"), "v(mod)", t("USB + 电池", "USB + battery"), BLUE)
    draw(a, get("usb_only"), "v(mod)", t("仅 USB", "USB only"), RED)
    a.axhline(3.16, color=GREY, ls=":", lw=1, label="3.16 V")
    a.set_xlim(13, 22.8)
    draw(a, get("usb_only_weak"), "v(mod)", t("仅 USB / 4.75 V", "USB only / 4.75 V"), GREEN)
    a.set_ylim(3.13, 3.40)
    book(
        a,
        t("相同负载指令下的供电方式", "Same load command, different sources"),
        t("时间 (ms)", "Time (ms)"),
        "V",
    )
    legend(a, "lower left")
    fig.savefig(out / "电源瞬态.png")
    plt.close(fig)

    fig, axes = plt.subplots(2, 2, figsize=(12, 7.35), layout="constrained")
    fig.suptitle(
        t(
            "开关电流、USB-C 识别与电池温度输入",
            "Switch currents, CC detection and pack NTC",
        ),
        fontsize=17,
        fontweight="bold",
        color=INK,
    )
    a = axes[0, 0]
    d = get("pwm_2v7")
    draw(a, d, "i(l201)", "L201 / boost", BLUE, scale=1e6, offset=0.000230)
    draw(a, d, "i(l202)", "L202 / buck", RED, scale=1e6, offset=0.000230)
    a.set_xlim(0, 4)
    a.set_ylim(0.45, 1.4)
    book(
        a,
        t("2.7 V 输入、720 mA 负载", "2.7 V input, 720 mA load"),
        t("稳态窗口 (µs)", "Steady-state window (µs)"),
        "A",
    )
    legend(a)
    a = axes[0, 1]
    runs = json.loads((out / "results.json").read_text())["cases"]
    for i, (lo, hi, c) in enumerate(
        [("cc_low", "cc_high", RED), ("cc_low_flip", "cc_high_flip", GREEN)]
    ):
        x = [runs[k]["measurements"]["trip_v"] for k in (lo, hi)]
        a.plot(x, [i, i], color=c, lw=3, marker="o")
    a.axvspan(
        0.613,
        0.745,
        color="#dce8e3",
        zorder=-2,
        label=t("表 4-36 示例窗口", "Table 4-36 example"),
    )
    a.set_yticks(
        [0, 1], labels=[t("插向一", "Orientation A"), t("插向二", "Orientation B")]
    )
    a.set_xlim(0.59, 0.86)
    a.set_ylim(-0.5, 1.75)
    book(a, t("默认与 1.5 A 的翻转阈值", "Threshold: default vs 1.5 A"), "CC (V)", "")
    a.set_yticks([0, 1], labels=[t("插向一", "Orientation A"), t("插向二", "Orientation B")])
    legend(a, "upper left")
    a = axes[1, 0]
    d = get("ntc_window")
    a.semilogx(
        [v / 1000 for v in d["v(rohm)"]],
        d["v(sense)"],
        color=BLUE,
        lw=1.8,
        label=t("NTC 检测脚", "NTC sense"),
    )
    a.axhspan(1.75, 3.825, color="#dce8e3", label=t("允许充电的电压", "Charge window"))
    a.set_xlim(0.1, 200)
    a.set_xticks([0.1, 1, 10, 100], labels=["0.1", "1", "10", "100"])
    a.set_ylim(0, 5.1)
    book(
        a,
        t("5 V 输入下的三线电池 NTC", "Battery NTC at 5 V input"),
        t("包内 NTC 电阻 (kΩ)", "Pack NTC (kΩ)"),
        "V",
    )
    legend(a)
    a = axes[1, 1]
    d = get("pcb_feed_60c")
    x = [100 * v for v in d[next(iter(d))]]
    for k, label, c in [
        ("v(drop9)", "U301.9", BLUE),
        ("v(drop22)", "U301.22", RED),
        ("v(drop_epd)", "U401.A2", GREEN),
    ]:
        a.plot(x, [v * 1000 for v in d[k]], label=label, color=c, lw=1.7)
    a.set_xlim(0, 100)
    a.set_ylim(0, 47)
    book(
        a,
        t(
            "60 ℃ 铜温，反馈点到负载的压降",
            "PCB drop from feedback sense, 60 °C copper",
        ),
        t(
            "600 mA 模组电流分配给 9 脚的比例 (%)",
            "Fraction of 600 mA sent to module pin 9 (%)",
        ),
        "mV",
    )
    legend(a)
    fig.savefig(out / "开关与输入判定.png")
    plt.close(fig)

    fig, axes = plt.subplots(1, 2, figsize=(12, 4.25), layout="constrained")
    fig.suptitle(
        t(
            "模组 VDD33 · 慢环路与 35% 有效电容工况",
            "Module VDD33 | slow loop, 35% effective capacitance",
        ),
        fontsize=17,
        fontweight="bold",
        color=INK,
    )
    traces = [
        ("pcb_low_slow_loop", "pcb_cold_tolerance_low", "pcb_3khz_low"),
        (
            "pcb_high_slow_loop",
            "pcb_cold_tolerance_high",
            "pcb_3khz_high",
        ),
    ]
    for i, (a, names) in enumerate(zip(axes, traces)):
        instant = (0.014, 0.022)[i]
        threshold = (3.16, 3.46)[i]
        for name, label, color, style in zip(
            names,
            ("6 kHz / 0.1%", "6 kHz / 0.25%", "3 kHz / 0.25%"),
            (RED, BLUE, GREEN),
            ("-", "-", "--"),
        ):
            draw(
                a,
                get(name),
                "v(mod)",
                label,
                color,
                scale=1e6,
                offset=instant,
                style=style,
            )
        a.axhline(threshold, color=GREY, lw=1.25, ls=":", label=f"{threshold:.2f} V")
        a.set_xlim(-20, 300)
        a.set_ylim(*((3.075, 3.285), (3.32, 3.55))[i])
        titles = [
            t("加载 100 → 720 mA，低反馈电压", "Load applied, low reference"),
            t("卸载 720 → 100 mA，高反馈电压", "Load released, high reference"),
        ]
        book(
            a, titles[i], t("相对负载变化时刻 (µs)", "Time from load change (µs)"), "V"
        )
        legend(a, ("lower right", "upper right")[i])
    fig.savefig(out / "负载阶跃裕量.png")
    plt.close(fig)

    fig, axes = plt.subplots(2, 1, figsize=(9, 6.8), layout="constrained")
    for ax, case, title in [
        (axes[0], "pc_config", t("普通电脑口：枚举、加载和卸载", "Default USB port: configuration and load step")),
        (axes[1], "pc_suspend_resume", t("普通电脑口：挂起与恢复", "Default USB port: suspend and resume")),
    ]:
        wave = get(case)
        times = [1e3*x for x in wave["time"]]
        ax.plot(times, [-1e3*i for i in wave["i(vbus)"]], color=BLUE, label=t("连接器取电", "Connector input"))
        ax.plot(times, [1e3*i for i in wave["i(vpack)"]], color=RED, label=t("电池电流（负值为充电）", "Battery current (negative = charging)"))
        ax.axhline(0, color=GREY, lw=.8)
        ax.axhline(500, color=BLUE, lw=.8, ls=":", label=t("电脑口 500 mA", "500 mA USB allocation"))
        ax.set_xlim(1, 32 if case=="pc_suspend_resume" else 25)
        ax.set_ylim(-250, 1000)
        windows = [(4,"配置","Configured"),(14,"720 mA","720 mA"),(22,"100 mA","100 mA")]
        if case=="pc_suspend_resume":
            windows = [(4,"配置","Configured"),(16,"挂起","Suspend"),(22.5,"恢复","Resume")]
        for when, zh, en in windows:
            ax.axvline(when, color=GREY, alpha=.6, lw=.8, ls="--")
            ax.text(when+.2, 910, t(zh,en), fontsize=8, color=GREY)
        book(ax, title, t("仿真时间（ms）","Simulation time (ms)"), "mA")
        legend(ax, "lower right")
    fig.savefig(out / "课堂电脑口电流.png")
    plt.close(fig)


if __name__ == "__main__":
    main()
