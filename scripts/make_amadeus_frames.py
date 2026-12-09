#!/usr/bin/env python3
"""
make_amadeus_frames.py - tạo AmadeusFrames.h / AmadeusFrames.cpp (ảnh động Listen/Talk, RGB565, LVGL 8)

Cách dùng:
  # 1) Sinh frame mẫu (vòng sóng nghe + thanh âm nói) theo màu giao diện hiện tại
  python3 make_amadeus_frames.py --out .

  # 2) Dùng ảnh của bạn: thư mục chứa listen_*.png (hoặc listen.gif) và talk_*.png (hoặc talk.gif)
  python3 make_amadeus_frames.py --src ./my_frames --out .

  # Mặc định (không cần ghi): --max-frames 8, --dim 50, --out = <repo>/src/UI (từ tools/Frames là ../../src/UI)
  python make_amadeus_frames.py --set calm=frames_calm

  Tùy chọn:
    --listen N --talk N   số frame khi sinh mẫu (3-6)
    --set NAME=DIR        (lặp lại được) nhiều bộ biểu cảm, ví dụ --set calm=char/calm --set shy=char/shy.
                          Bộ đầu tiên là mood 0 (mặc định). Mỗi bộ cần listen_* và talk_*, số khung phải bằng nhau.
    --swap                đổi thứ tự byte RGB565 (dùng khi lv_conf.h có LV_COLOR_16_SWAP 1)
    --size 164            kích thước vuông của frame
    --dim 50              làm tối ảnh của bạn N phần trăm (mặc định 50; 0 = giữ nguyên). Chỉ nhân sáng phần ảnh, nền trong suốt vẫn khớp nền giao diện
    --max-frames N        số khung tối đa mỗi loại (nghe/nói) khi đọc ảnh của bạn (mặc định 6, tối đa 24)

Mỗi frame 164x164 RGB565 = 53,792 byte flash. 4 + 4 frame = ~430 KB.
"""
import argparse
import glob
import math
import os
import sys

import numpy as np
from PIL import Image, ImageOps, ImageSequence

SS = 2  # siêu lấy mẫu để mép mịn

BG = np.array([5, 5, 10], np.float32)          # trùng nền 0x05050A của giao diện
CYAN = np.array([0, 255, 204], np.float32)     # 0x00FFCC
AQUA = np.array([0, 255, 255], np.float32)     # 0x00FFFF
MAG = np.array([255, 0, 85], np.float32)       # 0xFF0055


class Canvas:
    def __init__(self, size):
        self.size = size
        n = size * SS
        ys, xs = np.mgrid[0:n, 0:n].astype(np.float32)
        c = (n - 1) / 2.0
        self.X = xs - c
        self.Y = ys - c
        self.R = np.sqrt(self.X ** 2 + self.Y ** 2) / SS   # bán kính theo pixel đầu ra
        self.img = np.zeros((n, n, 3), np.float32) + BG

    def add(self, color, alpha):
        self.img += alpha[..., None] * color[None, None, :]

    def ring(self, rad, thick, color, strength=1.0):
        d = np.abs(self.R - rad)
        a = np.clip((thick / 2.0 + 0.7 - d) / 1.4, 0, 1) * strength
        self.add(color, a)

    def orb(self, rad, c_in, c_out, glow=14.0, glow_strength=0.5):
        outside = np.clip(self.R - rad, 0, None)
        g = np.exp(-outside / glow) * (self.R > rad) * glow_strength
        self.add(c_out, g)
        inside = np.clip((rad + 0.7 - self.R) / 1.4, 0, 1)
        t = np.clip(self.R / max(rad, 1e-3), 0, 1) ** 1.5
        col = c_in[None, None, :] * (1 - t[..., None]) + c_out[None, None, :] * t[..., None]
        self.img = self.img * (1 - inside[..., None]) + col * inside[..., None]

    def bar(self, ang, r_in, length, width, color):
        ca, sa = math.cos(ang), math.sin(ang)
        a = (self.X * ca + self.Y * sa) / SS
        p = (-self.X * sa + self.Y * ca) / SS
        da = np.clip(a, r_in, r_in + length)
        d = np.sqrt((a - da) ** 2 + p ** 2)
        cov = np.clip((width / 2.0 + 0.7 - d) / 1.4, 0, 1)
        self.add(color, cov)

    def to_image(self):
        arr = np.clip(self.img, 0, 255).astype(np.uint8)
        return Image.fromarray(arr, "RGB").resize((self.size, self.size), Image.LANCZOS)


def lerp(a, b, t):
    return a * (1 - t) + b * t


def frame_listen(size, k, n):
    """Nghe: vòng sóng lan ra từ lõi đang thở."""
    s = size / 164.0
    c = Canvas(size)
    ph = k / n
    for j in range(3):
        p = (ph + j / 3.0) % 1.0
        c.ring((34 + p * 46) * s, (3.2 - 1.4 * p) * s, CYAN, (1 - p) ** 1.2 * 0.9)
    c.ring(78 * s, 1.2 * s, CYAN, 0.18)
    rad = (25 + 3 * math.sin(2 * math.pi * ph)) * s
    c.orb(rad, np.array([210, 255, 248], np.float32), np.array([0, 200, 170], np.float32), glow=14 * s)
    return c.to_image()


def frame_talk(size, k, n):
    """Nói: thanh âm hướng tâm nhảy theo nhịp, lõi hồng."""
    s = size / 164.0
    c = Canvas(size)
    ph = k / n
    bars = 28
    for i in range(bars):
        th = 2 * math.pi * i / bars
        m = 1 + (i % 2)
        amp = 0.5 + 0.5 * math.sin(2 * math.pi * m * ph + i * 2.3)
        c.bar(th, 36 * s, (5 + 30 * amp) * s, 4.2 * s, lerp(CYAN, MAG, amp))
    c.ring(33 * s, 1.6 * s, MAG, 0.5)
    rad = (24 + 2.5 * math.sin(4 * math.pi * ph)) * s
    c.orb(rad, np.array([255, 205, 222], np.float32), np.array([230, 0, 80], np.float32), glow=12 * s)
    return c.to_image()


def load_user_frames(src, prefix, size, limit=8, dim=0.0):
    files = sorted(glob.glob(os.path.join(src, prefix + "*")))
    frames = []
    for f in files:
        try:
            im = Image.open(f)
        except Exception as e:  # noqa: BLE001
            print(f"  bỏ qua {f}: {e}")
            continue
        for fr in ImageSequence.Iterator(im):
            rgba = fr.convert("RGBA")
            if dim > 0:                                  # tối đi N%: chỉ nhân RGB, giữ alpha để nền trong suốt vẫn đúng màu nền giao diện
                k = max(0.0, 1.0 - dim / 100.0)
                a = np.asarray(rgba).astype(np.float32)
                a[..., :3] *= k
                rgba = Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")
            bg = Image.new("RGBA", rgba.size, tuple(int(v) for v in BG) + (255,))
            bg.alpha_composite(rgba)
            frames.append(ImageOps.fit(bg.convert("RGB"), (size, size), Image.LANCZOS))
            if len(frames) >= limit:
                return frames
    return frames


def to_rgb565(img, swap):
    a = np.asarray(img.convert("RGB"), dtype=np.uint16)
    v = ((a[..., 0] >> 3) << 11) | ((a[..., 1] >> 2) << 5) | (a[..., 2] >> 3)
    if swap:
        v = ((v & 0xFF) << 8) | (v >> 8)
    return v.reshape(-1)


def c_array(name, values):
    lines = []
    for i in range(0, len(values), 16):
        lines.append("    " + ",".join("0x%04X" % x for x in values[i:i + 16]) + ",")
    return "static const uint16_t %s_map[] PROGMEM = {\n%s\n};\n" % (name, "\n".join(lines))


def main():
    for stream in (sys.stdout, sys.stderr):   # Windows: console cp1252 không in được tiếng Việt
        try:
            stream.reconfigure(encoding="utf-8", errors="replace")
        except Exception:  # noqa: BLE001
            pass
    ap = argparse.ArgumentParser()
    here = os.path.dirname(os.path.abspath(__file__))
    default_out = os.path.normpath(os.path.join(here, "..", "..", "src", "UI"))   # tools/Frames -> <repo>/src/UI
    ap.add_argument("--out", default=default_out if os.path.isdir(default_out) else ".",
                    help="thư mục xuất (mặc định: <repo>/src/UI nếu script nằm ở tools/Frames)")
    ap.add_argument("--dim", type=float, default=50.0, help="làm tối ảnh của bạn N%% (mặc định 50, 0 = không)")
    ap.add_argument("--src", default=None)
    ap.add_argument("--set", action="append", default=[], metavar="NAME=DIR")
    ap.add_argument("--listen", type=int, default=4)
    ap.add_argument("--talk", type=int, default=4)
    ap.add_argument("--size", type=int, default=164)
    ap.add_argument("--max-frames", type=int, default=8, help="số khung tối đa mỗi loại khi dùng ảnh của bạn (mặc định 8)")
    ap.add_argument("--swap", action="store_true")
    ap.add_argument("--preview", default=None, help="đường dẫn ảnh xem trước (PNG)")
    args = ap.parse_args()

    size = args.size
    if not 1 <= args.max_frames <= 24:
        sys.exit("--max-frames phải từ 1 đến 24")
    for nm, v in (("listen", args.listen), ("talk", args.talk)):
        if not 1 <= v <= 6:
            sys.exit("--%s phải từ 1 đến 6" % nm)

    # sets = [(tên, [khung nghe], [khung nói])]
    sets = []
    if args.set:
        for item in args.set:
            if "=" not in item:
                sys.exit("--set cần dạng NAME=DIR, nhận được: %s" % item)
            name, d = item.split("=", 1)
            name = name.strip().lower()
            if not name.isidentifier():
                sys.exit("Tên bộ không hợp lệ: %s" % name)
            li = load_user_frames(d, "listen", size, args.max_frames, args.dim)
            ta = load_user_frames(d, "talk", size, args.max_frames, args.dim)
            if not li or not ta:
                sys.exit("Không tìm thấy listen_* hoặc talk_* trong %s" % d)
            sets.append((name, li, ta))
        nl = min(len(x[1]) for x in sets)
        nt = min(len(x[2]) for x in sets)
        if any(len(x[1]) != nl or len(x[2]) != nt for x in sets):
            print("Cảnh báo: số khung giữa các bộ không bằng nhau, cắt về %d nghe / %d nói" % (nl, nt))
        sets = [(n, li[:nl], ta[:nt]) for n, li, ta in sets]
    elif args.src:
        listen = load_user_frames(args.src, "listen", size, args.max_frames, args.dim)
        talk = load_user_frames(args.src, "talk", size, args.max_frames, args.dim)
        if not listen or not talk:
            sys.exit("Không tìm thấy listen_* hoặc talk_* trong %s" % args.src)
        sets = [("calm", listen, talk)]
    else:
        sets = [("calm",
                 [frame_listen(size, k, args.listen) for k in range(args.listen)],
                 [frame_talk(size, k, args.talk) for k in range(args.talk)])]

    nl, nt = len(sets[0][1]), len(sets[0][2])
    nm = len(sets)
    swapped = 1 if args.swap else 0
    os.makedirs(args.out, exist_ok=True)

    # ---------- AmadeusFrames.h ----------
    h = []
    h.append("// Tự sinh bởi make_amadeus_frames.py - đừng sửa tay, hãy chạy lại script.\n")
    h.append("#ifndef AMADEUS_FRAMES_H\n#define AMADEUS_FRAMES_H\n\n#include <lvgl.h>\n\n")
    h.append("#define AMADEUS_FRAME_W %d\n#define AMADEUS_FRAME_H %d\n" % (size, size))
    h.append("#define AMADEUS_LISTEN_COUNT %d\n#define AMADEUS_TALK_COUNT %d\n" % (nl, nt))
    h.append("#define AMADEUS_MOOD_COUNT %d\n" % nm)
    for i, (name, _, _) in enumerate(sets):
        h.append("#define AMADEUS_MOOD_%s %d\n" % (name.upper(), i))
    h.append("#define AMADEUS_FRAMES_SWAPPED %d   // 1 nếu sinh bằng --swap (LV_COLOR_16_SWAP 1)\n\n" % swapped)
    h.append("#if LV_COLOR_DEPTH != 16\n#error \"AmadeusFrames: frame là RGB565, cần LV_COLOR_DEPTH 16 trong lv_conf.h\"\n#endif\n")
    h.append("#if LV_COLOR_16_SWAP != AMADEUS_FRAMES_SWAPPED\n")
    h.append("#error \"AmadeusFrames: lệch LV_COLOR_16_SWAP. Chạy lại make_amadeus_frames.py (thêm hoặc bỏ --swap)\"\n#endif\n\n")
    h.append("// Bảng khung theo biểu cảm: amadeus_listen_frames[mood][i], amadeus_talk_frames[mood][i]\n")
    h.append("extern const lv_img_dsc_t* const amadeus_listen_frames[AMADEUS_MOOD_COUNT][AMADEUS_LISTEN_COUNT];\n")
    h.append("extern const lv_img_dsc_t* const amadeus_talk_frames[AMADEUS_MOOD_COUNT][AMADEUS_TALK_COUNT];\n\n#endif\n")
    with open(os.path.join(args.out, "AmadeusFrames.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(h))

    # ---------- AmadeusFrames.cpp ----------
    c = []
    c.append("// Tự sinh bởi make_amadeus_frames.py - đừng sửa tay.\n")
    c.append("#include <Arduino.h>\n#include \"AmadeusFrames.h\"\n\n")
    c.append("#ifndef PROGMEM\n#define PROGMEM\n#endif\n\n")

    seen = {}      # nội dung khung -> tên đã sinh: khung GIỐNG HỆT (nghe/nói/biểu cảm khác) chỉ lưu MỘT lần trong flash
    dup = [0]

    def emit(setname, prefix, frames):
        names = []
        for i, im in enumerate(frames):
            v565 = to_rgb565(im, args.swap)
            key = v565.tobytes()
            if key in seen:
                names.append(seen[key])
                dup[0] += 1
                continue
            name = "amadeus_%s_%s_%d" % (setname, prefix, i)
            seen[key] = name
            c.append(c_array(name, v565))
            c.append("static const lv_img_dsc_t %s = {\n" % name)
            c.append("    { LV_IMG_CF_TRUE_COLOR, 0, 0, AMADEUS_FRAME_W, AMADEUS_FRAME_H },\n")
            c.append("    AMADEUS_FRAME_W * AMADEUS_FRAME_H * 2,\n")
            c.append("    (const uint8_t *)%s_map\n};\n\n" % name)
            names.append(name)
        return names

    lnames, tnames = [], []
    for setname, li, ta in sets:
        lnames.append(emit(setname, "listen", li))
        tnames.append(emit(setname, "talk", ta))

    c.append("const lv_img_dsc_t* const amadeus_listen_frames[AMADEUS_MOOD_COUNT][AMADEUS_LISTEN_COUNT] = {\n")
    c.append(",\n".join("    { " + ", ".join("&" + n for n in row) + " }" for row in lnames) + "\n};\n\n")
    c.append("const lv_img_dsc_t* const amadeus_talk_frames[AMADEUS_MOOD_COUNT][AMADEUS_TALK_COUNT] = {\n")
    c.append(",\n".join("    { " + ", ".join("&" + n for n in row) + " }" for row in tnames) + "\n};\n")
    with open(os.path.join(args.out, "AmadeusFrames.cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(c))

    total = len(seen) * size * size * 2
    if (args.set or args.src) and args.dim > 0:
        print("Đã làm tối ảnh %.0f%% (--dim)" % args.dim)
    print("%d bộ biểu cảm (%s), mỗi bộ %d nghe + %d nói, %dx%d, swap=%d" %
          (nm, ", ".join(x[0] for x in sets), nl, nt, size, size, swapped))
    print("Khung duy nhất: %d / %d (bỏ %d khung trùng nội dung)" % (len(seen), nm * (nl + nt), dup[0]))
    print("Flash dữ liệu ảnh: %d byte (%.0f KB)" % (total, total / 1024.0))
    if total > 1024 * 1024:
        print("CẢNH BÁO: ảnh chiếm hơn 1 MB flash (partition huge_app chỉ ~3 MB cho cả chương trình). "
              "Giảm số khung, giảm --size hoặc bớt bộ biểu cảm.")

    if args.preview:
        pad = 8
        rows = []
        for _, li, ta in sets:
            rows.append(li)
            rows.append(ta)
        cols = max(len(r) for r in rows)
        sheet = Image.new("RGB", (cols * (size + pad) + pad, len(rows) * (size + pad) + pad), (60, 60, 70))
        for r, frames in enumerate(rows):
            for i, im in enumerate(frames):
                sheet.paste(im, (pad + i * (size + pad), pad + r * (size + pad)))
        sheet.save(args.preview)
        print("Đã lưu ảnh xem trước:", args.preview)


if __name__ == "__main__":
    main()