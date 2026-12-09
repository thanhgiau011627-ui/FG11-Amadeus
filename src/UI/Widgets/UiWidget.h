#pragma once
// ============================================================================
// UiWidget - lớp nền chung cho các widget dùng lại được ở nhiều màn hình (RadarWidget, VisualizerWidget, ...).
//
// Quy ước chung:
//   - Widget là biến THÀNH VIÊN của màn hình (heap theo màn, không chiếm .bss khi không ở màn đó).
//   - build(parent, anchor, ...): tạo một hộp trong suốt phủ kín parent, đặt ở (0,0), không bắt chạm. Mọi phần tử của
//     widget là con của hộp này. GỐC tọa độ = tâm của `anchor` + (dx,dy); anchor = nullptr -> tâm parent.
//     Tọa độ widget dùng là tọa độ trong hộp (= tọa độ parent vì hộp ở (0,0)).
//   - tick(now): gọi trong tick() của màn hình.   destroy(): gọi trong destroy() của màn hình.
//   - Thứ tự dựng quyết định lớp: widget dựng trước nằm dưới. Cần đưa đối tượng khác lên trên thì lv_obj_move_foreground().
//   - Hộp không bắt chạm; chỉ phần tử nào widget cố ý cho bấm (vd số hex của radar) mới nhận chạm.
// Không dùng hàm ảo (không tốn vtable); lớp con tự khai báo build/tick/destroy riêng.
// ============================================================================
#include <lvgl.h>
#include <stdint.h>

class UiWidget {
public:
    bool       built() const     { return box != nullptr; }
    lv_obj_t  *container() const { return box; }
    int        originX() const   { return ox; }
    int        originY() const   { return oy; }

    // Màn hình bị hủy: đối tượng LVGL do parent xóa, widget chỉ quên con trỏ
    void destroy() { box = nullptr; }

protected:
    lv_obj_t *box = nullptr;
    int       ox = 0, oy = 0;      // gốc trong hệ tọa độ của hộp

    // Tạo hộp + tính gốc. Trả false nếu parent null.
    bool attach(lv_obj_t *parent, lv_obj_t *anchor, int dx, int dy) {
        if (!parent) return false;
        box = lv_obj_create(parent);
        lv_obj_remove_style_all(box);
        lv_obj_set_size(box, lv_pct(100), lv_pct(100));
        lv_obj_set_pos(box, 0, 0);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_update_layout(box);
        lv_area_t b;
        lv_obj_get_coords(box, &b);
        if (anchor) {
            lv_obj_update_layout(anchor);
            lv_area_t a;
            lv_obj_get_coords(anchor, &a);
            ox = a.x1 + lv_area_get_width(&a) / 2 - b.x1 + dx;
            oy = a.y1 + lv_area_get_height(&a) / 2 - b.y1 + dy;
        } else {
            ox = lv_area_get_width(&b) / 2 + dx;
            oy = lv_area_get_height(&b) / 2 + dy;
        }
        return true;
    }
};