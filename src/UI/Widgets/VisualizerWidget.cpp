#include "VisualizerWidget.h"
#include <math.h>
#include "FgPlatform.h"
#include "MusicEx.h"
#include "MxPlayer.h"

#define VIZ_LEN_MAX    32        // chiều dài thanh tối đa (px), tự giảm nếu chạm mép hộp
#define VIZ_SPAN_DEG   60.0f     // mỗi bên trải chừng này độ (trái 240..300, phải 60..120; 0 = 12 giờ, chiều kim đồng hồ)
#define VIZ_MS         120       // chu kỳ cập nhật (ms): mỗi lần đổi LVGL vẽ lại cả nền ảnh => đừng đặt quá nhanh
#define VIZ_STEP       4         // lượng tử hóa chiều dài (px): chỉ vẽ lại khi nhảy qua một bậc

static inline float bandAngleDeg(int i) {
    const int half = VisualizerWidget::BANDS / 2;
    int k = (i < half) ? i : i - half;
    float t = (half > 1) ? (float)k / (half - 1) : 0.5f;
    return (i < half) ? (270.0f - VIZ_SPAN_DEG / 2 + t * VIZ_SPAN_DEG)
                      : ( 90.0f - VIZ_SPAN_DEG / 2 + t * VIZ_SPAN_DEG);
}

void VisualizerWidget::build(lv_obj_t *parent, lv_obj_t *anchor, int dx, int dy, int innerR) {
    r0 = innerR;
    if (!attach(parent, anchor, dx, dy)) return;
    for (int i = 0; i < BANDS; i++) {
        line[i] = lv_line_create(box);
        lv_obj_set_style_line_width(line[i], 3, 0);
        lv_obj_set_style_line_color(line[i],
            lv_color_mix(lv_color_hex(0xB066FF), lv_color_hex(0x00FFCC), (uint8_t)(i * 255 / (BANDS - 1))), 0);
        lv_obj_clear_flag(line[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(line[i], LV_OBJ_FLAG_HIDDEN);
        len[i] = 0;
    }
    shown = false;
    lastMs = 0;
}

void VisualizerWidget::destroy() {
    UiWidget::destroy();
    for (int i = 0; i < BANDS; i++) line[i] = nullptr;
    shown = false;
}

void VisualizerWidget::hideAll() {
    for (int i = 0; i < BANDS; i++) if (line[i]) { lv_obj_add_flag(line[i], LV_OBJ_FLAG_HIDDEN); len[i] = 0; }
    shown = false;
}

void VisualizerWidget::tick(uint32_t now) {
    if (!built() || (uint32_t)(now - lastMs) < VIZ_MS) return;
    lastMs = now;

    bool playing = MxPlayer::getInstance().isPlaying();
    if (!playing && !shown) return;                         // không phát và đã ẩn: không làm gì

    uint8_t lv[BANDS];
    MusicEx::getInstance().levels(lv);                 // đã làm mượt (tăng tức thì, giảm dần)

    lv_coord_t W = lv_obj_get_width(box), H = lv_obj_get_height(box);
    if (W < 10 || H < 10) return;                           // chưa có bố cục
    float cx = (float)ox, cy = (float)oy;

    bool any = false;
    for (int i = 0; i < BANDS; i++) {
        if (!line[i]) continue;
        float rad = bandAngleDeg(i) * (float)M_PI / 180.0f;
        float dx = sinf(rad), dy = -cosf(rad);

        // chiều dài tối đa theo khoảng trống còn lại tới mép hộp (lề 2 px)
        float rmax = 1e9f;
        if (dx > 0.01f)  rmax = fminf(rmax, (W - 2 - cx) / dx);
        if (dx < -0.01f) rmax = fminf(rmax, (cx - 2) / -dx);
        if (dy > 0.01f)  rmax = fminf(rmax, (H - 2 - cy) / dy);
        if (dy < -0.01f) rmax = fminf(rmax, (cy - 2) / -dy);
        float lenMax = fminf((float)VIZ_LEN_MAX, rmax - r0 - 1);

        int L = (lenMax > 2) ? (int)(lenMax * lv[i] / 255.0f) : 0;
        L = (L / VIZ_STEP) * VIZ_STEP;
        if (L < 2) {
            if (len[i] != 0) { lv_obj_add_flag(line[i], LV_OBJ_FLAG_HIDDEN); len[i] = 0; }
            continue;
        }
        any = true;
        if (L == len[i]) continue;                          // không đổi bậc: không đụng LVGL
        len[i] = (int8_t)L;
        pts[i][0].x = (lv_coord_t)(cx + r0 * dx);
        pts[i][0].y = (lv_coord_t)(cy + r0 * dy);
        pts[i][1].x = (lv_coord_t)(cx + (r0 + L) * dx);
        pts[i][1].y = (lv_coord_t)(cy + (r0 + L) * dy);
        lv_line_set_points(line[i], pts[i], 2);
        lv_obj_clear_flag(line[i], LV_OBJ_FLAG_HIDDEN);
    }
    shown = any;
    if (!playing && !any) hideAll();
}