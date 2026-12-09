"""Thư viện dùng chung cho build_amadeus_from_sheets.py: tách 4 ảnh x 4 khung, căn chỉnh, tách nền, cắt mảnh mắt/miệng."""
import cv2, numpy as np

SIZE = 164            # khung đầu ra vuông
CELL = 512            # mỗi khung trong ảnh gốc 512x512 (lưới 2x2 trên ảnh 1024x1024)
# Vùng ghép (khung 512 gốc): hình elip chứ không phải chữ nhật -> chỉ lấy đúng phần mắt/miệng, má và cằm giữ của nền
EYE_ZONES = [((212, 212), (48, 36)), ((314, 212), (48, 36))]     # (tâm x,y), (bán trục a,b); hai mắt tách nhau để không chạm mái tóc giữa
MOUTH_ZONES = [((257, 302), (38, 26))]
ZONE_FEATHER = 4.0    # px (khung 512): mép mờ dần của elip
FEATHER = 3.0         # px (khung 164) cho blended_patch cũ (không còn dùng trong build mới)
PAD = 3               # px khung 164: lề thêm quanh hình elip khi tính hình chữ nhật mảnh


def zone_alpha(zones, feather=ZONE_FEATHER):
    m = np.zeros((CELL, CELL), np.uint8)
    for c, a in zones:
        cv2.ellipse(m, c, a, 0, 0, 360, 255, -1)
    return cv2.GaussianBlur(m, (0, 0), feather).astype(np.float32) / 255


def zone_rect(zones):
    """Hình chữ nhật (x,y,w,h trên khung 164) bao các elip + lề."""
    k = SIZE / CELL
    x0 = min(c[0] - a[0] for c, a in zones); x1 = max(c[0] + a[0] for c, a in zones)
    y0 = min(c[1] - a[1] for c, a in zones); y1 = max(c[1] + a[1] for c, a in zones)
    X0, Y0 = int(np.floor(x0 * k)) - PAD, int(np.floor(y0 * k)) - PAD
    X1, Y1 = int(np.ceil(x1 * k)) + PAD, int(np.ceil(y1 * k)) + PAD
    return (X0, Y0, X1 - X0, Y1 - Y0)


EYE = zone_rect(EYE_ZONES)
MOUTH = zone_rect(MOUTH_ZONES)


def refine_translate(base, im, rows=((110, 180), (262, 330))):
    """Căn lại cục bộ (chỉ tịnh tiến, dưới 1 px khung 164) bằng vùng tóc mái phía trên và má/mũi phía dưới, tránh vùng mắt/miệng thay đổi."""
    g = lambda a: cv2.cvtColor(a, cv2.COLOR_RGB2GRAY).astype(np.float32) / 255
    mask = np.zeros((CELL, CELL), np.uint8)
    for a, b in rows:
        mask[a:b, 150:380] = 1
    W = np.eye(2, 3, dtype=np.float32)
    try:
        _, W = cv2.findTransformECC(g(base), g(im), W, cv2.MOTION_TRANSLATION,
                                    (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 100, 1e-6), mask, 3)
    except cv2.error:
        return im
    return cv2.warpAffine(im, W, (CELL, CELL), flags=cv2.INTER_LINEAR + cv2.WARP_INVERSE_MAP, borderMode=cv2.BORDER_REPLICATE)


def tone_offset(base, im, zones):
    """Lệch tông da giữa khung và nền, đo ở vành ngoài elip (chỉ lấy điểm da sáng): trả vector RGB cần cộng vào khung."""
    inner = np.zeros((CELL, CELL), np.uint8)
    outer = np.zeros((CELL, CELL), np.uint8)
    for c, a in zones:
        cv2.ellipse(inner, c, (a[0] + 2, a[1] + 2), 0, 0, 360, 1, -1)
        cv2.ellipse(outer, c, (a[0] + 14, a[1] + 14), 0, 0, 360, 1, -1)
    ring = (outer > 0) & (inner == 0)
    lb = base.astype(np.float32).mean(2); li = im.astype(np.float32).mean(2)
    ok = ring & (lb > 120) & (li > 120)
    if ok.sum() < 50:
        return np.zeros(3, np.float32)
    return np.median((base.astype(np.float32) - im.astype(np.float32))[ok], axis=0)


def iris_weight(frame512, centers=None, radius=28):
    """Trọng số 0..1 (khung 164) cho điểm ảnh TRÒNG MẮT (bão hòa cao: lục, tím, cam...), mép mờ; da, tóc, lông mi, tròng trắng = 0."""
    sat = cv2.cvtColor(np.clip(frame512, 0, 255).astype(np.uint8), cv2.COLOR_RGB2HSV)[..., 1].astype(np.float32)
    w = np.clip((sat - 105.0) / 40.0, 0, 1)            # da/má hồng có S < 90, tròng mắt > 130
    disk = np.zeros(sat.shape, np.float32)
    for c in (centers or [c for c, _ in EYE_ZONES]):
        cv2.circle(disk, c, radius, 1.0, -1)                  # chỉ quanh hai tròng mắt (kể cả khi liếc), không lan ra má/tóc
    w = w * cv2.GaussianBlur(disk, (0, 0), 2.0)
    w = cv2.GaussianBlur(w, (0, 0), 1.5)
    return cv2.resize(w, (SIZE, SIZE), interpolation=cv2.INTER_AREA)[..., None]


def compose(base_small, frame512, base512, zones, rect, dim, iris_dim=None, iris_r=28):
    """Mảnh = nền*(1-m) + (khung+bù tông)*m, m = elip mờ mép; cắt theo hình chữ nhật `rect` (khung 164).
    iris_dim: nếu có, riêng TRÒNG MẮT được làm tối `iris_dim` (0 = màu gốc, giữ nguyên độ sáng) thay vì `dim` chung của cả khuôn mặt."""
    off = tone_offset(base512, frame512, zones)
    fr = np.clip(frame512.astype(np.float32) + off, 0, 255)
    raw = cv2.resize(fr, (SIZE, SIZE), interpolation=cv2.INTER_AREA)
    fs = raw * (1.0 - dim)
    if iris_dim is not None:
        w = iris_weight(fr, [c for c, _ in zones], iris_r)
        fs = fs * (1 - w) + raw * (1.0 - iris_dim) * w
    m = cv2.resize(zone_alpha(zones), (SIZE, SIZE), interpolation=cv2.INTER_AREA)[..., None]
    out = base_small * (1 - m) + fs * m
    return crop(out, rect)


def split_sheet(path):
    im = cv2.cvtColor(cv2.imread(path), cv2.COLOR_BGR2RGB)
    return [im[(k // 2) * CELL:(k // 2 + 1) * CELL, (k % 2) * CELL:(k % 2 + 1) * CELL].copy() for k in range(4)]


def _gray(a):
    return cv2.cvtColor(a, cv2.COLOR_RGB2GRAY).astype(np.float32) / 255


def align_to(base, im):
    """Căn affine (tịnh tiến + co giãn nhẹ) dựa vào vùng đầu/tóc phía trên, trả ảnh đã căn (nền trắng ngoài mép)."""
    g0, g1 = _gray(base), _gray(im)
    mask = np.zeros(g0.shape, np.uint8); mask[:330] = 1
    W = np.eye(2, 3, dtype=np.float32)
    try:
        _, W = cv2.findTransformECC(g0, g1, W, cv2.MOTION_AFFINE,
                                    (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 300, 1e-6), mask, 5)
    except cv2.error:
        pass
    return cv2.warpAffine(im, W, (CELL, CELL), flags=cv2.INTER_LINEAR + cv2.WARP_INVERSE_MAP, borderValue=(255, 255, 255))


def alpha_of(im, erode=3):
    """Mặt nạ nhân vật: nền trắng nối với mép ảnh bị loại; co mép `erode` px (khung gốc) để bỏ viền trắng."""
    white = (im.min(2) > 228) & ((im.max(2).astype(int) - im.min(2)) < 24)
    n, lab = cv2.connectedComponents(white.astype(np.uint8), connectivity=4)
    border = set(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))) - {0}
    bg = np.isin(lab, list(border))
    # khoảng trắng kín giữa tóc và vai (nằm dưới mặt, không nối ra mép ảnh) cũng là nền; tròng trắng mắt nằm trong x 170..360, y<300 nên không bị đụng
    st = cv2.connectedComponentsWithStats(white.astype(np.uint8), connectivity=4)
    for i in range(1, st[0]):
        x, y, w, h, area = st[2][i]
        cx = x + w / 2
        if area >= 30 and (y > 300 or cx < 150 or cx > 375):   # dưới mặt, hoặc ngoài hai bên mặt
            bg |= (lab == i) if False else (st[1] == i)
    fg = (~bg).astype(np.uint8)
    fg = cv2.morphologyEx(fg, cv2.MORPH_OPEN, np.ones((3, 3), np.uint8))
    n, lab, st, _ = cv2.connectedComponentsWithStats(fg, connectivity=8)   # bỏ mảnh vụn nhỏ
    if n > 1:
        keep = 1 + int(np.argmax(st[1:, cv2.CC_STAT_AREA]))
        fg = (lab == keep).astype(np.uint8)
    fg = cv2.erode(fg, np.ones((3, 3), np.uint8), iterations=erode)
    return fg


def to_small(im, dim):
    """512 -> 164 (INTER_AREA), làm tối `dim` (0..1: 0.5 = tối 50%) giống bộ ảnh cũ."""
    s = cv2.resize(im, (SIZE, SIZE), interpolation=cv2.INTER_AREA).astype(np.float32)
    return s * (1.0 - dim)


def feather_mask(w, h, f=FEATHER):
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float32)
    d = np.minimum(np.minimum(xs + 0.5, w - xs - 0.5), np.minimum(ys + 0.5, h - ys - 0.5))
    return np.clip(d / f, 0, 1)[..., None]


def crop(a, rect):
    x, y, w, h = rect
    return a[y:y + h, x:x + w]


def blended_patch(frame_small, base_small, rect):
    """Mảnh opaque = trộn(frame, nền) với mặt nạ mờ dần ở mép: rìa mảnh trùng đúng màu nền."""
    x, y, w, h = rect
    m = feather_mask(w, h)
    return crop(frame_small, rect) * m + crop(base_small, rect) * (1 - m)
