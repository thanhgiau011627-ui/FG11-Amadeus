#pragma once
// ============================================================================
// VisualizerWidget - 16 dải nhạc xếp thành hai cung trái/phải quanh một tâm (dùng MusicEx::levels() như màn Music).
// Chỉ hiện khi đang phát nhạc (kể cả nhạc nền). Tâm = tâm của `anchor` (+dx,dy); thanh bắt đầu ở bán kính innerR.
//   build(parent, anchor)  -> tạo hộp trong suốt phủ parent, 16 đường (ẩn)
//   tick(now)              -> gọi mỗi vòng tick() của màn hình
//   destroy()              -> màn hình bị hủy: quên con trỏ (đối tượng LVGL do parent xóa)
// ============================================================================
#include <lvgl.h>
#include <stdint.h>
#include "UiWidget.h"

class VisualizerWidget : public UiWidget {
public:
    static constexpr int BANDS = 16;     // = MUS_BANDS

    void build(lv_obj_t *parent, lv_obj_t *anchor, int dx = 0, int dy = 0, int innerR = 102);
    void destroy();
    void tick(uint32_t now);

private:
    void hideAll();

    lv_obj_t   *line[BANDS];
    lv_point_t  pts[BANDS][2];
    int8_t      len[BANDS];       // bậc dài hiện tại (0 = ẩn)
    uint32_t    lastMs = 0;
    bool        shown = false;
    int         r0 = 102;
};