"""Check delivered decks and cross-check ngspice against independent circuit estimates."""

import argparse
import json
import math
import subprocess
import sys
import tempfile
from pathlib import Path

from run import DEFAULT_OUT, HERE, ROOT, digest

REFINE = (
    "pcb_nominal",
    "pcb_low_setpoint",
    "pcb_low_slow_edge",
    "pcb_high_setpoint",
    "pcb_low_slow_loop",
    "pcb_high_slow_loop",
    "pcb_cold_tolerance_low",
    "pcb_cold_tolerance_high",
    "pcb_3khz_low",
    "pcb_3khz_high",
    "pcb_25khz_lowcap",
    "pcb_usb_weak",
    "pcb_3khz_cap20",
    "low_pack_limit",
    "usb_battery",
    "usb_only",
    "pwm_2v7_corner",
    "rail_high_corner",
    "pc_config",
    "pc_limit_upper",
    "pc_suspend_resume",
    "cc_downgrade_active",
    "cc_downgrade_suspended",
    "cc_only_tolerance",
    "pcb_usb_weak_tolerance",
    "cc_high_data_suspend",
)


def check_files(data, folder):
    if digest(folder / "netlist.xml") != data["netlist_sha256"]:
        raise ValueError("KiCad XML does not match the simulation input")
    for relative, checksum in data["cad_sha256"].items():
        if digest(ROOT / relative) != checksum:
            raise ValueError(f"CAD file changed: {relative}")
    for name, checksum in data["model_sha256"].items():
        if digest(HERE / name) != checksum:
            raise ValueError(f"Model changed: {name}")
    for name, c in data["cases"].items():
        deck = folder / "decks" / (name + ".cir")
        wave = folder / "waveforms" / (name + ".csv")
        if digest(deck) != c["deck_sha256"] or digest(wave) != c["wave_sha256"]:
            raise ValueError(f"File mismatch: {name}")
        if "\n.include" in deck.read_text().lower() or c["points"] < 2:
            raise ValueError(f"Missing samples or external dependency: {name}")


def verify(out, fine_dir):
    base_file = out / "results.json"
    fine_file = fine_dir / "results.json"
    base = json.loads(base_file.read_text())
    fine = json.loads(fine_file.read_text())
    check_files(base, out)
    check_files(fine, fine_dir)
    if digest(out / "pcb_feed.inc") != digest(fine_dir / "pcb_feed.inc"):
        raise ValueError("Refinement used a different copper network")
    if (base["step_scale"], fine["step_scale"]) != (1, 0.5):
        raise ValueError("Expected nominal and half-step runs")
    if any(
        base[key] != fine[key]
        for key in (
            "simulator",
            "netlist_sha256",
            "cad_sha256",
            "model_sha256",
            "board_parameters",
        )
    ):
        raise ValueError("Refinement used a different design or model")
    p = base["board_parameters"]
    cases = base["cases"]
    m = {k: c["measurements"] for k, c in cases.items()}
    checks = {}

    def close(name, value, target, tol):
        if not math.isclose(value, target, rel_tol=0, abs_tol=tol):
            raise ValueError(
                f"{name}: got {value}, expected {target} with tolerance {tol}"
            )
        checks[name] = {"ngspice": value, "independent": target, "tolerance": tol}

    for i, (fb5, fb3, rt, rb) in enumerate(
        [(0.478, 0.588, 0.99, 1.01), (0.495, 0.60, 1, 1), (0.510, 0.612, 1.01, 0.99)]
    ):
        for key, ref, top, bottom in [
            ("a", fb5, "p_r207", "p_r208"),
            ("b", fb3, "p_r202", "p_r204"),
        ]:
            close(
                f"feedback_{key}{i}_V",
                m["setpoints"][f"v({key}{i})"],
                ref * (1 + (1 + (rt - 1) / (10 if key == "b" else 1)) * p[top]
                       / ((1 + (rb - 1) / 10) * p[bottom])),
                10e-6,
            )
    high_limit = 39 / (p["p_r107"] / 1000 + 3)
    low_limit = .017 + .0103*p["p_r113"]/1000
    if any(m[n]["peak_usb_branch_a"] > high_limit * cases[n]["parameters"]["ilim_scale"] + low_limit + .002
           for n in ("usb_only", "usb_only_weak", "usb_limit_stress", "usb_battery")):
        raise ValueError("USB pass current exceeded its modeled ILIM")
    for n in ("usb_only", "usb_only_weak", "usb_3a_cc", "pcb_usb_weak", "pcb_usb_weak_tolerance", "cc_full_load_start", "cc_high_data_suspend"):
        if m[n]["held_mod_min_v"] < 3.16 or not 0 < m[n]["peak_total_usb_a"] < 1.5:
            raise ValueError(f"{n}: source or module outside pilot envelope")
    if m["usb_default_no_pack"]["held_mod_max_v"] > 0.1:
        raise ValueError("Default host enabled the badge rail without a battery")
    for n in ("cc_low", "cc_high", "cc_low_flip", "cc_high_flip"):
        if not 0.612 < m[n]["trip_v"] < 0.746 or m[n]["shunt_bias_a"] < 80e-6:
            raise ValueError(f"{n}: Type-C threshold or shunt bias out of range")
    for n in ("pcb_low_slow_loop", "pcb_high_slow_loop", "pcb_cold_tolerance_low",
              "pcb_cold_tolerance_high", "pcb_3khz_low", "pcb_3khz_high"):
        if m[n]["step_below_3v16_us"] > 0.1 or m[n]["release_above_3v46_us"] > 0.1:
            raise ValueError(f"{n}: module supply outside pilot limits")

    close(
        "low_load_charge_A",
        -m["usb_battery"]["charging_pack_a"],
        1000 / p["p_r104"],
        0.001,
    )
    if (
        not m["usb_battery"]["peak_pack_a"] < m["usb_battery"]["unplug_pack_a"]
        or m["host_battery"]["peak_usb_branch_a"] > 1e-5
    ):
        raise ValueError(
            "USB/battery supplement or default-host isolation check failed"
        )
    for name in ("pc_config", "pc_limit_upper", "pc_limit_lower"):
        row = m[name]
        if not (row["before_port_max_a"] < .100 and row["before_allow_v"] < .4
                and row["charging_pack_a"] < -.12 and row["peak_pack_a"] > .02
                and row["restored_pack_a"] < -.12 and row["post_config_port_max_a"] < .5
                and row["peak_cc_high_n_v"] > 2.5 and row["peak_allow_v"] < .4 and row["held_mod_min_v"] >= 3.16):
            raise ValueError(f"{name}: default-port sequence or total current")
    for name in ("pc_suspend_resume", "cc_downgrade_suspended"):
        row = m[name]
        if (row["unplug_port_max_a"] >= .0025 or row["peak_low_allow_v"] > .4
                or row["unplug_pack_a"] < .05 or row["restored_pack_a"] > -.12):
            raise ValueError(f"{name}: suspend or downgrade did not release VBUS")
    if m["cc_high_data_suspend"]["peak_allow_v"] < 1.4 or m["cc_high_data_suspend"]["peak_act_n_v"] < 2:
        raise ValueError("High-current Type-C supply lost during USB data suspend")
    if m["cc_only_tolerance"]["held_mod_min_v"] < 3.16:
        raise ValueError("Weak high-current source failed 720 mA without battery")
    if m["cc_downgrade_active"]["peak_port_max_a"] >= .5 or m["cc_downgrade_active"]["peak_pack_a"] <= .02:
        raise ValueError("Active Type-C downgrade failed to select the host limit")
    if m["cc_downgrade_suspended"]["charging_cc_high_n_v"] > .4:
        raise ValueError("CC-qualified parallel branch never enabled")
    close("CC_orientation_V", m["cc_nom_1"]["trip_v"], m["cc_nom_2"]["trip_v"], 1e-8)
    close(
        "CC_typical_divider_V",
        m["cc_nom_1"]["trip_v"],
        1.25 * p["p_r111"] / (p["p_r110"] + p["p_r111"]),
        0.0003,
    )
    for field, fraction in (("hot", 0.35), ("cold", 0.765)):
        close(
            f"NTC_{field}_ohm",
            m["ntc_window"][field + "_resistance_ohm"],
            p["p_r105"] * fraction / (1 - fraction) - p["p_r106"],
            1,
        )
    if m["ntc_window"]["enabled_short_nominal_open"] != [0, 1, 0]:
        raise ValueError("NTC fault matrix changed")
    for pad in ("9", "22", "_epd"):
        key = "drop" + pad + "_max_v"
        close(
            "copper_temperature_ratio" + pad,
            m["pcb_feed_60c"][key] / m["pcb_feed_20c"][key],
            1 + 0.00393 * 40,
            1e-5,
        )
    close("usb_stress_limit_A", m["usb_limit_stress"]["peak_usb_branch_a"],
          high_limit * cases["usb_limit_stress"]["parameters"]["ilim_scale"] + low_limit + .0005, 0.0015)
    for name in (k for k in m if k.startswith("pcb_loop_")):
        loop = m[name]
        close(name + "_sampling_delay_deg",
              loop["continuous_margin_deg"] - loop["half_pwm_delay_margin_deg"],
              180 * loop["crossover_hz"] / 1.5e6, 1e-8)
    for name in ("pwm_3v7", "pwm_2v7", "pwm_2v7_corner"):
        opts = cases[name]["parameters"]
        for coil, rail, frequency, duty, voltage in [
            (
                "l201",
                "boost",
                "fboost",
                "dbst",
                opts["vin"] - m[name]["boost_mean"] * (0.10 + opts["rl"]),
            ),
            (
                "l202",
                "buck",
                "fbuck",
                "dbuck",
                m[name]["mid_mean"]
                - opts["vt3"]
                - opts["iload"] * (opts["rhi"] + opts["rl"]),
            ),
        ]:
            ripple = (
                voltage
                * opts[duty]
                / (opts[frequency] * p["p_" + coil] * opts["l_scale"])
            )
            close(
                name + "_" + coil + "_pp_A",
                m[name][rail + "_pp"],
                ripple,
                0.03 * ripple,
            )
    deltas = {}
    for name in REFINE:
        c = cases[name]
        smaller = fine["cases"][name]
        if smaller["parameters"] != c["parameters"] or smaller["points"] <= c["points"]:
            raise ValueError(f"{name}: wrong refinement configuration")
        keys = (
            ("boost_max", "buck_max", "mid_pp", "mod_pp")
            if c["bench"] == "switching"
            else (
                "step_mod_min_v",
                "release_mod_max_v",
                "step_below_3v16_us",
                "release_above_3v46_us",
            )
        )
        change = {key: smaller["measurements"][key] - m[name][key] for key in keys}
        for key, delta in change.items():
            if key.endswith("_us"):
                limit = 1.0
            elif name == "usb_only":
                limit = 0.03
            else:
                limit = 0.0005
            if abs(delta) > limit:
                raise ValueError(
                    f"{name} {key}: step refinement changed the result by {delta}"
                )
        deltas[name] = change
    return {
        "base_results_sha256": digest(base_file),
        "half_step_results_sha256": digest(fine_file),
        "extracted_network_sha256": digest(out / "pcb_feed.inc"),
        "cases": len(cases),
        "raw_points": sum(c["points"] for c in cases.values()),
        "validated_decks_and_waveforms": len(cases),
        "independent_checks": checks,
        "half_step_minus_base": deltas,
        "usb_power_at_5V_W": 5 * (high_limit + low_limit),
        "pilot_output_W": 0.720 * 0.6 * (1 + p["p_r202"] / p["p_r204"]),
        "CC_1p5A_current_source_example_V": 180e-6 * 0.92 * p["p_r502"] * 0.99,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT)
    parser.add_argument(
        "--refined", type=Path, help="Existing half-step output, otherwise run it"
    )
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="hispark-half-step-") as temp:
        folder = args.refined or Path(temp)
        if args.refined is None:
            cmd = [
                sys.executable,
                str(HERE / "run.py"),
                "--out",
                str(folder),
                "--netlist",
                str(args.out / "netlist.xml"),
                "--pcb-network",
                str(args.out / "pcb_feed.inc"),
                "--step-scale",
                "0.5",
            ]
            for case in REFINE:
                cmd.extend(["--case", case])
            subprocess.run(cmd, check=True)
        result = verify(args.out, folder)
    (args.out / "verification.json").write_text(
        json.dumps(result, indent=2, allow_nan=False) + "\n"
    )
    print(
        f"{result['cases']} cases, {len(result['independent_checks'])} independent comparisons, {len(REFINE)} step refinements"
    )


if __name__ == "__main__":
    main()
