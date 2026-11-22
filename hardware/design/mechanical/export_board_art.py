"""Export the board's front legend graphics and matching exposed-copper accents for FreeCAD.
Run with KiCad's Python after changing the front artwork. Coordinates are PCB millimetres.
"""
import json
from pathlib import Path

import pcbnew as pcb

HERE = Path(__file__).resolve().parent
board = pcb.LoadBoard(str(HERE.parent / "HiSpark-Badge.kicad_pcb"))


def outlines(items, layer):
    combined = pcb.SHAPE_POLY_SET()
    for item in items:
        polygon = pcb.SHAPE_POLY_SET()
        item.TransformShapeToPolygon(polygon, layer, 0, pcb.FromMM(0.012), pcb.ERROR_INSIDE)
        combined.BooleanAdd(polygon)
    combined.Simplify()
    combined.Unfracture()

    def points(contour):
        return [[round(pcb.ToMM(p.x), 6), round(pcb.ToMM(p.y), 6)] for p in contour.CPoints()]

    return [
        [points(combined.COutline(i))] + [points(combined.CHole(i, j)) for j in range(combined.HoleCount(i))]
        for i in range(combined.OutlineCount())
    ]


def stroke_key(item):
    return (tuple(item.GetStart()), tuple(item.GetEnd()), item.GetWidth())


drawings = list(board.GetDrawings())
copper = {stroke_key(s) for s in drawings if s.GetLayer() == pcb.F_Cu and isinstance(s, pcb.PCB_SHAPE)}
mask = [s for s in drawings if s.GetLayer() == pcb.F_Mask and isinstance(s, pcb.PCB_SHAPE) and stroke_key(s) in copper]
art = {
    "front_legend": outlines([s for s in drawings if s.GetLayer() == pcb.F_SilkS], pcb.F_SilkS),
    "gold_accents": outlines(mask, pcb.F_Mask),
}
assert art["front_legend"] and art["gold_accents"]
(HERE / "board-art.json").write_text(json.dumps(art, separators=(",", ":")) + "\n")
