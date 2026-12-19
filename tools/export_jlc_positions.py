"""从 KiCad 位置表、板上焊盘和工厂 BOM 生成嘉立创坐标。使用 KiCad 10 自带的 Python。"""

import argparse
import cmath
import csv
import math
import re
import sys
from pathlib import Path

import pcbnew as pcb


# 料号对应的贴装零度，均从器件安装面看。第三列是从第一个焊盘指向第二个焊盘的角度。
# 韩下按三针原厂图、冲天按封装顶视图，其余按已复核的立创编号封装。
PAD_AXES = {
    "C77336": ("1", "2", 0),
    "C48971164": ("1", "3", 90),
    "C52676037": ("1", "2", 0),
    "C52016427": ("1", "3", 0),
    "C2856805": ("1", "24", 0),
    "C319148": ("A1B12", "B1A12", 0),
    "C8545": ("1", "2", 90),
    "C8549": ("1", "2", 90),
    "C91103": ("1", "2", 90),
    "C61840": ("1", "3", 90),
    "C2681570": ("1", "3", 0),
    "C2896624": ("1", "3", 270),
    "C2858287": ("1", "6", 0),
    "C5455585": ("1", "12", 0),
    "C699876": ("1", "3", 90),
    "C41431766": ("1", "4", 0),
    "C487903": ("1", "3", 90),
    "C5153392": ("1", "4", 0),
    "C699554": ("1", "3", 90),
    "C881838": ("1", "8", 90),
    "C478951": ("1", "3", 90),
    "C403706": ("A1", "B1", 0),
    "C53552926": ("1", "10", 0),
    "C2858418": ("1", "18", 90),
    "C52145673": ("1", "3", 0),
}
SYMMETRIC_PACKAGES = {"SXN-SMMS0420", "SCNR4018", "TROQ-RNE3215"}


def rows(path):
    with path.open(encoding="utf-8-sig", newline="") as file:
        return list(csv.DictReader(file))


def xy(position):
    return complex(position.x / 1e6, -position.y / 1e6)


def placement(fp, raw, sku, d601_zero_mark="left"):
    ref = fp.GetReference()
    package = str(fp.GetFPID().GetLibItemName())
    center = complex(float(raw["PosX"]), float(raw["PosY"]))
    angle = float(raw["Rot"])
    on_back = fp.GetLayer() == pcb.B_Cu
    if (abs(center - xy(fp.GetPosition())) > 0.00001 or raw["Package"] != package
            or raw["Side"] != ("bottom" if on_back else "top")):
        raise ValueError(f"{ref}: 位置表与 PCB 不一致，请从同一 PCB 按绝对坐标导出")

    def mounted(vector):
        return complex(-vector.real, vector.imag) if on_back else vector

    symmetric = sku not in PAD_AXES
    if symmetric and package not in SYMMETRIC_PACKAGES and not re.fullmatch(
        r"[RC]_\d{4}_\d{4}Metric", package
    ):
        raise ValueError(f"{ref} {sku}: 需要先复核该料号的贴装零度")
    first, last, zero = PAD_AXES.get(sku, ("1", "2", 0))
    # PH3 的原厂顶视图绿标在左。有些贴片模板的 0° 绿标在右。
    # 只按模板零度修正一次，不更换 GPIO、PCB 焊盘或器件中心。
    if ref == "D601" and sku == "C52676037" and d601_zero_mark == "right":
        zero = 180
    pads = list(fp.Pads())

    def anchor(label):
        points = [xy(p.GetPosition()) for p in pads if p.GetNumber() == label]
        if len(points) != 1:
            raise ValueError(f"{ref}: 无法唯一定位焊盘 {label}")
        return points[0]

    direction = mounted(anchor(last) - anchor(first))
    if not abs(direction):
        raise ValueError(f"{ref}: 两个定位焊盘重合")
    target = (math.degrees(cmath.phase(direction)) - zero) % 360
    period = 180 if symmetric else 360
    if abs(math.remainder(target - angle, period)) > 0.02:
        angle = round(target, 3) % 360
    if sku == "C319148":
        pegs = [xy(p.GetPosition()) for p in pads if p.GetAttribute() == pcb.PAD_ATTRIB_NPTH]
        if len(pegs) != 2 or abs(abs(pegs[0] - pegs[1]) - 5.77) > 0.03:
            raise ValueError(f"{ref}: 星坤 USB-C 定位柱与图纸不符")
        # 星坤贴片库零度下，两定位柱的中点位于器件原点上方 1.22 mm。
        offset = 1.22j * cmath.exp(1j * math.radians(angle))
        center = sum(pegs) / 2 - mounted(offset)
    return [ref, package, f"{center.real:.6f}mm", f"{center.imag:.6f}mm",
            "Bottom" if on_back else "Top", f"{angle:.6f}", fp.GetFieldText("MPN")]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("board", "kicad_positions", "factory_bom", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--d601-zero-mark", choices=("left", "right"), default="left",
                        help="D601 贴片模板顶视图在 0° 时的绿标位置。仅确认绿标在右时选 right。")
    args = parser.parse_args()
    board = pcb.LoadBoard(str(args.board))
    positions = {r["Ref"]: r for r in rows(args.kicad_positions)}
    output = {}
    for row in rows(args.factory_bom):
        refs = [item.strip() for item in row["Designator"].split(",")]
        if len(refs) != int(row["Quantity"]):
            raise ValueError(f"工厂 BOM 数量与位号不符 {refs}")
        for ref in refs:
            fp = board.FindFootprintByReference(ref)
            sku = row["嘉立创编号"]
            if not fp or (fp.GetAttributes() & pcb.FP_DNP) or ref in output:
                raise ValueError(f"工厂 BOM 含缺失、空贴或重复位号 {ref}")
            if (fp.GetFieldText("LCSC") != sku or fp.GetFieldText("MPN") != row["Comment"]
                    or str(fp.GetFPID().GetLibItemName()) != row["Footprint"]):
                raise ValueError(f"{ref}: 工厂 BOM 的料号或封装与 PCB 不一致")
            output[ref] = placement(fp, positions[ref], sku, args.d601_zero_mark)
            if ref == "D601" and sku == "C52676037":
                print(f"D601 模板 0° 绿标 {args.d601_zero_mark}，输出 {output[ref][5]}°。"
                      "PH3 正面挂孔向上时成品绿标应在左，1 脚在左上。核实首件，勿重复旋转。", file=sys.stderr)
    with args.output.open("w", encoding="utf-8-sig", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(["Designator", "Footprint", "Mid X", "Mid Y", "Layer", "Rotation", "Comment"])
        def reference_order(ref):
            prefix = ref.rstrip("0123456789")
            return prefix, int(ref[len(prefix):])

        writer.writerows(output[ref] for ref in sorted(output, key=reference_order))


if __name__ == "__main__":
    main()
