"""将名片画成一个 200×200 单色位图，供浏览器和 SSD1681 共用。"""
import json
import os
from pathlib import Path
import re
import sys

from PIL import Image, ImageDraw, ImageFont

SOURCE = Path(__file__).resolve().parents[1] / "main/card.json"
FONT_PATHS = [
    "/System/Library/Fonts/STHeiti Medium.ttc",
    "/System/Library/Fonts/PingFang.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "C:/Windows/Fonts/msyh.ttc",
]


def card_image():
    card = json.loads(SOURCE.read_text(encoding="utf-8"))
    for key in ("name", "tag", "topic"):
        if not isinstance(card[key], str) or not card[key].strip() or not card[key].isprintable():
            raise ValueError(f"{key} 应为一行可见文字。")
    icon = card["icon"]
    if not isinstance(icon, list) or len(icon) != 7 or not all(isinstance(r, str) and re.fullmatch("[01]{7}", r) for r in icon):
        raise ValueError("icon 需要七行，每行七个 0 或 1。")
    paths = [os.environ.get("BADGE_FONT_PATH"), *FONT_PATHS]
    font = next((p for p in paths if p and Path(p).is_file()), None)
    if not font:
        raise SystemExit("请安装中文字体，或设置 BADGE_FONT_PATH 为字体文件路径。")
    page = Image.new("1", (200, 200), 1)
    draw = ImageDraw.Draw(page)
    def line(text, x, y, size, limit=175):
        while size >= 9:
            face = ImageFont.truetype(font, size)
            if draw.textlength(text, font=face) <= limit:
                draw.text((x, y), text, fill=0, font=face, anchor="lt")
                return
            size -= 1
        raise ValueError(f"文字放不下，请缩短「{text}」。")
    line("HiSpark", 13, 10, 14)
    draw.rectangle((13, 30, 186, 31), fill=0)
    line(card["name"], 12, 45, 34)
    line(card["tag"], 14, 87, 17)
    line(card["topic"], 14, 117, 16)
    draw.line((14, 147, 185, 147), fill=0)
    line("芯火工作坊", 14, 171, 13, 116)
    for y, row in enumerate(icon):
        for x, bit in enumerate(row):
            if bit == "1":
                left, top = 150 + x * 5, 152 + y * 5
                draw.rectangle((left, top, left + 4, top + 4), fill=0)
    return card, page


def generate(destination):
    card, page = card_image()
    literal = lambda text: json.dumps(text, ensure_ascii=False)
    lines = ['#include "card.h"']
    for key in ("name", "tag", "topic"):
        lines.append(f'const char badge_{key}[] = {literal(card[key])};')
    lines.append("const char *const badge_icon[7] = {" + ", ".join(map(literal, card["icon"])) + "};")
    raw = page.tobytes()
    lines.append("const uint8_t badge_pixels[5000] = {")
    for n in range(0, len(raw), 25):
        lines.append("    " + ", ".join(f"0x{x:02x}" for x in raw[n:n+25]) + ",")
    lines.append("};")
    text = "\n".join(lines) + "\n"
    if not destination.exists() or destination.read_text(encoding="utf-8") != text:
        destination.write_text(text, encoding="utf-8")
    return page


if __name__ == "__main__":
    generate(Path(sys.argv[1]))
