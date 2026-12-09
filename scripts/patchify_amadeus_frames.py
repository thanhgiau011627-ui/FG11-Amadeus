#!/usr/bin/env python3
"""
patchify_amadeus_frames.py - đổi src/UI/AmadeusFrames.{h,cpp} từ "mỗi khung là một ảnh đầy đủ" sang
"một ảnh nền + các mảnh nhỏ": tiết kiệm flash (~85%) và mỗi lần đổi khung chỉ vẽ lại vùng mảnh.

Quy trình:
    python make_amadeus_frames.py ...            # như cũ: sinh AmadeusFrames.cpp/.h đầy đủ
    python scripts/patchify_amadeus_frames.py      # chạy trong thư mục gốc repo: ghi đè hai file đó bằng bản nền + mảnh

Kết quả cho từng biểu cảm:
    nền      : khung đầu của bộ listen (tóc, vai, mặt... đứng yên)
    mảnh mắt : phần ảnh thay đổi giữa các khung listen/talk (hộp bao tự tìm), cùng bảng khung như cũ
    mảnh miệng: 4 mức (0 = miệng khép lấy từ ảnh gốc; 1..3 = miệng mở nhỏ/vừa/to, VẼ BẰNG CODE - "cách B"),
                màn hình chọn mức theo mức tiếng AI (AICore::voiceLevel)

Vẽ miệng: tìm vị trí bằng --mouth cx,cy,w (mặc định 71,96,9 = giữa nét môi, dài ~9 px trong khung 164x164 hiện tại).
Màu môi/miệng lấy mẫu từ chính ảnh. Khi có ảnh miệng thật thì thay hàm draw_mouth_levels() hoặc nhờ mình thêm --mouth-dir.

Tùy chọn:
    --dir src/UI        thư mục chứa AmadeusFrames.{h,cpp}
    --eye-thr 40        ngưỡng khác biệt (tổng |R|+|G|+|B|, thang 0..765) để coi là "mắt đổi"
    --preview file.png  lưu ảnh xem thử (nền + từng mức miệng, phóng 4x) - nên xem trước khi nạp
Cần: pip install pillow numpy
Chạy lại khi file đã là bản mảnh sẽ báo lỗi (hãy chạy lại make_amadeus_frames.py để có bản đầy đủ trước).
"""
import argparse
import os
import re
import sys

import numpy as np
from PIL import Image

LEVELS = 4


def decode(vals, swapped):
    v = np.array(vals, dtype=np.uint16)
    if swapped:
        v = ((v & 0xFF) << 8) | (v >> 8)
    r = ((v >> 11) & 31).astype(np.int32)
    g = ((v >> 5) & 63).astype(np.int32)
    b = (v & 31).astype(np.int32)
    return np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)], -1)


def encode(rgb, swapped):
    rgb = np.clip(rgb, 0, 255).astype(np.uint16)
    v = ((rgb[..., 0] >> 3) << 11) | ((rgb[..., 1] >> 2) << 5) | (rgb[..., 2] >> 3)
    if swapped:
        v = ((v & 0xFF) << 8) | (v >> 8)
    return v.astype(np.uint16)


def parse(dirpath):
    h = open(os.path.join(dirpath, "AmadeusFrames.h"), encoding="utf-8").read()
    c = open(os.path.join(dirpath, "AmadeusFrames.cpp"), encoding="utf-8").read()
    if "AMADEUS_PATCHED" in h:
        sys.exit("AmadeusFrames đã là bản nền + mảnh. Chạy lại make_amadeus_frames.py để sinh bản đầy đủ rồi patchify lại.")
    W = int(re.search(r"#define AMADEUS_FRAME_W (\d+)", h).group(1))
    H = int(re.search(r"#define AMADEUS_FRAME_H (\d+)", h).group(1))
    swapped = int(re.search(r"#define AMADEUS_FRAMES_SWAPPED (\d+)", h).group(1))
    frames = {}
    for m in re.finditer(r"static const uint16_t (\w+)_map\[\] PROGMEM = \{(.*?)\};", c, re.S):
        vals = [int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]+", m.group(2))]
        if len(vals) != W * H:
            sys.exit("khung %s có %d điểm ảnh, cần %d" % (m.group(1), len(vals), W * H))
        frames[m.group(1)] = np.array(vals, dtype=np.uint16).reshape(H, W)

    def table(kind):
        m = re.search(r"amadeus_%s_frames\[[^\]]*\]\[[^\]]*\] = \{(.*?)\n\};" % kind, c, re.S)
        rows = re.findall(r"\{([^{}]*)\}", m.group(1))
        return [re.findall(r"&(\w+)", r) for r in rows]

    return W, H, swapped, frames, table("listen"), table("talk")


def mood_name(names):
    m = re.match(r"amadeus_([a-z0-9]+)_", names[0])
    return m.group(1)


def draw_mouth_levels(base_rgb, cx, cy, mw, region, swapped):
    """4 mảnh miệng (RGB uint8) cho vùng region=(x,y,w,h): 0 khép (ảnh gốc), 1..3 mở nhỏ/vừa/to."""
    x0, y0, w, h = region
    crop = base_rgb[y0:y0 + h, x0:x0 + w].astype(np.float32)
    lum = crop.sum(2)
    flat = lum.reshape(-1)
    dark_idx = np.argsort(flat)[: max(3, flat.size // 14)]
    lip = np.median(crop.reshape(-1, 3)[dark_idx], axis=0)           # màu môi: nhóm điểm tối nhất của vùng
    border = np.concatenate([crop[0], crop[-1], crop[:, 0], crop[:, -1]])
    skin = np.median(border, axis=0)
    k = float(skin.mean()) / 109.0                                      # theo độ sáng da (màn hình bị làm tối thì miệng tối theo)
    inner = np.clip(np.array([76, 30, 40]) * k, 0, 255)                 # trong miệng: đỏ nâu
    tongue = np.clip(np.array([112, 54, 64]) * k, 0, 255)               # lưỡi: dải sáng hơn ở đáy miệng mở to
    rim = np.clip(skin * 0.62 + np.array([14, 0, 0]), 0, 255)           # viền môi: da sẫm lại một chút
    outs = [crop.copy()]
    SS = 8
    ys, xs = np.mgrid[0:h * SS, 0:w * SS]
    px = (xs + 0.5) / SS + x0                                           # toạ độ điểm ảnh gốc
    py = (ys + 0.5) / SS + y0
    half = mw / 2.0
    for lv in range(1, LEVELS):
        rx = half * (0.70 + 0.14 * lv)                                  # rộng hơn cao như miệng anime
        ry = 0.75 + 0.80 * lv                                           # 1.55, 2.35, 3.15 px
        ecy = cy + ry * 0.6                                             # môi trên giữ nguyên, mở xuống dưới
        e_in = (((px - cx) / rx) ** 2 + ((py - ecy) / ry) ** 2) <= 1.0
        e_rim = (((px - cx) / (rx + 0.8)) ** 2 + ((py - ecy) / (ry + 0.8)) ** 2) <= 1.0
        e_tg = e_in & (py > ecy + ry * 0.15) & (((px - cx) / (rx * 0.7)) ** 2 + ((py - (ecy + ry * 0.55)) / (ry * 0.55)) ** 2 <= 1.0)
        m_in = e_in.reshape(h, SS, w, SS).mean((1, 3))[..., None]
        m_rim = e_rim.reshape(h, SS, w, SS).mean((1, 3))[..., None]
        m_tg = e_tg.reshape(h, SS, w, SS).mean((1, 3))[..., None] * (1.0 if lv >= 2 else 0.0)
        out = crop * (1 - 0.8 * m_rim) + rim * (0.8 * m_rim)
        out = out * (1 - m_in) + inner * m_in
        out = out * (1 - 0.8 * m_tg) + tongue * (0.8 * m_tg)
        outs.append(out)
    return [np.clip(np.round(o), 0, 255).astype(np.int32) for o in outs], lip, skin


def emit_array(name, arr):
    flat = arr.reshape(-1)
    lines = []
    for i in range(0, flat.size, 16):
        lines.append("    " + ",".join("0x%04X" % v for v in flat[i:i + 16]) + ",")
    return "static const uint16_t %s_map[] PROGMEM = {\n%s\n};\nstatic const lv_img_dsc_t %s = {\n" \
           "    { LV_IMG_CF_TRUE_COLOR, 0, 0, %%W%%, %%H%% },\n    %%W%% * %%H%% * 2,\n" \
           "    (const uint8_t *)%s_map\n};\n\n" % (name, "\n".join(lines), name, name)


def main():
    for st in (sys.stdout, sys.stderr):
        try:
            st.reconfigure(encoding="utf-8", errors="replace")
        except Exception:  # noqa: BLE001
            pass
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description="AmadeusFrames đầy đủ -> nền + mảnh mắt + mảnh miệng vẽ")
    ap.add_argument("--dir", default=os.path.join(here, "..", "src", "UI"))
    ap.add_argument("--eye-thr", type=int, default=40)
    ap.add_argument("--mouth", default="71,96,9", help="cx,cy,w của nét môi trên khung gốc")
    ap.add_argument("--preview", default=None)
    args = ap.parse_args()

    W, H, swapped, frames, listen_t, talk_t = parse(args.dir)
    cx, cy, mw = [float(v) for v in args.mouth.split(",")]
    mx0 = max(0, int(cx - 13)); my0 = max(0, int(cy - 7))
    mw_box = min(W - mx0, 26); mh_box = min(H - my0, 15)
    mregion = (mx0, my0, mw_box, mh_box)

    moods = len(listen_t)
    # --- hộp bao phần mắt thay đổi (gộp mọi biểu cảm), không lấn xuống vùng miệng ---
    ex0, ey0, ex1, ey1 = W, H, -1, -1
    per_mood = []
    for mi in range(moods):
        base_name = listen_t[mi][0]
        base = decode(frames[base_name], swapped)
        names = sorted(set(listen_t[mi] + talk_t[mi]))
        per_mood.append((base_name, base, names))
        for n in names:
            d = np.abs(decode(frames[n], swapped) - base).sum(2) > args.eye_thr
            d[my0 - 1:, :] = False
            ys, xs = np.where(d)
            if len(ys):
                ex0, ey0, ex1, ey1 = min(ex0, xs.min()), min(ey0, ys.min()), max(ex1, xs.max()), max(ey1, ys.max())
    if ex1 < 0:
        sys.exit("Không có khác biệt giữa các khung (ngưỡng --eye-thr %d quá cao?)" % args.eye_thr)
    ex0, ey0 = max(0, ex0 - 2), max(0, ey0 - 2)
    ex1, ey1 = min(W - 1, ex1 + 2), min(my0 - 1, ey1 + 2)
    EW, EH = ex1 - ex0 + 1, ey1 - ey0 + 1
    print("Mảnh mắt  : x=%d y=%d  %dx%d (%d byte/mảnh)" % (ex0, ey0, EW, EH, EW * EH * 2))
    print("Mảnh miệng: x=%d y=%d  %dx%d (%d byte/mảnh, %d mức)" % (mx0, my0, mw_box, mh_box, mw_box * mh_box * 2, LEVELS))

    cpp = ["// Tự sinh bởi make_amadeus_frames.py + scripts/patchify_amadeus_frames.py - đừng sửa tay.\n"
           "#include <Arduino.h>\n#include \"AmadeusFrames.h\"\n\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n\n"]
    preview_rows = []
    base_tab, mouth_tab = [], []
    listen_rows, talk_rows = [], []
    total = 0
    worst = 0
    for mi, (base_name, base, names) in enumerate(per_mood):
        mname = mood_name(listen_t[mi])
        cpp.append(emit_array("amadeus_%s_base" % mname, frames[base_name]).replace("%W%", "AMADEUS_FRAME_W").replace("%H%", "AMADEUS_FRAME_H"))
        total += W * H * 2
        patch_of = {}
        for n in names:
            patch = frames[n][ey0:ey1 + 1, ex0:ex1 + 1]
            pn = n + "_eye"
            patch_of[n] = pn
            cpp.append(emit_array(pn, patch).replace("%W%", "AMADEUS_EYE_W").replace("%H%", "AMADEUS_EYE_H"))
            total += EW * EH * 2
            # phần khác biệt còn sót ngoài mảnh (để biết có mất gì không)
            rec = base.copy()
            rec[ey0:ey1 + 1, ex0:ex1 + 1] = decode(patch.reshape(-1), swapped).reshape(EH, EW, 3)
            worst = max(worst, int(np.abs(decode(frames[n], swapped) - rec)[:my0 - 1].sum(2).max()))
        mouths, lip, skin = draw_mouth_levels(base, cx, cy, mw, mregion, swapped)
        print("Màu môi %s: %s, da: %s" % (mname, tuple(int(v) for v in lip), tuple(int(v) for v in skin)))
        mnames = []
        for lv, mimg in enumerate(mouths):
            nm = "amadeus_%s_mouth_%d" % (mname, lv)
            cpp.append(emit_array(nm, encode(mimg, swapped)).replace("%W%", "AMADEUS_MOUTH_W").replace("%H%", "AMADEUS_MOUTH_H"))
            mnames.append(nm)
            total += mw_box * mh_box * 2
        base_tab.append("&amadeus_%s_base" % mname)
        mouth_tab.append("{ " + ", ".join("&" + n for n in mnames) + " }")
        listen_rows.append("{ " + ", ".join("&" + patch_of[n] for n in listen_t[mi]) + " }")
        talk_rows.append("{ " + ", ".join("&" + patch_of[n] for n in talk_t[mi]) + " }")
        # xem thử: nền + từng mức miệng
        tiles = []
        for mimg in mouths:
            t = base.copy()
            t[my0:my0 + mh_box, mx0:mx0 + mw_box] = mimg
            tiles.append(t.astype(np.uint8))
        preview_rows.append(np.concatenate(tiles, axis=1))

    cpp.append("const lv_img_dsc_t* const amadeus_base[AMADEUS_MOOD_COUNT] = {\n    %s\n};\n\n" % ", ".join(base_tab))
    cpp.append("const lv_img_dsc_t* const amadeus_listen_frames[AMADEUS_MOOD_COUNT][AMADEUS_LISTEN_COUNT] = {\n    %s\n};\n\n" % ",\n    ".join(listen_rows))
    cpp.append("const lv_img_dsc_t* const amadeus_talk_frames[AMADEUS_MOOD_COUNT][AMADEUS_TALK_COUNT] = {\n    %s\n};\n\n" % ",\n    ".join(talk_rows))
    cpp.append("const lv_img_dsc_t* const amadeus_mouth_frames[AMADEUS_MOOD_COUNT][AMADEUS_MOUTH_LEVELS] = {\n    %s\n};\n" % ",\n    ".join(mouth_tab))

    old = open(os.path.join(args.dir, "AmadeusFrames.h"), encoding="utf-8").read()
    keep = {k: re.search(r"#define %s (\d+)" % k, old).group(1) for k in
            ("AMADEUS_LISTEN_COUNT", "AMADEUS_TALK_COUNT", "AMADEUS_MOOD_COUNT")}
    consts = "".join(l + "\n" for l in re.findall(r"#define AMADEUS_MOOD_(?!COUNT)[A-Z0-9_]+ \d+", old))
    hdr = """// Tự sinh bởi make_amadeus_frames.py + scripts/patchify_amadeus_frames.py - đừng sửa tay.
#ifndef AMADEUS_FRAMES_H
#define AMADEUS_FRAMES_H

#include <lvgl.h>

#define AMADEUS_PATCHED 1          // bản "ảnh nền + mảnh": AmadeusScreen xếp 3 lớp (nền, mắt, miệng)
#define AMADEUS_FRAME_W %d
#define AMADEUS_FRAME_H %d
#define AMADEUS_LISTEN_COUNT %s
#define AMADEUS_TALK_COUNT %s
#define AMADEUS_MOOD_COUNT %s
%s#define AMADEUS_FRAMES_SWAPPED %d   // 1 nếu sinh bằng --swap (LV_COLOR_16_SWAP 1)

// Vị trí và kích thước các mảnh trên khung gốc (điểm ảnh)
#define AMADEUS_EYE_X %d
#define AMADEUS_EYE_Y %d
#define AMADEUS_EYE_W %d
#define AMADEUS_EYE_H %d
#define AMADEUS_MOUTH_X %d
#define AMADEUS_MOUTH_Y %d
#define AMADEUS_MOUTH_W %d
#define AMADEUS_MOUTH_H %d
#define AMADEUS_MOUTH_LEVELS %d     // 0 = khép, tăng dần = mở to

#if LV_COLOR_DEPTH != 16
#error "AmadeusFrames: frame là RGB565, cần LV_COLOR_DEPTH 16 trong lv_conf.h"
#endif
#if LV_COLOR_16_SWAP != AMADEUS_FRAMES_SWAPPED
#error "AmadeusFrames: lệch LV_COLOR_16_SWAP. Chạy lại make_amadeus_frames.py (thêm hoặc bỏ --swap) rồi patchify"
#endif

extern const lv_img_dsc_t* const amadeus_base[AMADEUS_MOOD_COUNT];                                   // ảnh nền đầy đủ
extern const lv_img_dsc_t* const amadeus_listen_frames[AMADEUS_MOOD_COUNT][AMADEUS_LISTEN_COUNT];    // mảnh mắt
extern const lv_img_dsc_t* const amadeus_talk_frames[AMADEUS_MOOD_COUNT][AMADEUS_TALK_COUNT];        // mảnh mắt
extern const lv_img_dsc_t* const amadeus_mouth_frames[AMADEUS_MOOD_COUNT][AMADEUS_MOUTH_LEVELS];     // mảnh miệng

#endif
""" % (W, H, keep["AMADEUS_LISTEN_COUNT"], keep["AMADEUS_TALK_COUNT"], keep["AMADEUS_MOOD_COUNT"], consts, swapped,
       ex0, ey0, EW, EH, mx0, my0, mw_box, mh_box, LEVELS)

    open(os.path.join(args.dir, "AmadeusFrames.h"), "w", encoding="utf-8").write(hdr)
    out = "".join(cpp)
    for k, v in (("AMADEUS_EYE_W", EW), ("AMADEUS_EYE_H", EH)):
        pass
    open(os.path.join(args.dir, "AmadeusFrames.cpp"), "w", encoding="utf-8").write(out)
    full = sum(f.size for f in frames.values()) * 2
    print("Flash dữ liệu ảnh: %d KB -> %d KB" % (full // 1024, total // 1024))
    print("Sai khác lớn nhất còn sót ngoài mảnh mắt: %d (thang 0..765; càng nhỏ càng khớp ảnh gốc)" % worst)
    if args.preview:
        sheet = np.concatenate(preview_rows, axis=0)
        im = Image.fromarray(sheet)
        # chỉ phóng vùng mặt quanh miệng cho dễ nhìn: cắt theo từng ô
        tiles = []
        for mi in range(moods):
            row = preview_rows[mi]
            for lv in range(LEVELS):
                t = row[:, lv * W:(lv + 1) * W]
                crop = t[max(0, my0 - 26):my0 + mh_box + 10, max(0, mx0 - 20):mx0 + mw_box + 24]
                tiles.append(Image.fromarray(crop).resize((crop.shape[1] * 6, crop.shape[0] * 6), Image.NEAREST))
        wsum = sum(t.size[0] for t in tiles[:LEVELS])
        canvas = Image.new("RGB", (wsum, sum(t.size[1] for t in tiles[::LEVELS])), (40, 40, 48))
        y = 0
        for mi in range(moods):
            x = 0
            for lv in range(LEVELS):
                canvas.paste(tiles[mi * LEVELS + lv], (x, y)); x += tiles[mi * LEVELS + lv].size[0]
            y += tiles[mi * LEVELS].size[1]
        canvas.save(args.preview)
        print("Đã lưu ảnh xem thử:", args.preview)


if __name__ == "__main__":
    main()
