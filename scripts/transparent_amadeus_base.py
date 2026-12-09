#!/usr/bin/env python3
"""
transparent_amadeus_base.py - làm NỀN của ảnh base Amadeus trong suốt (chỉ còn nhân vật), chạy SAU indexify_images.py.

Ảnh base là INDEXED_8BIT (bảng màu BGRA, 256 mục, mỗi điểm ảnh một chỉ số). Script:
  1. đọc amadeus_*_base_map trong src/UI/AmadeusFrames.cpp,
  2. tách nhân vật khỏi nền bằng GrabCut (OpenCV) với vùng gợi ý tiền cảnh/hậu cảnh đặt sẵn cho khung 164x164 hiện tại,
  3. điểm ảnh nền -> một mục bảng màu còn trống có alpha = 0 (không thêm byte nào: kích thước ảnh không đổi),
  4. ghi lại file; --preview xem thử (nhân vật trên nền caro).
Chạy lại an toàn (đã trong suốt thì chạy lại vẫn đọc đúng: nền cũ coi như bỏ trống, GrabCut chạy trên màu còn lại không đủ -> dùng
lại --force-from-original; tốt nhất chạy lại từ bản AmadeusFrames.cpp gốc khi muốn đổi vùng gợi ý).

    python scripts/transparent_amadeus_base.py [--dir src/UI] [--preview out.png] [--erode 1]
Cần: pip install pillow numpy opencv-python
"""
import argparse
import os
import re
import sys

import numpy as np
import cv2
from PIL import Image

W = H = 164
S = 3  # GrabCut chạy ở độ phân giải x3 cho mép mịn


def parse_map(src, name):
    m = re.search(r"(static const uint8_t %s\[\] PROGMEM = \{)(.*?)(\n\};)" % re.escape(name), src, re.S)
    if not m:
        sys.exit("không thấy %s trong AmadeusFrames.cpp" % name)
    data = bytes(int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(2)))
    return m, data


def fmt(data):
    out = []
    for i in range(0, len(data), 16):
        out.append("    " + ",".join("0x%02X" % b for b in data[i:i + 16]) + ",")
    return "\n" + "\n".join(out)


def segment(bgr, erode):
    big = cv2.resize(bgr, (W * S, H * S), interpolation=cv2.INTER_CUBIC)
    n = W * S
    k = n / 492.0
    mask = np.full((n, n), cv2.GC_PR_FGD, np.uint8)

    def box(y0, y1, x0, x1, v):
        mask[int(y0 * k):int(y1 * k), int(x0 * k):int(x1 * k)] = v

    # gợi ý theo khung 492 px (164 x 3): hậu cảnh = góc trái trên, mép trái, vệt sáng trái, góc phải trên
    box(0, 60, 0, 110, cv2.GC_BGD)
    box(0, 200, 0, 25, cv2.GC_BGD)
    box(200, 300, 0, 50, cv2.GC_PR_BGD)
    box(260, 340, 0, 60, cv2.GC_BGD)
    box(0, 40, 440, 492, cv2.GC_BGD)
    box(0, 150, 470, 492, cv2.GC_BGD)
    # tiền cảnh: mặt + tóc + áo
    box(140, 330, 160, 330, cv2.GC_FGD)
    box(40, 140, 150, 350, cv2.GC_FGD)
    box(400, 492, 150, 380, cv2.GC_PR_FGD)
    bg = np.zeros((1, 65), np.float64)
    fg = np.zeros((1, 65), np.float64)
    cv2.grabCut(big, mask, None, bg, fg, 8, cv2.GC_INIT_WITH_MASK)
    fgm = ((mask == cv2.GC_FGD) | (mask == cv2.GC_PR_FGD)).astype(np.uint8) * 255
    m = cv2.resize(fgm, (W, H), interpolation=cv2.INTER_AREA)
    m = (m > 127).astype(np.uint8)
    # giữ thành phần lớn nhất, lấp lỗ nhỏ
    num, lab, stats, _ = cv2.connectedComponentsWithStats(m, connectivity=8)
    if num > 1:
        big_i = 1 + int(np.argmax(stats[1:, cv2.CC_STAT_AREA]))
        m = (lab == big_i).astype(np.uint8)
    inv = 1 - m
    num, lab, stats, _ = cv2.connectedComponentsWithStats(inv, connectivity=4)
    for i in range(1, num):
        if stats[i, cv2.CC_STAT_AREA] < 40:
            m[lab == i] = 1
    if erode > 0:
        m = cv2.erode(m, np.ones((3, 3), np.uint8), iterations=erode)
    # Vai nền nhô ở mép trái đỉnh đầu (khung 164x164, x 50-59, y 13-20): xóa tam giác nằm NGOÀI nét tóc, KHÔNG đụng phần tóc thật
    # (tóc chạm mép trên ảnh là thật, giữ nguyên).
    cv2.fillPoly(m, [np.array([(47, 10), (58, 10), (57, 12), (50, 21), (47, 22)], np.int32)], 0)
    num, lab, stats, _ = cv2.connectedComponentsWithStats(m, connectivity=8)   # giữ lại thành phần lớn nhất
    if num > 1:
        m = (lab == 1 + int(np.argmax(stats[1:, cv2.CC_STAT_AREA]))).astype(np.uint8)
    return m.astype(bool)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dir", default="src/UI")
    ap.add_argument("--preview", default=None)
    ap.add_argument("--erode", type=int, default=1, help="co mép nhân vật N điểm ảnh để bỏ viền màu nền (mặc định 1)")
    args = ap.parse_args()

    path = os.path.join(args.dir, "AmadeusFrames.cpp")
    src = open(path, encoding="utf-8").read()
    names = re.findall(r"static const uint8_t (amadeus_\w+_base_map)\[\] PROGMEM", src)
    if not names:
        sys.exit("không có amadeus_*_base_map (cần bản patchify + indexify)")
    for name in names:
        m, data = parse_map(src, name)
        if len(data) != 1024 + W * H:
            sys.exit("%s: kích thước %d không phải bảng màu 256 + %dx%d" % (name, len(data), W, H))
        pal = np.frombuffer(data[:1024], np.uint8).reshape(256, 4).copy()
        idx = np.frombuffer(data[1024:], np.uint8).reshape(H, W).copy()
        used = set(np.unique(idx).tolist())
        if pal[list(used), 3].min() == 0:
            sys.exit("%s đã có điểm ảnh trong suốt; chạy lại từ AmadeusFrames.cpp gốc" % name)
        free = [i for i in range(256) if i not in used]
        if not free:
            sys.exit("%s: bảng màu đầy, không còn mục trống để làm màu trong suốt" % name)
        t = free[0]
        bgr = pal[idx][:, :, :3].copy()   # bảng màu lưu B,G,R,A
        fgmask = segment(bgr, args.erode)
        pal[t] = (0, 0, 0, 0)
        idx2 = idx.copy()
        idx2[~fgmask] = t
        print("%s: trong suốt %d / %d điểm ảnh, mục bảng màu %d" % (name, int((~fgmask).sum()), W * H, t))
        new = bytes(pal.tobytes()) + idx2.tobytes()
        src = src[:m.start(2)] + fmt(new) + src[m.end(2):]
        if args.preview:
            rgb = pal[idx2][:, :, [2, 1, 0]].astype(np.float32)
            a = (pal[idx2][:, :, 3:4].astype(np.float32)) / 255.0
            yy, xx = np.mgrid[0:H, 0:W]
            chk = (((yy // 8) + (xx // 8)) % 2 * 60 + 40).astype(np.float32)[:, :, None]
            out = (rgb * a + chk * (1 - a)).astype(np.uint8)
            Image.fromarray(out).resize((W * 3, H * 3), Image.NEAREST).save(args.preview)
    open(path, "w", encoding="utf-8", newline="\n").write(src)


if __name__ == "__main__":
    main()
