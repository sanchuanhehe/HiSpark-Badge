"""Run with KiCad 10's bundled Python: pcb_feed.py BOARD OUTPUT.inc. Read-only."""

import argparse
from collections import defaultdict
import hashlib
import json
import math
import os
from pathlib import Path
import re
import sys
import pcbnew as pcb

LAYERS = [pcb.F_Cu, pcb.In1_Cu, pcb.In2_Cu, pcb.B_Cu]
NAMES = ["F.Cu", "In1.Cu", "In2.Cu", "B.Cu"]
RHO = 1.724e-5  # Ohm mm at 20 C
PLATING = 0.025  # mm assumed; finished barrel wall thickness is not in the CAD


def xy(v):
    return v.x / 1e6, v.y / 1e6


def project(p, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    u = max(0, min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / (dx * dx + dy * dy)))
    return u, math.dist(p, (a[0] + u * dx, a[1] + u * dy))


def cross(a, b):
    return a[0] * b[1] - a[1] * b[0]


def sub(a, b):
    return a[0] - b[0], a[1] - b[1]


def trace_contacts(ab, cd, reach):
    a, b = ab
    c, d = cd
    u, v = sub(b, a), sub(d, c)
    den = cross(u, v)
    if abs(den) > 1e-12:
        t = cross(sub(c, a), v) / den
        s = cross(sub(c, a), u) / den
        if 0 <= t <= 1 and 0 <= s <= 1:
            return [(t, s)]
    candidates = []
    for t, p in enumerate(ab):
        s, gap = project(p, c, d)
        if gap <= reach:
            candidates.append((gap, t, s))
    for s, p in enumerate(cd):
        t, gap = project(p, a, b)
        if gap <= reach:
            candidates.append((gap, t, s))
    # Each resistive strip runs to its closest contact; do not make a finite overlap a long ideal short.
    return [min(candidates)[1:]] if candidates else []


def stackup(board_file):
    data = board_file.read_text()
    s = data.split("(stackup", 1)[1].split("(copper_finish", 1)[0]
    entries = re.findall(
        r'\(layer "([^"]+)"\s*\(type "([^"]+)"\)\s*\(thickness ([\d.]+)\)', s
    )
    depth = 0
    th = {}
    z = {}
    for name, kind, thick in entries:
        width = float(thick)
        if name in NAMES:
            th[name] = width
            z[name] = depth + width / 2
        depth += width
    if set(th) != set(NAMES):
        raise ValueError("Unknown four-layer stack")
    return th, z


class Nodes:
    def __init__(self):
        self.parent = {}

    def root(self, k):
        while (p := self.parent.get(k, k)) != k:
            self.parent[k] = self.parent.get(p, p)
            k = self.parent[k]
        return k

    def join(self, a, b):
        a, b = self.root(a), self.root(b)
        if a != b:
            self.parent[max(a, b)] = min(a, b)


def extract_rail(b, c, ct, z, net):
    if any(not area.GetIsRuleArea() and area.GetNetname() == net for area in b.Zones()):
        raise ValueError(
            "Rail includes solid copper zones; use a sheet-resistance field solver"
        )
    copper = dict(
        sorted((x.m_Uuid.AsString(), x) for x in b.GetTracks() if x.GetNetname() == net)
    )
    tracks = {u: x for u, x in copper.items() if not isinstance(x, pcb.PCB_VIA)}
    if any(isinstance(x, pcb.PCB_ARC) for x in tracks.values()):
        raise ValueError("Curved centerline encountered")
    vias = {u: x for u, x in copper.items() if isinstance(x, pcb.PCB_VIA)}
    pads = {
        p.m_Uuid.AsString(): p
        for f in b.GetFootprints()
        for p in f.Pads()
        if p.GetNetname() == net
    }
    line = {u: (xy(t.GetStart()), xy(t.GetEnd())) for u, t in tracks.items()}
    splits = {u: {0.0, 1.0} for u in tracks}
    groups = Nodes()
    resistors = []

    def tr(u, f):
        tick = round(float(f) * 100000000)
        splits[u].add(tick / 100000000)
        return "t" + u + "/" + str(tick)

    def vn(u, layer):
        return "v" + u + "/" + str(layer)

    def padnode(p):
        return "p" + p.m_Uuid.AsString()

    for u, t in tracks.items():
        a, bb = line[u]
        layer = t.GetLayer()
        for v, other in vias.items():
            f, dist = project(xy(other.GetPosition()), a, bb)
            if dist <= (t.GetWidth() + other.GetWidth(layer)) / 2e6 + 0.000001:
                groups.join(tr(u, f), vn(v, layer))
        for v, other in tracks.items():
            if v > u and other.GetLayer() == layer:
                for f, g in trace_contacts(
                    (a, bb), line[v], (t.GetWidth() + other.GetWidth()) / 2e6 + 0.00001
                ):
                    groups.join(tr(u, f), tr(v, g))
        for p in c.GetConnectedPads(t):
            if p.GetNetname() != net or not p.GetLayerSet().Contains(layer):
                continue
            f, _ = project(xy(p.GetPosition()), a, bb)
            groups.join(tr(u, f), padnode(p))
            for k, pt in enumerate((t.GetStart(), t.GetEnd())):
                if p.HitTest(pt):
                    groups.join(tr(u, float(k)), padnode(p))
    for u, t in tracks.items():
        total = (
            math.dist(*line[u])
            * RHO
            / (ct[b.GetLayerName(t.GetLayer())] * pcb.ToMM(t.GetWidth()))
        )
        ordered = sorted(splits[u])
        for x, y in zip(ordered, ordered[1:]):
            if total * (y - x) < 1e-8:
                groups.join(tr(u, x), tr(u, y))
            else:
                resistors.append((tr(u, x), tr(u, y), total * (y - x)))
    for u, v in vias.items():
        drill = pcb.ToMM(v.GetDrillValue())
        area = math.pi * PLATING * (drill + PLATING)
        for l1, l2 in zip(LAYERS, LAYERS[1:]):
            length = z[b.GetLayerName(l2)] - z[b.GetLayerName(l1)]
            resistors.append((vn(u, l1), vn(u, l2), RHO * length / area))
        for p in c.GetConnectedPads(v):
            if p.GetNetname() == net:
                for layer in LAYERS:
                    if p.GetLayerSet().Contains(layer):
                        groups.join(vn(u, layer), padnode(p))
    for p in pads.values():
        for other in c.GetConnectedPads(p):
            if other.GetNetname() == net:
                groups.join(padnode(p), padnode(other))
    rlist = []
    indexes = {}

    def node(k):
        root = groups.root(k)
        if root not in indexes:
            indexes[root] = "j" + str(len(indexes) + 1)
        return indexes[root]

    for a, bb, res in resistors:
        n1, n2 = node(a), node(bb)
        if n1 != n2:
            rlist.append((n1, n2, res))
    all_pins = {
        p.GetParentFootprint().GetReference() + "." + p.GetNumber(): node(padnode(p))
        for p in pads.values()
    }
    # Independently require one connected component including every rail pad.
    reachable = Nodes()
    for a, bb, _ in rlist:
        reachable.join(a, bb)
    clusters = defaultdict(list)
    for pin, n in all_pins.items():
        clusters[reachable.root(n)].append(pin)
    if len(clusters) != 1:
        raise ValueError(f"Extracted rail is disconnected: {list(clusters.values())}")
    return rlist, all_pins, len(tracks), len(vias)


def resistance(edges, ports, source, sink):
    # One amp through a grounded resistive network. Parallel USB connector pins
    # are tied by the plug. Eliminate internal nodes using positive conductances.
    ends = {ports[pin] for pin in source}
    target = ports[sink]
    if target in ends:
        return 0.0
    graph = defaultdict(dict)
    def connect(a, b, g):
        if a != b:
            graph[a][b] = graph[a].get(b, 0) + g
            graph[b][a] = graph[b].get(a, 0) + g
    for a, b, r in edges:
        connect("source" if a in ends else a, "source" if b in ends else b, 1/r)
    while True:
        candidates = [n for n in graph if n not in ("source", target)]
        if not candidates:
            break
        n = min(candidates, key=lambda p: (len(graph[p]), p))
        neighbors = list(graph.pop(n).items())
        total = sum(g for _, g in neighbors)
        for i, (a, ga) in enumerate(neighbors):
            del graph[a][n]
            for b, gb in neighbors[i+1:]:
                connect(a, b, ga*gb/total)
    return 1/graph["source"][target]


def usb_resistances(b, c, ct, z):
    data = {}
    for name, rail, common, hi, lo in [
        ("vbus", "VBUS_5V", ["J501.A4B9","J501.B4A9"], "U102.1", "U106.1"),
        ("chg", "/USB charging and power path/CHG_IN", ["U101.2"], "U102.5", "U105.5"),
    ]:
        edges, pins, _, _ = extract_rail(b, c, ct, z, rail)
        # Short all connector VBUS lands for all three pairwise measurements.
        if len(common) > 1:
            root = pins[common[0]]
            joined = {pins[pin] for pin in common}
            edges = [(root if a in joined else a, root if d in joined else d, r) for a,d,r in edges]
            pins = {pin:root if node in joined else node for pin,node in pins.items()}
        ch = resistance(edges,pins,common,hi)
        cl = resistance(edges,pins,common,lo)
        hl = resistance(edges,pins,[hi],lo)
        arms = [(ch+cl-hl)/2, (ch+hl-cl)/2, (cl+hl-ch)/2]
        if min(arms) < -1e-8:
            raise ValueError(f"Non-passive USB rail reduction: {rail}, {arms}")
        for side, r in zip(("common","high","low"),arms):
            data[f"r_{name}_{side}"] = round(max(0,r),8)
    edges,pins,_,_ = extract_rail(b,c,ct,z,"/USB charging and power path/USB_GATED")
    data["r_low_feed"] = round(resistance(edges,pins,["U106.5"],"U105.4"),8)
    return data


def generate(board_file, output):
    b = pcb.LoadBoard(str(board_file))
    b.BuildConnectivity()
    c = b.GetConnectivity()
    ct, z = stackup(board_file)
    usb = usb_resistances(b, c, ct, z)
    rlist, all_pins, track_count, via_count = extract_rail(b, c, ct, z, "SYS_3V3")
    src, sense, n9, n22, epd = (
        all_pins[k] for k in ["L202.2", "R202.1", "U301.9", "U301.22", "U401.A2"]
    )
    # Vsplit sweeps the module pin current split while 100 mA is at the screen and 20 mA at pad 9.
    lines = [
        f"* board_sha256 {hashlib.sha256(board_file.read_bytes()).hexdigest()}",
        "* usb_path_ohms_20c " + json.dumps(usb, sort_keys=True),
        f"* SYS_3V3: {track_count} straight tracks, {via_count} vias, {len(all_pins)} pads; ideal GND.",
        f"* Copper thickness (mm) {ct}, via barrel wall {PLATING} mm (assumed).",
        f"* L202.2 {src}; R202.1 {sense}; U301.9 {n9}; U301.22 {n22}; U401.A2 {epd}.",
    ]
    for i, (a, bb, r) in enumerate(rlist):
        lines.append(f"Rcu{i + 1} {a} {bb} {{{r:.10g}*temp_factor}}")
    lines.extend(
        [
            "Vsplit frac 0 0",
            f"Edrive {src} 0 0 {sense} 1e7",
            f"Bload9 {n9} 0 I=0.02+0.60*v(frac)",
            f"Bload22 {n22} 0 I=0.60*(1-v(frac))",
            f"Ipanel {epd} 0 0.1",
            f"Ed9 drop9 0 {sense} {n9} 1",
            f"Ed22 drop22 0 {sense} {n22} 1",
            f"Ede drop_epd 0 {sense} {epd} 1",
        ]
    )
    output.parent.mkdir(exist_ok=True, parents=True)
    output.write_text("\n".join(lines) + "\n")
    print(*lines[:4], sep="\n", flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("board", type=Path)
    ap.add_argument("output", type=Path)
    args = ap.parse_args()
    generate(args.board, args.output)
    sys.stdout.flush()
    os._exit(0)  # KiCad owns the SWIG objects until process exit.
