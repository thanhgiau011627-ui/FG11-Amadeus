#!/usr/bin/env python3
"""Nén ảnh LVGL sang indexed color (1/2/4/8-bit) để tiết kiệm flash.

  python scripts/indexify_images.py --amadeus src/UI/AmadeusFrames.cpp
      Đọc mọi ảnh RGB565 (uint16 map) trong file, mỗi ảnh chọn định dạng NHỎ NHẤT
      mà KHÔNG mất màu (<=2/4/16/256 màu; không đáng thì giữ TRUE_COLOR). Ghi đè file.
      Chạy lại lần 2 an toàn (không còn map uint16 nào thì không làm gì).

  python scripts/indexify_images.py --wall src/UI/Walls/xxx.c [--colors 256]
      Ảnh nền img2c (byte array RGB565): lượng tử hoá median-cut -> indexed (CÓ mất chất lượng,
      in PSNR). Ghi đè file .c.

Thứ tự pipeline: make_amadeus_frames.py -> patchify_amadeus_frames.py -> indexify_images.py
Bố cục LVGL 8 indexed: [palette 2^bpp * 4B (B,G,R,A)] + các hàng pixel (đệm byte, MSB trước).
Cần LV_COLOR_DEPTH 16, LV_COLOR_16_SWAP 0.
"""
import argparse, re, sys
from pathlib import Path
import numpy as np

CF = {1: "LV_IMG_CF_INDEXED_1BIT", 2: "LV_IMG_CF_INDEXED_2BIT",
      4: "LV_IMG_CF_INDEXED_4BIT", 8: "LV_IMG_CF_INDEXED_8BIT"}


def rgb565_to_888(v):
    r5, g6, b5 = (v >> 11) & 31, (v >> 5) & 63, v & 31
    return (r5 << 3) | (r5 >> 2), (g6 << 2) | (g6 >> 4), (b5 << 3) | (b5 >> 2)


def pack(idx, w, h, bpp):
    """idx: mảng h*w chỉ số -> bytes hàng đệm byte, MSB trước."""
    idx = idx.reshape(h, w)
    if bpp == 8:
        return idx.astype(np.uint8).tobytes()
    per = 8 // bpp
    rb = (w * bpp + 7) // 8
    out = bytearray()
    for y in range(h):
        row = bytearray(rb)
        for x in range(w):
            row[x // per] |= int(idx[y, x]) << (8 - bpp * (x % per + 1))
        out += row
    return bytes(out)


def unpack(data, w, h, bpp):
    """Giải mã giống LVGL (để kiểm chứng)."""
    rb = (w * bpp + 7) // 8
    res = np.zeros((h, w), np.uint16)
    mask = (1 << bpp) - 1
    for y in range(h):
        for x in range(w):
            b = data[y * rb + (x * bpp) // 8]
            res[y, x] = (b >> (8 - bpp - (x * bpp) % 8)) & mask
    return res


def palette_bytes(colors, bpp):
    pal = bytearray()
    for c in colors:
        r, g, b = rgb565_to_888(int(c))
        pal += bytes((b, g, r, 0xFF))
    pal += bytes(4 * ((1 << bpp) - len(colors)))
    return bytes(pal)


def best_mode(px, w, h):
    cols, inv = np.unique(px, return_inverse=True)
    n = len(cols)
    best = ("true", w * h * 2, None)
    for bpp in (1, 2, 4, 8):
        if n <= (1 << bpp):
            size = 4 * (1 << bpp) + ((w * bpp + 7) // 8) * h
            if size < best[1]:
                best = (bpp, size, (cols, inv))
    return best, n


def c_bytes(name, data, attr):
    lines = [f"static const uint8_t {name}[] {attr} = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ",".join(f"0x{b:02X}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def amadeus(path):
    src = Path(path).read_text(encoding="utf-8")
    hdr = Path(path).with_suffix(".h").read_text(encoding="utf-8")
    macros = {}
    for m in re.finditer(r"#define\s+(\w+)\s+(\d+)\b", hdr):
        macros[m.group(1)] = int(m.group(2))

    def num(e):
        e = e.strip()
        return int(e) if e.isdigit() else macros[e]

    pat = re.compile(
        r"static const uint16_t (\w+)_map\[\] PROGMEM = \{(.*?)\};\n"
        r"static const lv_img_dsc_t \1 = \{\s*\{ LV_IMG_CF_TRUE_COLOR, 0, 0, (\w+), (\w+) \},"
        r".*?\};\n", re.S)
    before = after = 0
    count = 0

    def repl(m):
        nonlocal before, after, count
        name = m.group(1)
        px = np.array([int(t, 16) for t in re.findall(r"0x[0-9A-Fa-f]+", m.group(2))], np.uint16)
        w, h = num(m.group(3)), num(m.group(4))
        assert px.size == w * h, f"{name}: {px.size} != {w}x{h}"
        (mode, size, extra), ncol = best_mode(px, w, h)
        before += w * h * 2
        count += 1
        if mode == "true":
            after += w * h * 2
            print(f"  {name:32s} {w}x{h} {ncol:3d} màu -> giữ TRUE_COLOR {w*h*2} B")
            return m.group(0)
        cols, inv = extra
        # sắp theo tần suất giảm dần cho gọn
        order = np.argsort(-np.bincount(inv, minlength=len(cols)), kind="stable")
        rank = np.empty_like(order); rank[order] = np.arange(len(order))
        cols, idx = cols[order], rank[inv]
        data = palette_bytes(cols, mode) + pack(idx, w, h, mode)
        # kiểm chứng giải mã
        pal_n = 1 << mode
        dec = unpack(data[4 * pal_n:], w, h, mode).reshape(-1)
        rec = np.array([
            ((data[4*i+2] >> 3) << 11) | ((data[4*i+1] >> 2) << 5) | (data[4*i] >> 3)
            for i in range(pal_n)], np.uint16)[dec]
        assert np.array_equal(rec, px), f"{name}: không lossless!"
        assert len(data) == size
        after += size
        print(f"  {name:32s} {w}x{h} {ncol:3d} màu -> {mode}-bit {size} B (từ {w*h*2})")
        return (c_bytes(f"{name}_map", data, "PROGMEM") + "\n"
                f"static const lv_img_dsc_t {name} = {{\n"
                f"    {{ {CF[mode]}, 0, 0, {m.group(3)}, {m.group(4)} }},\n"
                f"    {size},\n"
                f"    {name}_map\n"
                f"}};\n")

    out = pat.sub(repl, src)
    if count == 0:
        print("Không thấy ảnh RGB565 nào (đã nén rồi?) - không làm gì.")
        return
    out = out.replace("make_amadeus_frames.py + scripts/patchify_amadeus_frames.py",
                      "make_amadeus_frames.py + patchify_amadeus_frames.py + scripts/indexify_images.py", 1)
    Path(path).write_text(out, encoding="utf-8")
    print(f"{count} ảnh: {before} B -> {after} B (tiết kiệm {before-after} B, lossless)")


def wall(path, ncol):
    from PIL import Image
    src = Path(path).read_text(encoding="utf-8")
    name = re.search(r"static const uint8_t (\w+)_map\[\]", src)
    if not name:
        sys.exit("Không phải file img2c RGB565 (không thấy *_map byte array).")
    name = name.group(1)
    w = int(re.search(r"header\.w = (\d+)", src).group(1))
    h = int(re.search(r"header\.h = (\d+)", src).group(1))
    body = src[src.index("{", src.index(f"{name}_map")):src.index("};")]
    raw = bytes(int(t, 16) for t in re.findall(r"0x[0-9A-Fa-f]{2}", body))
    assert len(raw) == w * h * 2
    v = np.frombuffer(raw, "<u2")
    rgb = np.array([rgb565_to_888(int(x)) for x in v], np.uint8).reshape(h, w, 3)
    q = Image.fromarray(rgb).quantize(colors=ncol, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[:3 * ncol], np.uint8).reshape(-1, 3)
    idx = np.array(q, np.uint8)
    # palette -> RGB565 -> 888 để khớp chính xác với LVGL
    p565 = ((pal[:, 0] >> 3).astype(np.uint16) << 11) | ((pal[:, 1] >> 2).astype(np.uint16) << 5) | (pal[:, 2] >> 3)
    pbytes = palette_bytes(p565, 8)
    rec = np.array([rgb565_to_888(int(c)) for c in p565], np.float64)[idx]
    mse = np.mean((rec - rgb.astype(np.float64)) ** 2)
    psnr = 10 * np.log10(255 ** 2 / mse) if mse else 99
    data = pbytes + idx.tobytes()
    out = (f"// Nén bởi scripts/indexify_images.py: {w}x{h}, INDEXED_8BIT ({ncol} màu, lossy PSNR {psnr:.1f} dB)\n"
           f"// Dùng: LV_IMG_DECLARE({name});  rồi  lv_obj_set_style_bg_img_src(obj, &{name}, 0)\n")
    out += "" + "#include <lvgl.h>\n\n#ifndef LV_ATTRIBUTE_MEM_ALIGN\n#define LV_ATTRIBUTE_MEM_ALIGN\n#endif\n\n"
    out += c_bytes(f"{name}_map", data, "LV_ATTRIBUTE_MEM_ALIGN") + "\n\n"
    out += (f"const lv_img_dsc_t {name} = {{\n  .header.cf = LV_IMG_CF_INDEXED_8BIT,\n  .header.always_zero = 0,\n"
            f"  .header.reserved = 0,\n  .header.w = {w},\n  .header.h = {h},\n  .data_size = {len(data)},\n  .data = {name}_map,\n}};\n")
    Path(path).write_text(out, encoding="utf-8")
    print(f"{name}: {w*h*2} B -> {len(data)} B, PSNR {psnr:.1f} dB (lossy)")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--amadeus"); ap.add_argument("--wall")
    ap.add_argument("--colors", type=int, default=256)
    a = ap.parse_args()
    if a.amadeus: amadeus(a.amadeus)
    if a.wall: wall(a.wall, a.colors)
    if not (a.amadeus or a.wall): ap.print_help()
