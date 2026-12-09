#!/usr/bin/env python3
"""Cắt ảnh 8 thành viên Lab (1 ảnh, 8 khung dọc đánh số 1-8) thành 8 avatar LVGL indexed (mặc định 256 màu).

  python scripts/make_lab_avatars.py assets/<ảnh>.png [--w 52 --h 174 --colors 256]

Ghi src/data/SteinsGate/LabAvatars.{h,cpp}. Avatar thứ i (0..7) = thành viên id i+1 trong LabMembers.h.
Các khung được tìm tự động bằng các dải tối giữa các khung. Mỗi khung được cắt theo tỉ lệ w:h rồi thu nhỏ (LANCZOS) và
lượng tử hóa (median-cut + dither) xuống 256 màu (16 màu cho ảnh hơi lệch tông, dùng --colors 16 nếu cần tiết kiệm): mỗi avatar ~10 KB flash, không giải mã RAM.
Bố cục LVGL 8 indexed: [palette 2^bpp * 4B (B,G,R,A)] + các hàng pixel (đệm byte, MSB trước). Cần LV_COLOR_DEPTH 16.
"""
import argparse
from pathlib import Path
import numpy as np
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument("image")
ap.add_argument("--w", type=int, default=52)
ap.add_argument("--h", type=int, default=174)
ap.add_argument("--colors", type=int, default=256)
ap.add_argument("--out", default="src/data/SteinsGate")
ap.add_argument("--gamma", type=float, default=1.35, help="làm tối cho màn CYD: out = in^gamma (1.0 = giữ nguyên, 1.35 = tối vừa)")
ap.add_argument("--count", type=int, default=8)
a = ap.parse_args()
assert a.colors in (2, 4, 16, 256)
bpp = {2: 1, 4: 2, 16: 4, 256: 8}[a.colors]

im = Image.open(a.image).convert("RGB")
lum = np.asarray(im).astype(int).sum(2)
H = lum.shape[0]
col = lum[int(H * .09):int(H * .9)].mean(0)
dark = col < 45
runs, s = [], None
for x, d in enumerate(dark):
    if d and s is None: s = x
    if not d and s is not None:
        if x - s >= 3: runs.append((s, x - 1))
        s = None
if s is not None and len(dark) - s >= 3: runs.append((s, len(dark) - 1))
# khung = đoạn sáng giữa hai dải tối liên tiếp
frames = [(runs[i][1] + 1, runs[i + 1][0] - 1) for i in range(len(runs) - 1) if runs[i + 1][0] - runs[i][1] > 40]
assert len(frames) == a.count, f"tìm thấy {len(frames)} khung, cần {a.count}: {frames}"

ratio = a.w / a.h
top_pad = int(H * .04)
blobs = []
for i, (x0, x1) in enumerate(frames):
    x0 += 2; x1 -= 2
    cw = x1 - x0 + 1
    ch = min(H - top_pad, int(round(cw / ratio)))
    cw = int(round(ch * ratio))          # nếu bị chặn chiều cao thì thu hẹp bề ngang cho đúng tỉ lệ
    cx = (x0 + x1) // 2
    crop = im.crop((cx - cw // 2, top_pad, cx - cw // 2 + cw, top_pad + ch)).resize((a.w, a.h), Image.LANCZOS)
    if a.gamma != 1.0:
        lut = [int(round(255 * (v / 255.0) ** a.gamma)) for v in range(256)]
        crop = crop.point(lut * 3)
    q = crop.quantize(colors=a.colors, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG)
    pal = q.getpalette()[:a.colors * 3]
    pal += [0] * (a.colors * 3 - len(pal))
    idx = np.asarray(q).reshape(a.h, a.w)
    pb = bytearray()
    for k in range(a.colors):
        pb += bytes([pal[k * 3 + 2], pal[k * 3 + 1], pal[k * 3], 255])
    per = 8 // bpp
    rb = (a.w * bpp + 7) // 8
    for y in range(a.h):
        row = bytearray(rb)
        for x in range(a.w):
            row[(x * bpp) // 8] |= int(idx[y, x]) << (8 - bpp - (x * bpp) % 8)
        pb += row
    blobs.append(bytes(pb))
    print(f"avatar {i + 1}: khung x={frames[i]} crop {cw}x{ch} -> {a.w}x{a.h}, {len(pb)} byte")

CF = {1: "LV_IMG_CF_INDEXED_1BIT", 2: "LV_IMG_CF_INDEXED_2BIT", 4: "LV_IMG_CF_INDEXED_4BIT", 8: "LV_IMG_CF_INDEXED_8BIT"}[bpp]
out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
(out / "LabAvatars.h").write_text(f"""#pragma once
// SINH bởi scripts/make_lab_avatars.py - đừng sửa tay.
// Avatar thành viên Lab: LAB_AVATARS[i] là của thành viên id i+1 (LabMembers.h). {a.w}x{a.h}, indexed {bpp}-bit.
#include <lvgl.h>
#define LAB_AVATAR_COUNT {a.count}
#define LAB_AVATAR_W {a.w}
#define LAB_AVATAR_H {a.h}
extern const lv_img_dsc_t *const LAB_AVATARS[LAB_AVATAR_COUNT];
""")
c = ['// SINH bởi scripts/make_lab_avatars.py - đừng sửa tay.', '#include "LabAvatars.h"', '',
     '#ifndef PROGMEM', '#define PROGMEM', '#endif', '']
for i, b in enumerate(blobs):
    c.append(f"static const uint8_t lab_avatar_{i + 1}_map[] PROGMEM = {{")
    for k in range(0, len(b), 24):
        c.append("    " + ",".join(f"0x{v:02X}" for v in b[k:k + 24]) + ",")
    c.append("};")
    c.append(f"static const lv_img_dsc_t lab_avatar_{i + 1} = {{\n    {{ {CF}, 0, 0, LAB_AVATAR_W, LAB_AVATAR_H }},\n"
             f"    {len(b)},\n    lab_avatar_{i + 1}_map\n}};\n")   # dạng giống AmadeusFrames.cpp (C++ không cho .header.cf = ...)
c.append("const lv_img_dsc_t *const LAB_AVATARS[LAB_AVATAR_COUNT] = {")
c.append("    " + ", ".join(f"&lab_avatar_{i + 1}" for i in range(a.count)))
c.append("};")
(out / "LabAvatars.cpp").write_text("\n".join(c) + "\n")
print("OK ->", out)
