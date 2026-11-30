"""Run the HiSpark pilot power benches with ngspice. All paths below are project-relative."""

import argparse
import hashlib
import json
import math
import re
import shutil
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from xml.etree import ElementTree

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
CAD = ROOT / "hardware/design"
DEFAULT_OUT = CAD / "reports/power-spice"
BOARD_XML = CAD / "reports/domestic-pilot/netlist.xml"

# The same drawing might rename a local net. Match the sheet as well as its net name.
P = "/System power and battery gauge/"
C = "/USB charging and power path/"
NODES = {
    P + "BOOST_SW": "U201.1 L201.2",
    P + "BOOST_FB": "U201.4 R207.2 R208.1",
    P + "PWR_5V": "U201.5 U203.4 C201.1 C203.1 R207.1 R209.1",
    P + "REG_EN": "U201.3 R201.1 SW201.2",
    P + "BUCK_SW": "U203.3 L202.1",
    P + "BUCK_EN": "U203.1 R209.2 C206.1",
    P + "BUCK_FF": "R210.2 C209.1",
    P + "FB_3V3": "U203.5 R202.2 R204.1 C209.2",
    "SYS_3V3": "L202.2 C204.1 C205.1 R202.1 R210.1 C210.1 U301.9 U301.22 U401.A2",
    "VSYS_RAW": "U101.1 U101.15 L101.2 C102.1 C202.1 U201.6 L201.1 SW201.3",
    C + "CHG_IN": "U102.5 U105.5 U101.2 U101.13 C101.1 C104.1 R105.1",
    C + "CHG_SW": "U101.3 U101.4 L101.1",
    "BAT_POS": "J101.1 U101.14 U101.16 C103.1",
    C + "NTC_SENSE": "U101.7 R105.2 R106.1",
    C + "PACK_TS": "J101.2 R106.2",
    C + "USB_GATED": "U106.5 U105.4 C109.1",
    C + "LOW_ALLOW": "Q102.3 U106.3 U105.3 R115.1",
    C + "LOW_IN_ILIM": "R116.1 U106.4",
    C + "HOST_ILIM": "U105.7 R113.1",
    C + "HOST_SS": "U105.2 C108.1",
    C + "CC_HIGH_N": "U103.1 U103.7 R114.2 D102.1 Q101.1",
    C + "USB_ILIM": "U102.4 R107.1",
    C + "ICHG_SET1": "U101.11 R103.1",
    C + "ICHG_SET2": "U101.12 R104.1",
    C + "PWR_ALLOW": "U102.3 Q101.3 R101.2 R108.1 C105.1",
    C + "QUAL_N": "Q102.1 D102.2 R102.2 D101.2",
    C + "HOST_LINK": "D101.1 R112.2",
    C + "CC_DIV": "R109.2 R110.1 U104.1 U104.3",
    C + "CC_REF": "U103.3 U103.5 R110.2 R111.1",
    "VBUS_5V": "R109.1 U103.8 U102.1 U106.1 C106.1 C107.1 C511.1",
    "USB_3V3": "R101.1 R102.1 R114.1 Q102.2 C512.1 C513.1 C514.1 C516.1",
    "USB_ACTIVE_N": "R112.1 U511.10",
    "CC1": "R501.1 U103.2 J501.A5",
    "CC2": "R502.1 U103.6 J501.B5",
    "GND": "U106.2 R115.2 R116.2 U105.1 U105.8 U105.9 R113.2 C108.2 C109.2 C210.2 U104.2 R501.2 R502.2 R111.2 R108.2 R107.2 R103.2 R104.2 C105.2 C103.2 C101.2 C104.2 C102.2 C202.2 C201.2 C203.2 C204.2 C205.2 C206.2 R201.2 R208.2 R204.2 Q101.2 SW201.1 J101.3 U101.5 U101.6 U101.8 U101.10 U101.17 U102.2 U103.4 U201.2 U203.2",
}
EXACT = {
    "U201": "SGM66051-ADJYTN6G/TR",
    "U203": "TMI3408",
    "U101": "ETA6003Q3Q",
    "U102": "SGM2551AYN5G/TR",
    "U103": "LMV393",
    "U104": "ME432AXG",
    "U106": "SGM2551AYN5G/TR",
    "R116": "RS-03K6802FT",
    "U105": "SGM2531AXPS8G/TR",
    "Q102": "CJ2305",
    "R113": "TD03G3482FT",
    "R114": "FRC0603F1002TS",
    "D102": "MBR0530",
    "R112": "FRC0402F0000TS",
    "U511": "CH9102F",
    "R107": "RS-03K6802FT",
    "R110": "RS-03K8201FT",
    "R202": "PTFR0603B100KP9",
    "R207": "FRC0603F8873TS",
    "R208": "PTFR0603B100KP9",
    "R210": "RS-03K8201FT",
    "C209": "0603B472K500NT",
    "C210": "TCC1206X5R476M100HT",
    "R204": "PTFR0603B22K1P9",
    "L201": "SMMS0420-2R2M",
    "L202": "SMMS0420-2R2M",
}
SCALE = {"": 1, "k": 1e3, "M": 1e6, "u": 1e-6, "n": 1e-9, "p": 1e-12}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def project_path(path):
    return path.relative_to(ROOT).as_posix()


def load_board(xml):
    doc = ElementTree.parse(xml)
    parts = {c.get("ref"): c for c in doc.findall("./components/comp")}
    pins = {
        f"{p.get('ref')}.{p.get('pin')}": n.get("name")
        for n in doc.findall("./nets/net")
        for p in n
    }
    for net, group in NODES.items():
        for pin in group.split():
            if pins.get(pin) != net:
                raise ValueError(
                    f"{pin} is on {pins.get(pin)}, expected {net}; review the model"
                )
    for ref, mpn in EXACT.items():
        if parts[ref].findtext('fields/field[@name="MPN"]') != mpn:
            raise ValueError(f"{ref} changed; review the device parameters")
    if parts["R112"].find('property[@name="dnp"]') is not None:
        raise ValueError("This bench requires the programmed 500 mA assembly with R112 fitted")

    def value(ref):
        match = re.match(r"^(\d+(?:\.\d+)?)([kMunp]?)", parts[ref].findtext("value"))
        return float(match[1]) * SCALE[match[2]]

    assumed = {pin.split(".")[0] for group in NODES.values() for pin in group.split()}
    params = {
        "p_" + r.lower(): value(r)
        for r in sorted(assumed)
        if r[0] in "RCL" and r[1:].isdigit()
    }
    others = [
        r
        for r, c in parts.items()
        if re.fullmatch(r"C\d+", r)
        and r not in {"C204", "C205", "C210"}
        and c.find('property[@name="dnp"]') is None
        and {pins.get(r + ".1"), pins.get(r + ".2")} == {"SYS_3V3", "GND"}
    ]
    params["module_cap"] = sum(map(value, others))
    # Used only for stand-alone schematic cases without an exported board network.
    params.update(r_vbus_common=.005, r_vbus_high=.005, r_vbus_low=.03,
                  r_chg_common=.003, r_chg_high=.002, r_chg_low=.025, r_low_feed=.015)
    return params, sorted(others)


def board_input(explicit, work):
    design_files = sorted(CAD.glob("*.kicad_sch")) + [CAD / "libraries/Badge.kicad_sym"]
    source_hashes = {project_path(p): digest(p) for p in design_files}
    validation = json.loads((ROOT / "hardware/validation.json").read_text())[
        "source_sha256"
    ]
    if explicit:
        return explicit.resolve(), source_hashes, "explicit netlist"
    if (
        BOARD_XML.is_file()
        and all(validation.get(n) == h for n, h in source_hashes.items())
        and validation.get(project_path(BOARD_XML)) == digest(BOARD_XML)
    ):
        return BOARD_XML, source_hashes, "hash-matched KiCad export"
    xml = work / "netlist.xml"
    subprocess.run(
        [
            "kicad-cli",
            "sch",
            "export",
            "netlist",
            "--format",
            "kicadxml",
            "-o",
            str(xml),
            project_path(CAD / "HiSpark-Badge.kicad_sch"),
        ],
        cwd=ROOT,
        check=True,
    )
    return xml, source_hashes, "fresh KiCad export"


TRAN = {
    "pack_v": 3.7,
    "pack_r": 0.12,
    "has_pack": 1,
    "rp": 22e3,
    "eta5": 0.88,
    "eta3": 0.90,
    "cap_scale": 0.65,
    "esr5": 0.010,
    "esr3": 0.012,
    "rtrace": 0.035,
    "rl": 0.052,
    "l_scale": 1,
    "imax5": 2.7,
    "imax3": 1.35,
    "ref5": 0.495,
    "ref3": 0.600,
    "tss5": 0.0008,
    "tss3": 0.0005,
    "en_trip": 1.1,
    "rc_r": 1,
    "rc_c": 1,
    "k5top": 1,
    "k5bot": 1,
    "k3top": 1,
    "k3bot": 1,
    "k_bias": 1,
    "shunt_v": 1.25,
    "ilim_scale": 1,
    "low_scale": 1,
    "rpass": 0.09,
    "rguard": 0.06,
    "usb_tfac": 1,
    "bridge_run": 0.018,
    "bridge_sleep": 0.00035,
    "usb_v": 5.0,
    "cable_r": 0.15,
    "kff_r": 1,
    "kff_c": 1,
    "c210_relative": 1,
    "k_top": 1,
    "k_bottom": 1,
    "vos": 0,
    "f5eq": 8e3,
    "f3eq": 14e3,
}
# id, source schedule, load at turn-on, peak, source/model parameter overrides.
TRANSIENTS = [
    ("battery_nom", "off", 0.100, 0.720, {}),
    ("battery_low", "off", 0.100, 0.720, {"pack_v": 3.0, "pack_r": 0.20}),
    (
        "low_pack_limit",
        "off",
        0.100,
        0.720,
        {
            "pack_v": 3.0,
            "pack_r": 0.20,
            "imax5": 2.15,
            "eta5": 0.82,
            "eta3": 0.85,
            "l_scale": 0.8,
        },
    ),
    (
        "low_cold_full",
        "off",
        0.720,
        0.720,
        {
            "pack_v": 3.0,
            "pack_r": 0.20,
            "en_trip": 0.8,
            "rc_r": 0.99,
            "rc_c": 0.80,
            "tss5": 0.002,
            "tss3": 0.001,
        },
    ),
    (
        "slow_lowcap",
        "off",
        0.100,
        0.720,
        {
            "pack_v": 3.0,
            "pack_r": 0.20,
            "cap_scale": 0.35,
            "f5eq": 4e3,
            "f3eq": 6e3,
            "esr3": 0.025,
            "esr5": 0.025,
        },
    ),
    ("fast_highcap", "off", 0.100, 0.720, {"cap_scale": 1, "f5eq": 15e3, "f3eq": 25e3}),
    (
        "rail_low_corner",
        "off",
        0.100,
        0.720,
        {
            "ref3": 0.588,
            "k3top": 0.999,
            "k3bot": 1.001,
            "ref5": 0.478,
            "k5top": 0.99,
            "k5bot": 1.001,
            "rtrace": 0.07,
            "cap_scale": 0.50,
        },
    ),
    (
        "rail_high_corner",
        "off",
        0.100,
        0.720,
        {
            "ref3": 0.612,
            "k3top": 1.001,
            "k3bot": 0.999,
            "ref5": 0.510,
            "k5top": 1.01,
            "k5bot": 0.999,
        },
    ),
    ("accessory_954", "off", 0.100, 0.954, {"pack_v": 3.0, "pack_r": 0.20}),
    ("usb_battery", "plug", 0.100, 0.720, {}),
    ("usb_only_weak", "early", 0.100, 0.720,
     {"pack_v": 0, "has_pack": 0, "usb_v": 4.75, "cable_r": 0.20, "ilim_scale": 0.80}),
    ("usb_default_no_pack", "early", 0.100, 0.720, {"pack_v": 0, "has_pack": 0, "rp": 56e3}),
    ("usb_3a_cc", "early", 0.100, 0.720, {"pack_v": 0, "has_pack": 0, "rp": 10e3}),
    ("usb_limit_stress", "early", 0.100, 0.954,
     {"pack_v": 0, "has_pack": 0, "ilim_scale": 0.80}),
    ("pc_config", "early", 0.100, 0.720, {"rp": 56e3, "host_config": 1}),
    ("pc_limit_upper", "early", 0.100, 0.720, {"rp": 56e3, "host_config": 1,
      "low_scale": 0.440/(.017+.0103*34.8), "bridge_run": .038}),
    ("pc_limit_lower", "early", 0.100, 0.720, {"rp": 56e3, "host_config": 1,
      "low_scale": 0.310/(.017+.0103*34.8)}),
    ("pc_suspend_resume", "early", 0.100, 0.720, {"rp": 56e3, "host_config": 1, "host_suspend": 1}),
    ("cc_downgrade_active", "early", 0.100, 0.720, {"host_config": 1, "cc_downgrade": 1}),
    ("cc_downgrade_suspended", "early", 0.100, 0.720, {"host_config": 1, "host_suspend": 1, "cc_downgrade": 1}),
    ("cc_high_data_suspend", "early", .100, .720,
     {"has_pack": 0, "pack_v": 0, "host_config": 1, "host_suspend": 1}),
    ("cc_full_load_start", "early", .720, .720, {"has_pack": 0, "pack_v": 0}),
    ("cc_only_tolerance", "early", 0.100, 0.720, {"has_pack": 0, "pack_v": 0, "rpass": .13,
      "rguard": .110, "usb_tfac": 1.1572, "usb_v": 4.75, "cable_r": .2, "ilim_scale": .80}),
    ("host_battery", "plug", 0.100, 0.720, {"rp": 56e3}),
    ("usb_only", "early", 0.100, 0.720, {"pack_v": 0, "has_pack": 0}),
]
T_CHANNELS = "v(raw) v(mid) v(sys) v(mod) v(en3) v(chg_in) v(allow) v(ichg) i(Vpack) i(Vusense) v(load_cmd) i(Vbus) v(vbus) v(gated) v(cc_high_n) v(act_n) v(cc1) v(low_allow) v(lo_gain) v(hi_gain)"


def tran_case(name, mode, low, high, options):
    usb = {
        "off": "0",
        "plug": "PWL(0 0 8m 0 8.05m {usb_v} 20m {usb_v} 20.05m 0)",
        "early": "PWL(0 0 0.1m 0 0.15m {usb_v})",
    }[mode]
    rise_ms = options.get("edge_us", 10) / 1000
    grant = "PWL(0 0 4m 0 4.001m 1)" if options.get("host_config") else "0"
    sleep = "PWL(0 0 16m 0 16.001m 1 22.5m 1 22.501m 0)" if options.get("host_suspend") else "0"
    downgrade = "PWL(0 0 17m 0 17.001m 1)" if options.get("cc_downgrade") else "0"
    bench = f"""Vbus port 0 {usb}
Vgrant grant 0 {grant}
Vsleep sleep 0 {sleep}
Vdegrade degrade 0 {downgrade}
Rcable port vbus {{cable_r}}
Vslide slide 0 PWL(0 0 0.2m 0 0.201m 1)
Vload_cmd load_cmd 0 PWL(0 {low} 14m {low} {14 + rise_ms:.6f}m {high} 22m {high} {22 + rise_ms:.6f}m {low})
.include frontend.inc
.include regulators.inc"""
    return (
        name,
        "transient",
        TRAN | options,
        bench,
        "tran 1u 32m 0 1u uic" if options.get("host_suspend") else "tran 1u 25m 0 1u uic",
        T_CHANNELS,
    )


def switch_case(name, params, vin, load, corner):
    p = (
        TRAN
        | {
            "vin": vin,
            "iload": load,
            "fboost": 1.1e6,
            "fbuck": 1.5e6,
            "rhi": 0.25,
            "rlo": 0.10,
        }
        | corner
    )
    v5 = p["ref5"] * (1 + params["p_r207"] / params["p_r208"])
    v3 = p["ref3"] * (1 + params["p_r202"] / params["p_r204"])
    d3 = (v3 + load * (p["rl"] + p["rlo"])) / (v5 - load * (p["rhi"] - p["rlo"]))
    imid = load * d3
    a = p["rl"] + 0.10
    b = vin - imid * (0.11 - 0.10)
    ib = 2 * v5 * imid / (b + math.sqrt(b * b - 4 * a * v5 * imid))
    p.update(vt5=v5, vt3=v3, dbuck=d3, dbst=1 - imid / ib, i_bst=ib)
    return (
        name,
        "switching",
        p,
        ".include switching.inc",
        "tran 5n 240u 220u 5n uic",
        "v(mid) v(mod) i(L201) i(L202) v(sw5) v(sw3)",
    )


def cc_case(name, bus, shunt, rt, rb, offset, side):
    p = dict(k_top=rt, k_bottom=rb, k_bias=rb, vos=offset, shunt_v=shunt)
    other = "cc2" if side == "cc1" else "cc1"
    circuit = f"""Vbus vbus 0 {bus}
V3 usb3 0 3.3
Vact act_n 0 3.3
Vcc {side} 0 0
Rrd1 cc1 0 {{p_r501}}
Rrd2 cc2 0 {{p_r502}}
Rinactive {other} 0 1
.include control.inc"""
    return name, "cc", p, circuit, "dc Vcc 0.25 1.40 0.00025", "v(cc_ref) v(allow) i(Vshunt)"


def other_cases(params):
    yield switch_case("pwm_3v7", params, 3.7, 0.72, {})
    yield switch_case("pwm_2v7", params, 2.7, 0.72, {})
    yield switch_case(
        "pwm_2v7_corner",
        params,
        2.7,
        0.72,
        {
            "l_scale": 0.8,
            "cap_scale": 0.35,
            "fboost": 0.85e6,
            "fbuck": 1.2e6,
            "rhi": 0.30,
            "rlo": 0.15,
            "rl": 0.058,
            "esr3": 0.025,
            "esr5": 0.025,
        },
    )
    for name, bus, ref, rt, rb, vos, side in [
        ("cc_nom_1", 5, 1.25, 1, 1, 0, "cc1"),
        ("cc_nom_2", 5, 1.25, 1, 1, 0, "cc2"),
        # 25 C accuracy, full-temperature drift and a separate 5 mV low-current allowance.
        ("cc_low", 4.4, 1.227, 1.01, 0.99, -0.004, "cc1"),
        ("cc_high", 5.5, 1.273, 0.99, 1.01, 0.004, "cc2"),
        ("cc_low_flip", 4.4, 1.227, 1.01, 0.99, -0.004, "cc2"),
        ("cc_high_flip", 5.5, 1.273, 0.99, 1.01, 0.004, "cc1"),
    ]:
        yield cc_case(name, bus, ref, rt, rb, vos, side)
    ntc = """Vin chg_in 0 5
R105 chg_in sense {p_r105}
R106 sense ts {p_r106}
Vsweep logr 0 0
Beq rohm 0 V=exp(2.302585093*v(logr))
Bntc ts 0 I=v(ts)/v(rohm)
Bwindow ok 0 V=(v(sense)<0.1 ? 1 : ((v(sense)>0.35*v(chg_in)) && (v(sense)<0.765*v(chg_in)) ? 1 : 0))"""
    yield "ntc_window", "ntc", {}, ntc, "dc Vsweep -3 9 0.002", "v(rohm) v(sense) v(ok)"
    deck = []
    for idx, (ref3, ref5, top, bot) in enumerate(
        [(0.588, 0.478, 0.99, 1.01), (0.600, 0.495, 1, 1), (0.612, 0.510, 1.01, 0.99)]
    ):
        for rail, ref, r1, r2 in [
            ("b", ref3, "p_r202", "p_r204"),
            ("a", ref5, "p_r207", "p_r208"),
        ]:
            rt = (1 + (top - 1) / 10) if rail == "b" else top
            rb = 1 + (bot - 1) / 10
            n = f"{rail}{idx}"
            deck.extend(
                [
                    f"Vref{n} ref{n} 0 {ref}",
                    f"E{n} {n} 0 ref{n} fb{n} 1e7",
                    f"Rhi{n} {n} fb{n} {{{r1}*{rt}}}",
                    f"Rlo{n} fb{n} 0 {{{r2}*{rb}}}",
                ]
            )
    yield (
        "setpoints",
        "dc",
        {},
        "Vdummy dummy 0 0\n" + "\n".join(deck),
        "dc Vdummy 0 1 1",
        "v(a0) v(a1) v(a2) v(b0) v(b1) v(b2)",
    )


def expand(text):
    return re.sub(
        r"^\.include ([\w.-]+)$",
        lambda m: expand((HERE / m[1]).read_text().strip()),
        text,
        flags=re.M,
    )


def run_case(case, params, out, work, step_scale):
    name, typ, opts, net, analysis, vectors = case
    p = params | opts
    paramlines = "\n".join(f".param {k}={v:.12g}" for k, v in sorted(p.items()))
    if typ in {"switching", "transient"} and step_scale != 1:
        tokens = analysis.split()
        base = 5e-9 if typ == "switching" else 1e-6
        tokens[1] = tokens[4] = f"{base * step_scale:.5g}"
        analysis = " ".join(tokens)
    deck = out / "decks" / (name + ".cir")
    deck.write_text(f"""HiSpark pilot power / {name}
* Generated from the checked CAD values. Run ngspice -b on this self-contained deck.
{paramlines}
.options reltol=0.0003 abstol=1e-10 vntol=1u method=gear temp=25 tnom=25
{expand(net)}
.control
set wr_singlescale
set wr_vecnames
set numdgt=9
{analysis}
wrdata {name}.dat {vectors}
quit
.endc
.end
""")
    folder = work / name
    folder.mkdir()
    pr = subprocess.run(
        ["ngspice", "-n", "-b", str(deck)], cwd=folder, capture_output=True, text=True
    )
    log = pr.stdout + pr.stderr
    path = folder / (name + ".dat")
    if (
        pr.returncode
        or re.search(
            r"(?im)^\s*(?:error[: ]|fatal|.*(?:timestep too small|simulation\(s\) aborted))",
            log,
        )
        or not path.is_file()
    ):
        raise RuntimeError(f"{name}: {log[-2400:]}")
    with path.open() as f:
        keys = f.readline().lower().split()
        data = [tuple(map(float, line.split())) for line in f if line.strip()]
    if not data or any(
        len(row) != len(keys) or not all(map(math.isfinite, row)) for row in data
    ):
        raise ValueError(f"{name}: incomplete data")
    end = {
        "transient": .032 if opts.get("host_suspend") else .025,
        "loop": 1e6,
        "switching": 0.00024,
        "cc": 1.40,
        "ntc": 9,
        "dc": 1,
        "copper": 1,
    }[typ]
    if abs(data[-1][0] - end) > max(1e-12, 1e-7 * abs(end)):
        raise RuntimeError(f"{name} stopped at {data[-1][0]}, expected {end}")
    from results import summarize, write_wave

    metrics = summarize(typ, keys, data, p)
    wave = out / "waveforms" / (name + ".csv")
    write_wave(wave, typ, keys, data)
    return name, {
        "bench": typ,
        "points": len(data),
        "parameters": opts,
        "measurements": metrics,
        "deck_sha256": digest(deck),
        "wave_sha256": digest(wave),
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--out", type=Path, default=DEFAULT_OUT)
    ap.add_argument(
        "--netlist", type=Path, help="XML exported from the active KiCad schematic"
    )
    ap.add_argument(
        "--pcb-network", type=Path, help="PCB resistor network exported by pcb_feed.py"
    )
    ap.add_argument("--jobs", type=int, default=3)
    ap.add_argument(
        "--case",
        action="append",
        help="Run selected case(s); use a separate --out for subsets",
    )
    ap.add_argument(
        "--step-scale",
        type=float,
        default=1,
        help="Multiply transient print and maximum internal timestep",
    )
    args = ap.parse_args()
    if (args.case or args.step_scale != 1) and args.out.resolve() == DEFAULT_OUT:
        ap.error("Use a separate --out for a subset or convergence run")
    if args.step_scale <= 0 or args.jobs < 1:
        ap.error("jobs and step-scale must be positive")
    out = args.out.resolve()
    for sub in ("decks", "waveforms"):
        (out / sub).mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(prefix="hispark-spice-") as tmp:
        work = Path(tmp)
        xml, hashes, origin = board_input(args.netlist, work)
        params, downstream = load_board(xml)
        # Preserve the exact KiCad input, including its export timestamp, for half-step replay.
        if xml.resolve() != out / "netlist.xml":
            shutil.copyfile(xml, out / "netlist.xml")
        cases = [tran_case(*c) for c in TRANSIENTS] + list(other_cases(params))
        runs = {}
        network = args.pcb_network or DEFAULT_OUT / "pcb_feed.inc"
        copper_cases = {"pcb_feed_20c", "pcb_feed_60c"}
        board_cases = {name for name in (args.case or []) if name.startswith("pcb_")}
        need_equivalent = not args.case or bool(board_cases - copper_cases)
        if not network.is_file() and (not args.case or board_cases):
            ap.error(
                "Export SYS_3V3 with pcb_feed.py first, then pass its output with --pcb-network"
            )
        if args.pcb_network or network.is_file():
            copper = network.read_text()
            board = CAD / "HiSpark-Badge.kicad_pcb"
            hashes[project_path(board)] = digest(board)
            if copper.splitlines()[0] != f"* board_sha256 {digest(board)}":
                raise ValueError("PCB changed. Re-export its rail with pcb_feed.py")
            usb = next((line for line in copper.splitlines() if line.startswith("* usb_path_ohms_20c ")), None)
            if usb is None:
                raise ValueError("Re-export the board including both USB supply paths")
            params.update(json.loads(usb.removeprefix("* usb_path_ohms_20c ")))
            for temp in (20, 60):
                code = f"pcb_feed_{temp}c"
                if (
                    args.case
                    and code not in args.case
                    and not (temp == 60 and need_equivalent)
                ):
                    continue
                fixture = (
                    code,
                    "copper",
                    {"temp_factor": 1 + 0.00393 * (temp - 20)},
                    copper,
                    "dc Vsplit 0 1 0.05",
                    "v(drop9) v(drop22) v(drop_epd)",
                )
                n, r = run_case(fixture, params, out, work, args.step_scale)
                runs[n] = r
            if need_equivalent:
                drops = runs["pcb_feed_60c"]["measurements"]
                # The module's 3.16 V limit applies to VDD33 at pin 9. Pin 22 is VDDIO.
                layout = {"rtrace": drops["drop9_max_v"] / 0.720}
                corner = layout | {
                    "ref5": 0.478,
                    "k5top": 0.99,
                    "k5bot": 1.001,
                    "ref3": 0.588,
                    "k3top": 0.999,
                    "k3bot": 1.001,
                }
                high = layout | {
                    "ref3": 0.612,
                    "k3top": 1.001,
                    "k3bot": 0.999,
                    "ref5": 0.510,
                    "k5top": 1.01,
                    "k5bot": 0.999,
                }
                slow_loop = {
                    "cap_scale": 0.35,
                    "f5eq": 4e3,
                    "f3eq": 6e3,
                    "esr5": 0.025,
                    "esr3": 0.025,
                }
                # Initial 0.1% plus independent 25 ppm/K for a 60 K excursion.
                # X7R: add tolerance/temperature/DC bias sensitivity at ~2.7 V.
                extreme_low = {"k3top": 0.9975, "k3bot": 1.0025, "kff_r": 1.01, "kff_c": 0.75}
                extreme_high = {"k3top": 1.0025, "k3bot": 0.9975, "kff_r": 1.01, "kff_c": 0.75}
                configs = {
                    "pcb_nominal": layout,
                    "pcb_low_setpoint": corner,
                    "pcb_low_slow_edge": corner | {"edge_us": 100},
                    "pcb_high_setpoint": high,
                    "pcb_low_slow_loop": corner | slow_loop,
                    "pcb_high_slow_loop": high | slow_loop,
                    "pcb_cold_tolerance_low": corner | slow_loop | extreme_low,
                    "pcb_cold_tolerance_high": high | slow_loop | extreme_high,
                    "pcb_3khz_low": corner | slow_loop | extreme_low | {"f3eq": 3e3},
                    "pcb_3khz_high": high | slow_loop | extreme_high | {"f3eq": 3e3},
                    "pcb_3khz_cap20": corner | slow_loop | extreme_low | {"f3eq": 3e3, "c210_relative": 0.20/0.35},
                    "pcb_25khz_lowcap": layout | slow_loop | {"f3eq": 25e3},
                    "pcb_usb_weak": layout | {"pack_v": 0, "has_pack": 0, "usb_v": 4.75,
                                              "cable_r": 0.20, "ilim_scale": 0.80},
                }
                for label, f3, cap, esr in [
                    ("3k_35", 3e3, 0.35, 0.025), ("6k_35", 6e3, 0.35, 0.025),
                    ("14k_65", 14e3, 0.65, 0.012), ("25k_100", 25e3, 1, 0.012),
                    ("25k_35", 25e3, 0.35, 0.025), ("25k_weak_c210", 25e3, 0.35, 0.025),
                ]:
                    cases.append((
                        "pcb_loop_" + label, "loop",
                        layout | {"f3eq": f3, "cap_scale": cap, "esr3": esr, "kff_c": 1,
                                  "c210_relative": 0.20 / 0.35 if label == "25k_weak_c210" else 1},
                        ".include loop.inc",
                        "ac dec 120 100 1meg\nlet gain_db = db(v(ret))\nlet phase_deg = 180/pi*cph(v(ret))",
                        "gain_db phase_deg",
                    ))
                configs["pcb_usb_weak_tolerance"] = configs["pcb_usb_weak"] | {
                    "rpass": .13, "rguard": .110, "usb_tfac": 1.1572,
                }
                for label, config in configs.items():
                    cases.append(tran_case(label, "early" if label.startswith("pcb_usb_weak") else "off", 0.100, 0.720, config))
            if network.resolve() != (out / "pcb_feed.inc").resolve():
                shutil.copyfile(network, out / "pcb_feed.inc")
        if args.case:
            selected = set(args.case)
            if selected - {c[0] for c in cases} - runs.keys():
                ap.error("Unknown case ID or missing PCB netlist")
            cases = [c for c in cases if c[0] in selected]
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = [
                pool.submit(run_case, c, params, out, work, args.step_scale)
                for c in cases
            ]
            runs.update(f.result() for f in futures)
        version = subprocess.check_output(["ngspice", "--version"], text=True)
        meta = {
            "simulator": re.search(r"ngspice-\d+", version)[0],
            "netlist_provenance": origin,
            "netlist_sha256": digest(xml),
            "cad_sha256": hashes,
            "model_sha256": {
                p.name: digest(p)
                for p in sorted(
                    [
                        *HERE.glob("*.inc"),
                        HERE / "run.py",
                        HERE / "results.py",
                        HERE / "pcb_feed.py",
                    ]
                )
            },
            "fitted_downstream_shunts": downstream,
            "board_parameters": params,
            "step_scale": args.step_scale,
            "cases": runs,
        }
        (out / "results.json").write_text(
            json.dumps(meta, ensure_ascii=False, indent=2, allow_nan=False) + "\n"
        )
        print(f"{meta['simulator']}: completed {len(runs)} cases in {out}")


if __name__ == "__main__":
    main()
