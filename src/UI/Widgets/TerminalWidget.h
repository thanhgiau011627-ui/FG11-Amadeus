#pragma once
// ============================================================================
// TerminalWidget - "terminal" chạy chữ (gõ dần, nháy con trỏ, lặp lại) dùng chung cho HOME và AMADEUS.
//
// Bọc ConnectTerminal (logic chữ, AmadeusText.h) + một nhãn LVGL + bộ đệm chữ dùng chung terminalView().
// Khác các widget khác: không có hộp phủ kín, container() chính là nhãn (đặt theo cfg.x/y/w/h trong parent).
//
// Dùng:
//   TerminalWidget term;                       // thành viên của màn hình
//   TerminalCfg c; c.x=6; c.y=213; c.w=308; c.h=26; c.style = termStyleOneLine(56);
//   term.build(screen_obj, c);                 // trong build()
//   term.setSource(text);                      // chuỗi nguồn (phải sống suốt thời gian chạy; có mã màu nếu style.colors)
//   term.tick(millis());                       // trong tick(); đang setActive(false) thì tự reset, lần sau gõ lại từ đầu
//   term.destroy();                            // trong destroy()
// Chỉ một terminal được chạy cùng lúc (chung bộ đệm terminalView()).
// ============================================================================
#include <lvgl.h>
#include <stdint.h>
#include "UiWidget.h"
#include "AmadeusText.h"

struct TerminalCfg {
    int      x = 0, y = 0, w = 100, h = 20;
    const lv_font_t *font = nullptr;               // nullptr = font mặc định của theme
    uint32_t color     = 0x00E5CC;
    int      pad       = 0;
    int      lineSpace = 1;
    uint32_t bgColor   = 0x000000;
    uint8_t  bgOpa     = LV_OPA_TRANSP;
    lv_label_long_mode_t longMode = LV_LABEL_LONG_CLIP;
    TermStyle style;                               // kiểu chạy chữ (số dòng, cột, tốc độ, mã màu)
};

class TerminalWidget : public UiWidget {
public:
    // Tạo nhãn trong parent. Trả false nếu parent null hoặc đã build.
    bool build(lv_obj_t *parent, const TerminalCfg &cfg) {
        if (!parent || box) return false;
        lv_obj_t *l = lv_label_create(parent);
        lv_obj_set_pos(l, cfg.x, cfg.y);
        lv_obj_set_size(l, cfg.w, cfg.h);
        lv_label_set_recolor(l, true);
        lv_label_set_long_mode(l, cfg.longMode);
        lv_obj_set_style_border_width(l, 0, 0);
        lv_obj_set_style_pad_all(l, cfg.pad, 0);
        lv_obj_set_style_text_line_space(l, cfg.lineSpace, 0);
        if (cfg.font) lv_obj_set_style_text_font(l, cfg.font, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(cfg.color), 0);
        lv_obj_set_style_bg_color(l, lv_color_hex(cfg.bgColor), 0);
        lv_obj_set_style_bg_opa(l, cfg.bgOpa, 0);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text_static(l, "");
        box = l;
        term.setStyle(cfg.style);
        active = true;
        return true;
    }

    void setSource(const char *s) { src = s; }
    void setActive(bool a)        { active = a; }
    bool active_() const          { return active; }

    void setVisible(bool v) {
        if (!box) return;
        if (v) lv_obj_clear_flag(box, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(box, LV_OBJ_FLAG_HIDDEN);
    }
    void toForeground() { if (box) lv_obj_move_foreground(box); }

    void tick(uint32_t now) {
        if (!box) return;
        if (!src) src = "";
        if (term.update(active, src, now, terminalView(), TERM_VIEW_SIZE))
            lv_label_set_text_static(box, terminalView());
    }

    // Màn hình bị hủy: nhãn do parent xóa, widget chỉ quên con trỏ + reset logic chữ
    void destroy() {
        term.update(false, "", 0, nullptr, 0);
        box = nullptr;
        src = nullptr;
    }

private:
    ConnectTerminal term;
    const char *src = nullptr;
    bool active = false;
};
