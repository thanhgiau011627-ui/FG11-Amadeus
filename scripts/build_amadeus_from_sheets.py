#!/usr/bin/env python3
"""
build_amadeus_from_sheets.py - sinh HOÀN CHỈNH AmadeusFrames.{h,cpp} cho NHIỀU avatar (struct AvatarSet) từ ảnh lưới 2x2 (4 khung 512x512).

    python3 scripts/build_amadeus_from_sheets.py --dim 0.5 --iris-dim 0.5   # -> src/UI (bản dùng trong firmware, tối 50%)
    python3 scripts/build_amadeus_from_sheets.py --dim 0 --iris-dim 0 --out assets/amadeus_frames/dim0   # màu gốc, để trong /assets

Avatar 0 KURISU: assets/amadeus_eyes/Base.png (ô 2) + bộ mắt 35 kiểu (bảng EYES). Avatar 1 FRIEREN: assets/Base.png (ô 2) + 12 mắt Narrow/Normal/Roll.png
(bảng FR_EYES, thêm 2 khung nháy mắt ghép). Mắt KHÔNG dùng chung: mỗi avatar có mảnh mắt riêng; bảng FR_ROLE gán 35 vai AmadeusEye -> mảnh Frieren
(chỉ theo logic mắt: nhắm / hé / mở / to / liếc / nháy, bỏ qua màu). Miệng: dùng chung NGUỒN (amadeus_mouths) nhưng biên dịch riêng lên từng base.

    python3 scripts/build_amadeus_from_sheets.py                      # dùng assets/amadeus_eyes/Base.png (khung trái-dưới, giữ nền) + assets/amadeus_eyes/*.png (mắt) + assets/amadeus_mouths/*.png (miệng)
    python3 scripts/build_amadeus_from_sheets.py --preview prev.png   # thêm ảnh xem thử (nền ô vuông + toàn bộ mắt + miệng)

Thay cho chuỗi cũ make_amadeus_frames -> patchify -> indexify -> transparent_amadeus_base -> tune_amadeus_eyes_mouth.
Cần: pip install opencv-python numpy pillow

Các bước: tách khung -> căn affine về khung nền -> thu 164x164 (nền terminal giữ nguyên), làm tối --dim (riêng tròng mắt theo --iris-dim, mặc định giữ màu gốc) ->
  nền = khung BASE_CELL, mắt/miệng của nền thay bằng tư thế "nghỉ" (mắt mở, miệng khép) để mọi mảnh chồng lên khớp ->
  mảnh mắt (indexed 8-bit, 62x24) và mảnh miệng (RGB565, 26x20) cắt từ từng khung, trộn mờ ở mép 3 px vào nền.

Đã lọc các khung giống nhau (so sánh vị trí, độ mở, tròng mắt/ độ mở miệng): từ 16 khung còn 9 tư thế mắt và 8 kiểu miệng.
Bảng EYES / MOUTHS dưới đây: tên -> khung nguồn "sheet_ô" (ô 0..3 đọc trái->phải, trên->dưới). Thêm/bớt tư thế chỉ cần sửa bảng.
Việc chọn tư thế theo mood nằm ở AmadeusScreen.cpp (bảng kLook), không ở file sinh ra.
"""
import argparse, os, sys
import numpy as np, cv2
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from amadeus_sheets_lib import *

ASSETS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets')
BASE_PNG = os.path.join(ASSETS, 'amadeus_eyes', 'Base.png')            # 4 khung mặt trống (không mắt, không miệng) + nền terminal
BASE_CELL = 2                                                          # ô 0..3 trái->phải, trên->dưới: 2 = khung TRÁI-DƯỚI; giữ nguyên nền, không tách
# tên -> (ảnh, ô 0..3 trái->phải, trên->dưới, mô tả). Thứ tự = thứ tự enum AMADEUS_EYE_* trong AmadeusFrames.h
E = lambda f: os.path.join(ASSETS, 'amadeus_eyes', f + '.png')
EYES = [
    ('CLOSED',        (E('calm0'), 2),   'nhắm (dùng chung mọi mood)'),
    # Calm: mắt tím/xanh ngọc nhìn thẳng
    ('CALM_OPEN',     (E('calm0'), 0),   'Calm: mở nhìn thẳng'),
    ('CALM_WIDE',     (E('calm0'), 3),   'Calm: mở to'),
    ('CALM_HALF',     (E('calm1'), 1),   'Calm: mở hé'),
    ('CALM_LOW',      (E('calm1'), 2),   'Calm: mở hé thấp (gần nhắm)'),
    # Shy: đảo mắt, nháy 1 mắt, ngạc nhiên
    ('SHY_REST',      (E('shy0'), 2),    'Shy: mở bình thường'),
    ('SHY_GAZE_A',    (E('shy1'), 0),    'Shy: liếc sang một bên'),
    ('SHY_GAZE_B',    (E('shy1'), 2),    'Shy: liếc lên'),
    ('SHY_GAZE_C',    (E('shy1'), 3),    'Shy: liếc, mí hạ'),
    ('SHY_WINK_L',    (E('shy0'), 0),    'nháy mắt trái (xong câu đùa)'),
    ('SHY_WINK_R',    (E('shy0'), 1),    'nháy mắt phải'),
    ('SHY_SURPRISE',  (E('shy0'), 3),    'ngạc nhiên, mở tròn (đi kèm miệng o)'),
    # Zodiac: mở mắt, mỗi cặp màu một khung; Z_FIRST..Z_FIRST+Z_COUNT-1 liền nhau để xoay màu mỗi lần chớp
    ('Z_AMBER_BLUE',  (E('zodiac1'), 0), 'zodiac hổ phách/xanh dương'),
    ('Z_RED_MINT',    (E('zodiac1'), 1), 'zodiac đỏ/bạc hà'),
    ('Z_GREEN_PURPLE',(E('zodiac1'), 2), 'zodiac lục/tím'),
    ('Z_TEAL_ORANGE', (E('zodiac1'), 3), 'zodiac ngọc/cam'),
    ('Z_PINK_BLUE',   (E('zodiac4'), 0), 'zodiac hồng/xanh dương (chòm sao)'),
    ('Z_YELLOW_PURPLE',(E('zodiac4'), 1),'zodiac vàng/tím (chòm sao)'),
    ('Z_TEAL_RED',    (E('zodiac4'), 2), 'zodiac ngọc/đỏ (chòm sao)'),
    ('Z_PURPLE_GREEN',(E('zodiac4'), 3), 'zodiac tím/lục (chòm sao)'),
    ('Z_PURPLE_YELLOW',(E('zodiac5'), 0),'zodiac tím/vàng'),
    ('Z_GREEN_BLUE',  (E('zodiac5'), 2), 'zodiac lục/xanh dương'),
    ('Z_PINK_ORANGE', (E('zodiac5'), 3), 'zodiac hồng/cam'),
    ('Z_GAZE_A',      (E('zodiac3'), 0), 'zodiac đảo mắt (ngọc/cam)'),
    ('Z_GAZE_B',      (E('zodiac3'), 2), 'zodiac đảo mắt (tím/lục)'),
    ('Z_HALF_A',      (E('zodiac2'), 1), 'zodiac mở hé (hồng/xanh)'),
    ('Z_HALF_B',      (E('zodiac2'), 2), 'zodiac mở hé thấp (hồng/xanh)'),
    # Zodiac mắt TO (Happy giữ mắt to rồi mới thu về mắt thường): 4 màu liền nhau, đổi màu mỗi lần chớp như bộ thường
    ('L_AMBER_BLUE',  (E('zodiac_large'), 0), 'zodiac mắt to hổ phách/xanh dương'),
    ('L_RED_MINT',    (E('zodiac_large'), 1), 'zodiac mắt to đỏ/bạc hà'),
    ('L_GREEN_PURPLE',(E('zodiac_large'), 2), 'zodiac mắt to lục/tím'),
    ('L_TEAL_PURPLE', (E('zodiac_large'), 3), 'zodiac mắt to ngọc/tím'),
]
ZODIAC_FIRST, ZODIAC_LAST = 'Z_AMBER_BLUE', 'Z_PINK_ORANGE'
LARGE_FIRST, LARGE_LAST = 'L_AMBER_BLUE', 'L_TEAL_PURPLE'
MP = lambda n: (os.path.join(ASSETS, 'amadeus_mouths', n + '.png'), None)   # khung 512x512 nguyên (đã tách từ 4 ảnh cũ), None = không có ô
MOUTHS = [   # chỉ lấy phần miệng (elip); má và cằm là của Base
    ('CLOSED',  MP('closed'),  'khép'),
    ('O',       MP('o'),       'chữ o nhỏ'),
    ('SMALL',   MP('small'),   'hé mỏng'),
    ('SMILE_S', MP('smile_s'), 'hé, hơi cười'),
    ('SMILE',   MP('smile'),   'cười rộng'),
    ('MED',     MP('med'),     'mở vừa'),
    ('ROUND_M', MP('round_m'), 'mở vừa, tròn'),
    ('BIG',     MP('big'),     'mở to'),
    ('SMIRK',   (E('zodiac_large'), 0), 'cười mỉm khép (Happy lúc nghe)'),
    ('ZDART',   (E('zodiac3'), 2),      'miệng khép riêng của bộ zodiac đảo mắt'),
]


def hexlines(vals, fmt, per):
    return ',\n'.join('    ' + ','.join(fmt % v for v in vals[i:i + per]) for i in range(0, len(vals), per))


def quant(rgb, colors):
    im = Image.fromarray(np.clip(rgb + 0.5, 0, 255).astype(np.uint8)).quantize(colors, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = np.array(im.getpalette()[:3 * colors], np.uint8).reshape(-1, 3)
    return np.asarray(im).astype(np.uint8), pal


def quant_km(rgb, colors=256, w_iris=3):
    """Lượng tử hóa bằng k-means trong không gian LAB (sai số màu trung bình ~1 ΔE, median-cut ~2 ΔE), điểm ảnh tròng mắt được nhân trọng số."""
    cv2.setRNGSeed(1)                                   # kết quả giống nhau mỗi lần chạy
    u8 = np.clip(rgb + 0.5, 0, 255).astype(np.uint8)
    L = cv2.cvtColor(u8, cv2.COLOR_RGB2LAB).reshape(-1, 3).astype(np.float32)
    sat = cv2.cvtColor(u8, cv2.COLOR_RGB2HSV)[..., 1].reshape(-1) > 110
    data = np.concatenate([L] + [L[sat]] * (w_iris - 1))
    _, _, C = cv2.kmeans(data, colors, None, (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_MAX_ITER, 60, 0.3), 3, cv2.KMEANS_PP_CENTERS)
    idx = ((L[:, None, :] - C[None]) ** 2).sum(-1).argmin(1).astype(np.uint8).reshape(u8.shape[:2])
    pal = cv2.cvtColor(np.clip(C + 0.5, 0, 255).astype(np.uint8)[None], cv2.COLOR_LAB2RGB)[0]
    return idx, pal


def indexed_bytes(idx, pal, transparent=None):
    p = np.zeros((256, 4), np.uint8)
    p[:, 3] = 255
    p[:len(pal), 0] = pal[:, 2]; p[:len(pal), 1] = pal[:, 1]; p[:len(pal), 2] = pal[:, 0]     # BGRA
    if transparent is not None:
        p[transparent] = (0, 0, 0, 0)
    return np.concatenate([p.reshape(-1), idx.reshape(-1)]).astype(np.uint8)


def rgb565(c):
    c = np.clip(c + 0.5, 0, 255).astype(np.uint32)
    return (((c[..., 0] >> 3) << 11) | ((c[..., 1] >> 2) << 5) | (c[..., 2] >> 3)).astype(np.uint16).reshape(-1)


# ---------------------------------------------------------------------------------------------------------------------
# Avatar 1 FRIEREN: bộ mắt riêng 12 khung (Narrow/Normal/Roll.png, mỗi ảnh 4 ô) + 2 khung nháy mắt ghép từ chúng.
FR = lambda f: os.path.join(ASSETS, f + '.png')
FR_BASE_PNG = FR('Base')
FR_EYE_ZONES = [((203, 231), (36, 26)), ((314, 231), (36, 26))]
FR_IRIS_R = 22
FR_EYES = [   # tên -> (ảnh, ô) | ('wink', 'L'/'R'); Roll3 trùng Normal3 nên bỏ
    ('CLOSED',  (FR('Narrow'), 0)), ('HALF',    (FR('Narrow'), 1)), ('WIDE_A',  (FR('Narrow'), 2)), ('WIDE_B',  (FR('Narrow'), 3)),
    ('OPEN_0',  (FR('Normal'), 0)), ('OPEN_1',  (FR('Normal'), 1)), ('OPEN_2',  (FR('Normal'), 2)), ('OPEN_3',  (FR('Normal'), 3)),
    ('UP',      (FR('Roll'), 0)),   ('SIDE_A',  (FR('Roll'), 1)),   ('SIDE_B',  (FR('Roll'), 2)),
    ('WINK_L',  ('wink', 'L')),     ('WINK_R',  ('wink', 'R')),
]
# vai AmadeusEye -> khung Frieren (chỉ theo logic mắt, không theo màu). Các khung Z_* xoay qua 4 khung mở thường để vẫn đổi màu mỗi lần chớp.
FR_ROLE = {
    'CLOSED': 'CLOSED', 'CALM_OPEN': 'OPEN_0', 'CALM_WIDE': 'WIDE_B', 'CALM_HALF': 'HALF', 'CALM_LOW': 'HALF',
    'SHY_REST': 'OPEN_0', 'SHY_GAZE_A': 'SIDE_A', 'SHY_GAZE_B': 'UP', 'SHY_GAZE_C': 'SIDE_B',
    'SHY_WINK_L': 'WINK_L', 'SHY_WINK_R': 'WINK_R', 'SHY_SURPRISE': 'WIDE_B',
    'Z_GAZE_A': 'SIDE_A', 'Z_GAZE_B': 'SIDE_B', 'Z_HALF_A': 'HALF', 'Z_HALF_B': 'HALF',
}
_ZOPEN = ['OPEN_0', 'OPEN_1', 'OPEN_2', 'OPEN_3']
_LARGE = ['WIDE_B', 'WIDE_A', 'WIDE_B', 'WIDE_A']
for _i, (_n, _s, _d) in enumerate(EYES):
    if _n.startswith('Z_') and _n not in FR_ROLE:
        FR_ROLE[_n] = _ZOPEN[(_i - [x[0] for x in EYES].index(ZODIAC_FIRST)) % 4]
    elif _n.startswith('L_'):
        FR_ROLE[_n] = _LARGE[_i - [x[0] for x in EYES].index(LARGE_FIRST)]
assert set(FR_ROLE) == {n for n, _, _ in EYES}, set(n for n, _, _ in EYES) ^ set(FR_ROLE)


def build(a):
    os.makedirs(a.out, exist_ok=True)
    k_base512 = split_sheet(BASE_PNG)[BASE_CELL]
    f_base512 = split_sheet(FR_BASE_PNG)[BASE_CELL]
    cache = {}

    def sheet(path, k):
        if path not in cache:
            cache[path] = split_sheet(path) if k is not None else [cv2.cvtColor(cv2.imread(path), cv2.COLOR_BGR2RGB)]
        return cache[path][k or 0]

    def getter(base512):
        def get(src):
            c = align_to(base512, sheet(*src))
            return refine_translate(base512, c, ((110, 180), (262, 330)))
        return get

    def wink(get, side):
        a_, b_ = get((FR('Normal'), 0)), get((FR('Narrow'), 0))
        x = np.arange(CELL, dtype=np.float32)
        ramp = np.clip((x - 247) / 20.0, 0, 1)                      # 0 = trái (khung nhắm), 1 = phải (khung mở)
        w = (ramp if side == 'L' else 1 - ramp)[None, :, None]       # L: mắt trái (trong ảnh) nhắm
        return b_ * (1 - w) + a_ * w if side == 'L' else a_ * w + b_ * (1 - w)

    avatars = [
        dict(name='kurisu', base512=k_base512, zones=EYE_ZONES, iris_r=28, rect=EYE,
             eyes=[(n, s) for n, s, _ in EYES], role=None, get=getter(k_base512)),
        dict(name='frieren', base512=f_base512, zones=FR_EYE_ZONES, iris_r=FR_IRIS_R, rect=zone_rect(FR_EYE_ZONES),
             eyes=FR_EYES, role=FR_ROLE, get=getter(f_base512)),
    ]
    kget = avatars[0]['get']                                          # nguồn miệng căn theo base Kurisu (hình học miệng hai base khớp nhau)
    mx, my, mw, mh = MOUTH
    cpp = ['// Tự sinh bởi scripts/build_amadeus_from_sheets.py (--dim %g --iris-dim %g) từ assets/ - đừng sửa tay.' % (a.dim, a.iris_dim),
           '#include <Arduino.h>', '#include "AmadeusFrames.h"', '', '#ifndef PROGMEM', '#define PROGMEM', '#endif', '']
    desc, total, prevs = [], 0, []
    for av in avatars:
        n, b512 = av['name'], av['base512']
        bs = to_small(b512, a.dim)
        idx, pal = quant(bs, 256)
        bb = indexed_bytes(idx, pal); total += len(bb)
        cpp += ['static const uint8_t amadeus_%s_base_map[] PROGMEM = {' % n, hexlines(bb, '0x%02X', 16), '};',
                'static const lv_img_dsc_t amadeus_%s_base = {' % n,
                '    { LV_IMG_CF_INDEXED_8BIT, 0, 0, AMADEUS_FRAME_W, AMADEUS_FRAME_H },', '    %d,' % len(bb), '    amadeus_%s_base_map' % n, '};', '']
        ex, ey, ew, eh = av['rect']
        eye_p, mouth_p = {}, {}
        for name, src in av['eyes']:
            fr = wink(av['get'], src[1]) if src[0] == 'wink' else av['get'](src)
            p = compose(bs, fr, b512, av['zones'], av['rect'], a.dim, a.iris_dim, av['iris_r'])
            eye_p[name] = p
            i2, pl = quant_km(p, 256); b = indexed_bytes(i2, pl); total += len(b)
            cpp += ['static const uint8_t amadeus_%s_eye_%s_map[] PROGMEM = {' % (n, name.lower()), hexlines(b, '0x%02X', 16), '};',
                    'static const lv_img_dsc_t amadeus_%s_eye_%s = {' % (n, name.lower()),
                    '    { LV_IMG_CF_INDEXED_8BIT, 0, 0, %d, %d },' % (ew, eh), '    %d,' % len(b), '    amadeus_%s_eye_%s_map' % (n, name.lower()), '};', '']
        for name, src, _ in MOUTHS:
            p = compose(bs, kget(src), b512, MOUTH_ZONES, MOUTH, a.dim)
            mouth_p[name] = p
            v = rgb565(p); total += v.size * 2
            cpp += ['static const uint16_t amadeus_%s_mouth_%s_map[] PROGMEM = {' % (n, name.lower()), hexlines(v, '0x%04X', 12), '};',
                    'static const lv_img_dsc_t amadeus_%s_mouth_%s = {' % (n, name.lower()),
                    '    { LV_IMG_CF_TRUE_COLOR, 0, 0, AMADEUS_MOUTH_W, AMADEUS_MOUTH_H },', '    AMADEUS_MOUTH_W * AMADEUS_MOUTH_H * 2,',
                    '    (const uint8_t *)amadeus_%s_mouth_%s_map' % (n, name.lower()), '};', '']
        slot = [(e, (av['role'] or {}).get(e, e)) for e, _, _ in EYES]       # vai AmadeusEye -> tên mảnh của avatar này
        cpp += ['static const lv_img_dsc_t* const amadeus_%s_eyes[AMADEUS_EYE_COUNT] = {' % n
                + ','.join('\n    &amadeus_%s_eye_%s' % (n, t.lower()) for _, t in slot) + '\n};', '',
                'static const lv_img_dsc_t* const amadeus_%s_mouths[AMADEUS_MOUTH_COUNT] = {' % n
                + ','.join('\n    &amadeus_%s_mouth_%s' % (n, e.lower()) for e, _, _ in MOUTHS) + '\n};', '']
        desc.append('    { "%s", &amadeus_%s_base, amadeus_%s_eyes, amadeus_%s_mouths, %d, %d, %d, %d },' % (n, n, n, n, ex, ey, mx, my))
        prevs.append((n, bs, eye_p, mouth_p, av['rect'], slot))
    cpp += ['const AvatarSet amadeus_avatars[AMADEUS_AVATAR_COUNT] = {'] + desc + ['};', '']
    open(os.path.join(a.out, 'AmadeusFrames.cpp'), 'w').write('\n'.join(cpp))

    names = [n for n, _, _ in EYES]
    zf, zl = names.index(ZODIAC_FIRST), names.index(ZODIAC_LAST)
    h = ['// Tự sinh bởi scripts/build_amadeus_from_sheets.py (--dim %g --iris-dim %g) - đừng sửa tay.' % (a.dim, a.iris_dim),
         '#ifndef AMADEUS_FRAMES_H', '#define AMADEUS_FRAMES_H', '', '#include <lvgl.h>', '',
         '#define AMADEUS_PATCHED 1          // nền + mảnh: AmadeusScreen xếp 3 lớp (nền, mắt, miệng)',
         '#define AMADEUS_FRAME_W %d' % SIZE, '#define AMADEUS_FRAME_H %d' % SIZE, '#define AMADEUS_MOOD_COUNT 1       // số bộ nền theo mood (mọi biểu cảm dùng chung nền, khác nhau ở mắt/miệng: kLook trong AmadeusScreen.cpp)',
         '#define AMADEUS_MOUTH_W %d' % mw, '#define AMADEUS_MOUTH_H %d' % mh,
         '#define AMADEUS_FRAMES_SWAPPED 0   // 1 nếu LV_COLOR_16_SWAP 1', '',
         '#if LV_COLOR_DEPTH != 16', '#error "AmadeusFrames: frame là RGB565, cần LV_COLOR_DEPTH 16 trong lv_conf.h"', '#endif',
         '#if LV_COLOR_16_SWAP != AMADEUS_FRAMES_SWAPPED',
         '#error "AmadeusFrames: lệch LV_COLOR_16_SWAP. Chạy lại build_amadeus_from_sheets.py (đổi AMADEUS_FRAMES_SWAPPED)"', '#endif', '',
         '// Tư thế mắt (chỉ số vào AvatarSet::eyes[]; mọi avatar dùng CHUNG bảng vai này, mỗi avatar tự gán mảnh ảnh cho từng vai)', 'enum AmadeusEye : uint8_t {']
    h += ['    AMADEUS_EYE_%s,%s// %s' % (n, ' ' * max(1, 16 - len(n)), d) for n, _, d in EYES] + ['    AMADEUS_EYE_COUNT', '};',
          '#define AMADEUS_EYE_Z_FIRST AMADEUS_EYE_%s     // các vai zodiac mở mắt liền nhau (xoay khung mỗi lần chớp)' % ZODIAC_FIRST,
          '#define AMADEUS_EYE_Z_COUNT %d' % (zl - zf + 1), '',
          '#define AMADEUS_EYE_L_FIRST AMADEUS_EYE_%s     // các vai mắt TO liền nhau' % LARGE_FIRST,
          '#define AMADEUS_EYE_L_COUNT %d' % (names.index(LARGE_LAST) - names.index(LARGE_FIRST) + 1), '',
          '// Kiểu miệng (chỉ số vào AvatarSet::mouths[])', 'enum AmadeusMouth : uint8_t {']
    h += ['    AMADEUS_MOUTH_%s,%s// %s' % (n, ' ' * max(1, 9 - len(n)), d) for n, _, d in MOUTHS] + ['    AMADEUS_MOUTH_COUNT', '};', '',
          '// Nhân vật (avatar). Thứ tự = chỉ số lưu NVS; thêm avatar: bảng AVATARS trong script + enum này',
          'enum AmadeusAvatarId : uint8_t { AMADEUS_AVATAR_KURISU, AMADEUS_AVATAR_FRIEREN, AMADEUS_AVATAR_COUNT };', '',
          '// Một bộ avatar: nền + bảng mắt/miệng + vị trí mảnh trên khung 164x164',
          'struct AvatarSet {', '    const char *name;', '    const lv_img_dsc_t *base;', '    const lv_img_dsc_t *const *eyes;      // [AMADEUS_EYE_COUNT]',
          '    const lv_img_dsc_t *const *mouths;    // [AMADEUS_MOUTH_COUNT]', '    int16_t eyeX, eyeY, mouthX, mouthY;', '};',
          'extern const AvatarSet amadeus_avatars[AMADEUS_AVATAR_COUNT];', '', '#endif', '']
    open(os.path.join(a.out, 'AmadeusFrames.h'), 'w').write('\n'.join(h))
    print('%s: dữ liệu ảnh ~%d KB (%d avatar)' % (a.out, total // 1024, len(avatars)))

    if a.preview:   # mỗi avatar: mọi tư thế mắt đã gán cho vai (miệng khép), rồi mọi miệng; nền ô vuông không cần (nền opaque)
        gain = 1.0 / max(1e-6, 1 - a.dim) * (0.85 if a.dim else 1.0)
        for n, bs, eye_p, mouth_p, erect, slot in prevs:
            ex, ey, ew, eh = erect
            tiles = []
            for e, t in slot:
                f = bs.copy(); f[my:my + mh, mx:mx + mw] = mouth_p['CLOSED']; f[ey:ey + eh, ex:ex + ew] = eye_p[t]
                tiles.append((f, e))
            rest = eye_p[slot[1][1]]
            for m in MOUTHS:
                f = bs.copy(); f[ey:ey + eh, ex:ex + ew] = rest; f[my:my + mh, mx:mx + mw] = mouth_p[m[0]]
                tiles.append((f, m[0]))
            per = 8; rows = (len(tiles) + per - 1) // per
            sheet_ = Image.new('RGB', (per * 208, rows * 176), (30, 30, 30))
            for i, (f, _) in enumerate(tiles):
                im = Image.fromarray(np.clip(f * gain, 0, 255).astype(np.uint8)).crop((30, 30, 134, 118)).resize((208, 176), Image.LANCZOS)
                sheet_.paste(im, ((i % per) * 208, (i // per) * 176))
            sheet_.save('%s_%s.png' % (a.preview.rsplit('.', 1)[0], n))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', default=os.path.join(here, '..', 'src', 'UI'))
    ap.add_argument('--dim', type=float, default=0.5, help='làm tối ảnh N (0..1), mặc định 0.5')
    ap.add_argument('--iris-dim', type=float, default=0.5, help='làm tối riêng TRÒNG MẮT; để bằng --dim thì cả ảnh tối đồng đều')
    ap.add_argument('--preview', help='tiền tố ảnh xem thử (ra <tiền tố>_kurisu.png, <tiền tố>_frieren.png)')
    build(ap.parse_args())


if __name__ == '__main__':
    main()
