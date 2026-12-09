#!/usr/bin/env python3
"""GIF khởi động -> src/UI/BootAnim.{h,cpp} (chuỗi frame LVGL indexed 4-bit, 1 bảng palette chung).

  python scripts/make_boot_anim.py assets/startup.gif
      [--crop 52,44,343,208]   vùng đen bên trong cửa sổ trong GIF (x0,y0,x1,y1)
      [--width 160] [--step 2] [--colors 16]

Mỗi frame chỉ lưu hình chữ nhật chứa pixel khác nền đen (bbox), phần còn lại là nền đen của màn hình
=> khi đổi frame LVGL vẽ lại vùng cũ bằng nền đen, hình đúng pixel-by-pixel.
Frame hoàn toàn đen: img = nullptr. Chạy sau khi có GIF; file sinh ra đừng sửa tay.
"""
import argparse
from pathlib import Path
import numpy as np
from PIL import Image
from indexify_images import pack, palette_bytes, c_bytes, rgb565_to_888

ROOT = Path(__file__).resolve().parent.parent


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("gif")
    ap.add_argument("--crop", default="52,44,343,208")
    ap.add_argument("--width", type=int, default=160)
    ap.add_argument("--step", type=int, default=2)
    ap.add_argument("--colors", type=int, default=16)
    ap.add_argument("--dark", type=int, default=24, help="pixel có kênh lớn nhất < ngưỡng này coi là đen")
    a = ap.parse_args()
    x0, y0, x1, y1 = map(int, a.crop.split(","))
    im = Image.open(a.gif)
    dur = int(im.info.get("duration", 30))
    bpp = {2: 1, 4: 2, 16: 4}.get(a.colors) or {256: 8}[a.colors]
    frames = []
    for i in range(0, im.n_frames, a.step):
        im.seek(i)
        f = im.convert("RGB").crop((x0, y0, x1 + 1, y1 + 1))
        w = a.width
        h = round(f.height * w / f.width)
        frames.append(np.array(f.resize((w, h), Image.LANCZOS)))
    h, w = frames[0].shape[:2]
    # Palette chung: lượng tử hoá ảnh ghép; ép đen thật là index 0
    mont = Image.fromarray(np.concatenate(frames, 0))
    q = mont.quantize(colors=a.colors - 1, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[:3 * (a.colors - 1)], np.uint8).reshape(-1, 3)
    pal = np.vstack([[0, 0, 0], pal])
    p565 = ((pal[:, 0] >> 3).astype(np.uint16) << 11) | ((pal[:, 1] >> 2).astype(np.uint16) << 5) | (pal[:, 2] >> 3)
    pal888 = np.array([rgb565_to_888(int(c)) for c in p565], np.int32)
    pbytes = palette_bytes(p565, bpp)
    out_c, table, total = [], [], 0
    for n, fr in enumerate(frames):
        fr = np.where(fr.max(-1, keepdims=True) < a.dark, 0, fr)
        d = ((fr.astype(np.int32)[:, :, None, :] - pal888[None, None, :, :]) ** 2).sum(-1)
        idx = d.argmin(-1).astype(np.uint16)
        ys, xs = np.where(idx != 0)
        if len(ys) == 0:
            table.append("    { nullptr, 0, 0 },")
            continue
        fx0, fx1, fy0, fy1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
        sub = idx[fy0:fy1, fx0:fx1]
        fw, fh = sub.shape[1], sub.shape[0]
        data = pbytes + pack(sub.reshape(-1), fw, fh, bpp)
        name = f"boot_anim_{n}"
        out_c.append(c_bytes(f"{name}_map", data, "PROGMEM"))
        out_c.append(f"static const lv_img_dsc_t {name} = {{\n    {{ LV_IMG_CF_INDEXED_{bpp}BIT, 0, 0, {fw}, {fh} }},\n"
                     f"    {len(data)},\n    {name}_map\n}};\n")
        table.append(f"    {{ &{name}, {fx0}, {fy0} }},")
        total += len(data)
    period = dur * a.step
    cpp = ("// Tự sinh bởi scripts/make_boot_anim.py từ assets/startup.gif - đừng sửa tay.\n"
           '#include <Arduino.h>\n#include "BootAnim.h"\n\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n\n'
           + "\n".join(out_c) + "\nconst BootAnimFrame boot_anim_frames[BOOT_ANIM_COUNT] = {\n"
           + "\n".join(table) + "\n};\n")
    hdr = ("// Tự sinh bởi scripts/make_boot_anim.py - đừng sửa tay.\n#pragma once\n#include <lvgl.h>\n\n"
           "#if LV_COLOR_DEPTH != 16 || LV_COLOR_16_SWAP != 0\n#error \"BootAnim cần LV_COLOR_DEPTH 16, LV_COLOR_16_SWAP 0\"\n#endif\n\n"
           f"#define BOOT_ANIM_W {w}\n#define BOOT_ANIM_H {h}\n#define BOOT_ANIM_COUNT {len(frames)}\n"
           f"#define BOOT_ANIM_PERIOD_MS {period}\n\n"
           "struct BootAnimFrame {\n    const lv_img_dsc_t *img;   // nullptr = frame đen hoàn toàn\n"
           "    int16_t x, y;              // vị trí trong vùng BOOT_ANIM_W x BOOT_ANIM_H\n};\n\n"
           "extern const BootAnimFrame boot_anim_frames[BOOT_ANIM_COUNT];\n")
    (ROOT / "src/UI/BootAnim.cpp").write_text(cpp, encoding="utf-8")
    (ROOT / "src/UI/BootAnim.h").write_text(hdr, encoding="utf-8")
    print(f"{len(frames)} frame {w}x{h}, {period} ms/frame, {a.colors} màu: {total} B flash ({total/1024:.1f} KB)")


if __name__ == "__main__":
    main()
