"""复用课堂名片，在构建机生成 I1 图片及状态页所需的 16 像素字形。"""
import os
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from card_image import FONT_PATHS, card_image

STATUS = ("空闲", "正在交流", "求技术答疑", "求合作")
HELP = "A 确认分享  B 返回"
EXTRA = "确认停止分享附近的人上下翻页暂无我星闪异常不可用0123456789ABCDEF/+-%"


def generate(out):
    _, card = card_image()
    font = ImageFont.truetype(next(p for p in [os.getenv("BADGE_FONT_PATH"), *FONT_PATHS]
                                   if p and Path(p).is_file()), 15)
    chars = sorted(set("".join(STATUS) + HELP + EXTRA))
    glyphs = bytearray()
    desc = ["{0}"]
    for char in chars:
        tile = Image.new("1", (16, 16))
        pen = ImageDraw.Draw(tile)
        # 电池标签是固定的 8 像素字宽，避免系统字体的百分号被裁切、横线贴顶。
        if char == "-":
            pen.rectangle((1, 5, 6, 6), fill=1)
        elif char == "%":
            pen.rectangle((0, 0, 2, 3), outline=1)
            pen.line((7, 0, 0, 10), fill=1)
            pen.rectangle((5, 7, 7, 10), outline=1)
        else:
            pen.text((0, 0), char, font=font, fill=1, anchor="lt")
        advance = 8 if char.isascii() else 16
        desc.append(f"{{.bitmap_index={len(glyphs)},.adv_w={advance*16},.box_w=16,.box_h=16}}")
        glyphs.extend(tile.tobytes())
    indices = [ord(c) - ord(chars[0]) for c in chars]
    # I1 图片前两个 BGRA 表项为不透明黑、白。星闪仍然传原始 5000 字节。
    pixels = bytes.fromhex("000000ffffffffff") + card.tobytes()
    def nums(data):
        return ",\n".join(",".join(map(str, data[i:i+32])) for i in range(0, len(data), 32))
    source = f'''#include "lvgl.h"
const char *const badge_states[] = {{ {", ".join('"'+s+'"' for s in STATUS)} }};
const char badge_hint[] = "{HELP}";
static const uint8_t bitmap[] = {{{nums(glyphs)}}};
static const lv_font_fmt_txt_glyph_dsc_t glyphs[] = {{{",".join(desc)}}};
static const uint16_t codes[] = {{{nums(indices)}}};
static const lv_font_fmt_txt_cmap_t map[] = {{{{
    .range_start={ord(chars[0])}, .range_length={indices[-1]+1}, .glyph_id_start=1,
    .unicode_list=codes, .list_length={len(chars)}, .type=LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
}}}};
static const lv_font_fmt_txt_dsc_t font_data = {{
    .glyph_bitmap=bitmap, .glyph_dsc=glyphs, .cmaps=map, .cmap_num=1, .bpp=1
}};
const lv_font_t badge_font = {{
    .get_glyph_dsc=lv_font_get_glyph_dsc_fmt_txt, .get_glyph_bitmap=lv_font_get_bitmap_fmt_txt,
    .line_height=16, .base_line=0, .dsc=&font_data
}};
static const uint8_t pixels[] __attribute__((aligned(4))) = {{{nums(pixels)}}};
const lv_image_dsc_t badge_image = {{
    .header={{.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_I1,.w=200,.h=200,.stride=25}},
    .data_size=sizeof(pixels), .data=pixels
}};
'''
    if not out.exists() or out.read_text(encoding="utf8") != source:
        out.write_text(source, encoding="utf8")


if __name__ == "__main__":
    generate(Path(sys.argv[1]))
