#!/usr/bin/env python3
"""Sinh lại src/UI/vietnamese_font.c (font LVGL 8 cho chữ tiếng Việt) từ một file TTF.

  python scripts/make_vietnamese_font.py [--ttf <file.ttf>] [--size 12] [--bpp 4] [--boost 0.8] [--preview out.png]

Mặc định: DejaVu Sans Condensed 12 px, 4 bpp (khử răng cưa, hinting của FreeType) - nét hơn bản cũ 14 px 1 bpp.
Bộ ký tự (ASCII 32..126 + chữ Việt) đọc từ chính file vietnamese_font.c hiện có (--keep-from), nên chạy lại nhiều lần vẫn đúng.
  --boost  < 1 làm nét chữ đậm hơn (alpha^boost); 1.0 = giữ nguyên độ phủ của FreeType.
Dạng LVGL: bitmap_format 0 (thô), glyph_dsc.adv_w tính theo 1/16 px, ofs_y = khoảng từ đường cơ sở tới đáy glyph.
Cần: Pillow (có FreeType).
"""
import argparse, re
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ap = argparse.ArgumentParser()
ap.add_argument("--ttf", default="/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed.ttf")
ap.add_argument("--size", type=int, default=12)
ap.add_argument("--bpp", type=int, default=4, choices=(1, 2, 4))
ap.add_argument("--boost", type=float, default=0.8)
ap.add_argument("--line-height", type=int, default=0, help="0 = tự tính từ glyph cao/sâu nhất của chữ thường + chữ hoa")
ap.add_argument("--out", default="src/UI/vietnamese_font.c")
ap.add_argument("--keep-from", default="src/UI/vietnamese_font.c")
ap.add_argument("--preview", default="")
a = ap.parse_args()

# ---- bộ ký tự: lấy từ file hiện có (cmap 2 = danh sách thưa, tính từ 192) ----
src = Path(a.keep_from).read_text(encoding="utf-8")
m = re.search(r"unicode_list_1\[\] = \{(.*?)\};", src, re.S)
extra = [192 + int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]+)", m.group(1))]
codes = list(range(32, 127)) + extra
assert len(set(codes)) == len(codes) and codes == sorted(codes)

font = ImageFont.truetype(a.ttf, a.size, layout_engine=ImageFont.Layout.BASIC)
levels = (1 << a.bpp) - 1

glyphs = []          # (code, adv16, w, h, ox, oy_bottom, packed bytes)
asc = desc = 0
for c in codes:
    ch = chr(c)
    adv = int(round(font.getlength(ch)))
    mask, (ox, oy) = font.getmask2(ch, mode="L", anchor="ls")
    w, h = mask.size
    if w == 0 or h == 0:
        glyphs.append((c, adv * 16, 0, 0, 0, 0, b"", None))
        continue
    img = Image.frombytes("L", (w, h), bytes(mask))
    data = list(img.tobytes())
    q = [min(levels, int(round(((v / 255.0) ** a.boost) * levels))) for v in data]
    bits = ""
    for v in q:
        bits += format(v, "0{}b".format(a.bpp))
    bits += "0" * (-len(bits) % 8)
    packed = bytes(int(bits[i:i + 8], 2) for i in range(0, len(bits), 8))
    ofs_y = -(oy + h)                     # đáy glyph so với đường cơ sở (dương = nằm trên)
    glyphs.append((c, adv * 16, w, h, ox, ofs_y, packed, q))
    top = -oy                             # cao so với đường cơ sở
    if c >= 0x41:
        asc = max(asc, top)
        desc = max(desc, -ofs_y)

line_h = a.line_height or (asc + desc)
base = desc
print(f"{len(glyphs)} glyph, cao nhất {asc}px trên / {desc}px dưới đường cơ sở -> line_height {line_h}, base_line {base}")

# ---- ghi file C ----
bitmap = bytearray()
dsc_rows = ["{.bitmap_index=0,.adv_w=0,.box_w=0,.box_h=0,.ofs_x=0,.ofs_y=0}"]
for (c, adv, w, h, ox, oy, packed, _q) in glyphs:
    idx = len(bitmap)
    bitmap += packed
    dsc_rows.append("{.bitmap_index=%d,.adv_w=%d,.box_w=%d,.box_h=%d,.ofs_x=%d,.ofs_y=%d}" % (idx, adv, w, h, ox, oy))

def wrap(items, per):
    return ",\n".join("    " + ",".join(items[i:i + per]) for i in range(0, len(items), per))

n_ascii = 95
out = f"""/*******************************************************************************
 * Size: {a.size} px | Bpp: {a.bpp} | Compact Vietnamese Font ({len(glyphs)} glyphs: ASCII + VN)
 * Sinh bởi scripts/make_vietnamese_font.py từ {Path(a.ttf).name} (boost {a.boost}). Flash: ~{(len(bitmap) + len(glyphs) * 12) / 1024:.1f} KB
 ******************************************************************************/

#include "lvgl.h"

#ifndef VIETNAMESE_FONT
#define VIETNAMESE_FONT 1
#endif

#if VIETNAMESE_FONT

static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {{
{wrap(["0x%02x" % b for b in bitmap], 28)}
}};

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {{
{wrap(dsc_rows, 2)}
}};

static const uint16_t unicode_list_1[] = {{
{wrap(["0x%04x" % (c - 192) for c in extra], 14)}
}};

static const lv_font_fmt_txt_cmap_t cmaps[] = {{
    {{
        .range_start = 32, .range_length = 95, .glyph_id_start = 1,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0,
        .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    }},
    {{
        .range_start = 192, .range_length = {extra[-1] - 192 + 1}, .glyph_id_start = {n_ascii + 1},
        .unicode_list = unicode_list_1, .glyph_id_ofs_list = NULL, .list_length = {len(extra)},
        .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    }}
}};

#if LVGL_VERSION_MAJOR == 8
static lv_font_fmt_txt_glyph_cache_t cache;
#endif

#if LVGL_VERSION_MAJOR >= 8
static const lv_font_fmt_txt_dsc_t font_dsc = {{
#else
static lv_font_fmt_txt_dsc_t font_dsc = {{
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = NULL,
    .kern_scale = 0,
    .cmap_num = 2,
    .bpp = {a.bpp},
    .kern_classes = 0,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
}};

#if LVGL_VERSION_MAJOR >= 8
const lv_font_t vietnamese_font = {{
#else
lv_font_t vietnamese_font = {{
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {line_h},
    .base_line = {base},
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = -2,
    .underline_thickness = 1,
#endif
    .dsc = &font_dsc,
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
}};

#endif /* VIETNAMESE_FONT */
"""
Path(a.out).write_text(out, encoding="utf-8")
print("OK ->", a.out, f"({len(bitmap)} byte bitmap)")

# ---- preview: ghép lại từ chính dữ liệu đã ghi, theo công thức bố cục của LVGL ----
if a.preview:
    gmap = {g[0]: g for g in glyphs}
    lines = ["Ấn Ở Đ ắng ổ ữ Thuật ngữ: ĐẶT TÊN CHO RÕ RÀNG", "Nếu không chắc chắn, hãy hỏi lại trước khi làm.",
             "Luật 12: Không nói dối bạn bè (Điều khoản 3/7)."]
    W, H = 330, line_h * len(lines) + 4
    im = Image.new("RGB", (W, H), (10, 14, 24))
    for li, text in enumerate(lines):
        x = 2
        for ch in text:
            g = gmap.get(ord(ch))
            if not g: continue
            c, adv, w, h, ox, oy, packed, q = g
            if q:
                top = li * line_h + (line_h - base) - (h + oy)
                for i, v in enumerate(q):
                    px, py = x + ox + i % w, top + i // w
                    if 0 <= px < W and 0 <= py < H and v:
                        f = v / levels
                        im.putpixel((px, py), tuple(int(10 + (230 - 10) * f) if k == 0 else int(14 + (240 - 14) * f) if k == 1 else int(24 + (255 - 24) * f) for k in range(3)))
            x += adv // 16
    im.resize((W * 3, H * 3), Image.NEAREST).save(a.preview)
    print("preview ->", a.preview)
