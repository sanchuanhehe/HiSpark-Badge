"""Measurements from native ngspice time points. CSV reduction follows measurement."""

import bisect
import csv
import math


def _cross(x, y, target):
    for i in range(1, len(x)):
        if y[i - 1] < target <= y[i] and y[i] > y[i - 1]:
            return x[i - 1] + (x[i] - x[i - 1]) * (target - y[i - 1]) / (
                y[i] - y[i - 1]
            )
    return None


def summarize(typ, keys, data, params):
    cols = dict(zip(keys, zip(*data)))
    axis = next(iter(cols.values()))

    def window(start, end):
        return slice(bisect.bisect_left(axis, start), bisect.bisect_right(axis, end))

    def average(key, start, end):
        cut = window(start, end)
        t = axis[cut]
        y = cols[key][cut]
        return sum((b - a) * (u + v) / 2 for a, b, u, v in zip(t, t[1:], y, y[1:])) / (
            t[-1] - t[0]
        )

    if typ == "loop":
        db, phase = cols["gain_db"], cols["phase_deg"]
        # ngspice uses log-spaced AC points; interpolate magnitude / phase in log frequency.
        rows = []
        for i in range(1, len(axis)):
            if db[i - 1] >= 0 > db[i]:
                f = db[i - 1] / (db[i - 1] - db[i])
                hz = axis[i - 1] * (axis[i] / axis[i - 1]) ** f
                pm = 180 + phase[i - 1] + f * (phase[i] - phase[i - 1])
                rows.append({"crossover_hz": hz, "continuous_margin_deg": pm,
                             "half_pwm_delay_margin_deg": pm - 360 * hz / (2 * 1.5e6)})
        if len(rows) != 1:
            raise ValueError(f"Expected a single gain crossover, measured {rows}")
        return rows[0]

    if typ == "transient":
        mod = cols["v(mod)"]
        mid = cols["v(mid)"]
        en = cols["v(en3)"]

        def outside_us(start, end, threshold, under):
            # Integrate the time outside the limit, interpolating both window and threshold crossings.
            length = 0.0
            for i in range(
                max(1, bisect.bisect_left(axis, start)),
                min(len(axis), bisect.bisect_right(axis, end) + 1),
            ):
                t0, t1 = axis[i - 1], axis[i]
                left, right = max(start, t0), min(end, t1)
                if right <= left:
                    continue
                slope = (mod[i] - mod[i - 1]) / (t1 - t0)
                sign = 1 if under else -1
                a = sign * (threshold - mod[i - 1] - slope * (left - t0))
                b = sign * (threshold - mod[i - 1] - slope * (right - t0))
                if a > 0 and b > 0:
                    length += right - left
                elif (a > 0) != (b > 0):
                    length += (right - left) * max(a, b) / abs(a - b)
            return length * 1e6

        def crossing(values, threshold):
            t = _cross(axis, values, threshold)
            return t * 1e3 if t is not None else None

        metrics = {
            "t_mid_4v5_ms": crossing(mid, 4.5),
            "t_buck_en_ms": crossing(en, params["en_trip"]),
            "t_module_3v16_ms": crossing(mod, 3.16),
            "t_module_3v0_ms": crossing(mod, 3.0),
            "step_below_3v16_us": outside_us(0.014, 0.022, 3.16, True),
            "release_above_3v46_us": outside_us(0.022, 0.025, 3.46, False),
        }
        for label, x, y in [
            ("step", 0.014, 0.0145),
            ("held", 0.0188, 0.0197),
            ("unplug", 0.020, 0.0219),
            ("release", 0.022, 0.0225),
        ]:
            cut = window(x, y)
            metrics[label + "_mod_min_v"] = min(mod[cut])
            metrics[label + "_mod_max_v"] = max(mod[cut])
            metrics[label + "_mid_min_v"] = min(mid[cut])
        for tag, a, b in [
            ("before", 0.0025, 0.0035) if params.get("host_config") else ("before", 0.0065, 0.0075),
            ("restored", .030, .031) if params.get("host_suspend") else ("restored", .024, .0249),
            ("charging", 0.0132, 0.0138),
            ("peak", 0.0188, 0.0197),
            ("unplug", 0.0212, 0.0218),
        ]:
            for key, label in [
                ("v(raw)", "raw_v"),
                ("v(mid)", "mid_v"),
                ("v(mod)", "mod_v"),
                ("i(vpack)", "pack_a"),
                ("i(vusense)", "usb_branch_a"),
                ("v(vbus)", "connector_v"),
                ("v(ichg)", "charge_a"),
                ("v(cc_high_n)", "cc_high_n_v"),
                ("v(allow)", "allow_v"),
                ("v(low_allow)", "low_allow_v"),
                ("v(act_n)", "act_n_v"),
            ]:
                metrics[tag + "_" + label] = average(key, a, b)
            metrics[tag + "_port_a"] = -average("i(vbus)", a, b)
            metrics[tag + "_port_max_a"] = -min(cols["i(vbus)"][window(a, b)])
        if params.get("host_config"):
            metrics["post_config_port_max_a"] = -min(cols["i(vbus)"][window(.00401, axis[-1])])
        if params.get("host_suspend") and (params["rp"] == 56e3 or params.get("cc_downgrade")):
            last = .017 if params.get("cc_downgrade") else .016
            limits = window(last, .0224)
            times_over = [t for t, i in zip(axis[limits], cols["i(vbus)"][limits]) if -i >= .0025]
            metrics["suspend_settle_from_status_ms"] = 1000*(max(times_over,default=last)-last)
        metrics["peak_window_max_pack_a"] = max(cols["i(vpack)"][window(0.014, 0.022)])
        metrics["peak_total_usb_a"] = -average("i(vbus)", 0.0188, 0.0197)
        metrics["peak_chg_in_v"] = average("v(chg_in)", 0.0188, 0.0197)
        metrics["peak_actual_load_a"] = average("v(load_cmd)", 0.0188, 0.0197) * min(
            1, max(0, metrics["peak_mod_v"]) / 3
        )
        return metrics
    if typ == "switching":
        common_period = 1 / math.gcd(round(params["fboost"]), round(params["fbuck"]))
        cut = window(axis[-1] - common_period, axis[-1])
        m = {}
        for key, label in [
            ("v(mid)", "mid"),
            ("v(mod)", "mod"),
            ("i(l201)", "boost"),
            ("i(l202)", "buck"),
        ]:
            v = cols[key][cut]
            m[label + "_pp"] = max(v) - min(v)
            m[label + "_max"] = max(v)
            m[label + "_min"] = min(v)
            m[label + "_mean"] = average(key, axis[-1] - common_period, axis[-1])
        m["period_s"] = common_period
        return m
    if typ == "cc":
        threshold = _cross(axis, cols["v(allow)"], 1.4)
        if threshold is None:
            raise ValueError("CC comparator never asserted")

        def granted(v):
            return cols["v(allow)"][bisect.bisect_left(axis, v)] >= 1.4

        return {
            "trip_v": threshold,
            "shunt_bias_a": cols["i(vshunt)"][-1],
            "divider_v": cols["v(cc_ref)"][-1],
            "default_612mv": granted(0.612),
            "advert_746mv": granted(0.746),
            "advert_836mv": granted(0.836),
            "advert_1369mv": granted(1.369),
        }
    if typ == "ntc":
        r = cols["v(rohm)"]
        v = cols["v(sense)"]
        return {
            "hot_resistance_ohm": _cross(r, v, 0.35 * 5),
            "cold_resistance_ohm": _cross(r, v, 0.765 * 5),
            "short_v": v[0],
            "nominal_v": v[bisect.bisect_left(axis, 4)],
            "open_v": v[-1],
            "enabled_short_nominal_open": [
                int(cols["v(ok)"][i]) for i in (0, bisect.bisect_left(axis, 4), -1)
            ],
        }
    if typ == "copper":
        result = {}
        for label in ("drop9", "drop22", "drop_epd"):
            values = cols[f"v({label})"]
            result[label + "_min_v"] = min(values)
            result[label + "_max_v"] = max(values)
            result[label + "_at_half_v"] = values[bisect.bisect_left(axis, 0.5)]
        return result
    return {k: v[-1] for k, v in cols.items() if k.startswith("v(")}


def write_wave(path, typ, keys, data):
    # Preserve every native point at the load and USB edges and in the switching test's plotted cycle.
    pitch = {
        "transient": 10e-6,
        "switching": 4e-9,
        "cc": 0.002,
        "ntc": 0.012,
        "dc": 0,
        "copper": 0,
        "loop": 0,
    }[typ]
    last = -math.inf
    with path.open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(keys)
        for i, row in enumerate(data):
            t = row[0]
            edge = typ == "transient" and any(
                -20e-6 < t - e < 200e-6 for e in (0.014, 0.020, 0.022)
            )
            if i in (0, len(data) - 1) or edge or t - last >= pitch:
                writer.writerow([f"{n:.10g}" for n in row])
                last = t
