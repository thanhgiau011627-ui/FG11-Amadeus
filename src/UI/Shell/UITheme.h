#pragma once
// ============================================================================
// UITheme.h - Mặc định CHUNG cho mọi đối tượng LVGL của các màn hình: trong suốt + màu chung.
// Dùng theme mở rộng của LVGL 8: đăng ký một hàm apply chạy NGAY khi đối tượng được tạo, thêm style mặc định.
// Thứ tự ưu tiên (thấp -> cao): theme mặc định LVGL < style của UITheme < lv_obj_set_style_*() đặt riêng trên đối tượng.
// => đối tượng nào đã gọi lv_obj_set_style_bg_opa/bg_color/border_color/text_color riêng thì GIỮ giá trị riêng.
//
// Áp dụng cho:  lv_btn                                  -> bg_opa 60% (UI_DEFAULT_BTN_OPA), giữ màu nút theo theme LVGL
//               lv_obj thuần (container)                -> TRONG SUỐT (UI_DEFAULT_CONT_OPA), màu nền/viền chung
//                                                         NGOẠI LỆ: container có ẢNH NỀN (bg_img_src) -> nền ĐỤC màu UI_DEFAULT_SCREEN_COLOR (kiểm tra sau khi dựng xong màn)
//               lv_textarea / lv_keyboard               -> bg_opa 20% (UI_DEFAULT_OBJ_OPA), màu nền/viền chung
//               lv_label                                -> màu chữ chung
//               màn hình gốc (lv_obj không có cha)      -> nền ĐỤC (COVER) màu tối UI_DEFAULT_SCREEN_COLOR. UIManager tô nền theo buổi
//                                                         bằng style riêng (thắng theme); màn nào có theme=0 ở UI_SCREEN_POLICY thì dùng nền này.
//               MỌI loại còn lại (bar/slider/switch/arc/dropdown/roller/checkbox/list/table/chart...) -> bg_opa 20% phần MAIN,
//                                                         giữ màu theo theme LVGL (tắt bằng UI_DEFAULT_OTHER_OPA_ON 0).
//                                                         Lưu ý: phần INDICATOR/KNOB/ITEMS (vd thanh chạy của bar, nút gạt của slider) vẫn theo theme LVGL.
//
// Dùng: gọi UITheme::init() MỘT lần, SAU khi LVGL + màn hình đã khởi tạo và TRƯỚC khi tạo bất kỳ đối tượng nào
//       (đang gọi ở nhánh dựng giao diện đầu tiên của UIManager::tick()).
// ============================================================================
#include <lvgl.h>

// ---- Chỉnh ở đây ----
#define UI_DEFAULT_SCREEN_COLOR  0x05070D       // nền mặc định của màn hình gốc (opa COVER)
#define UI_DEFAULT_BTN_OPA       LV_OPA_50      // độ đục nền mặc định của nút bấm
#define UI_DEFAULT_CONT_OPA      LV_OPA_TRANSP  // độ đục nền mặc định của container (lv_obj_create thuần)
#define UI_DEFAULT_OBJ_OPA       LV_OPA_20      // độ đục nền mặc định của textarea, bàn phím
#define UI_DEFAULT_BAR_BG_OPA    LV_OPA_30      // rãnh nền của bar / slider
#define UI_DEFAULT_BAR_IND_OPA   LV_OPA_COVER      // thanh màu chạy bên trong bar / slider
#define UI_DEFAULT_DD_OPA        LV_OPA_40      // ô dropdown
#define UI_DEFAULT_SWITCH_OPA    LV_OPA_60      // nút gạt switch
#define UI_DEFAULT_OTHER_OPA_ON  1              // 1 = các loại đối tượng chưa liệt kê cũng bg_opa = UI_DEFAULT_OBJ_OPA
#define UI_DEFAULT_BG_COLOR      0x04070E       // màu nền mặc định của container/textarea/bàn phím nếu không đặt màu riêng
#define UI_DEFAULT_BORDER_COLOR  0xFF8C1A       // màu viền chung
#define UI_DEFAULT_TEXT_COLOR    0x9BE7FF       // màu chữ chung của lv_label
#define UI_DEFAULT_BORDER_WIDTH  0              // độ dày viền mặc định của container; -1 = giữ theo theme LVGL

namespace UITheme {

inline lv_style_t &objStyle() { static lv_style_t s; return s; }
inline lv_style_t &screenStyle() { static lv_style_t s; return s; }
inline lv_style_t &contStyle() { static lv_style_t s; return s; }
inline lv_style_t &btnStyle() { static lv_style_t s; return s; }
inline lv_style_t &labelStyle() { static lv_style_t s; return s; }
inline lv_style_t &otherStyle() { static lv_style_t s; return s; }
inline lv_style_t &barStyle()    { static lv_style_t s; return s; }
inline lv_style_t &barIndStyle() { static lv_style_t s; return s; }
inline lv_style_t &ddStyle()     { static lv_style_t s; return s; }
inline lv_style_t &swStyle()     { static lv_style_t s; return s; }

// Container có ẢNH NỀN (bg_img_src) => nền ĐỤC (COVER) màu UI_DEFAULT_SCREEN_COLOR, trừ khi đã tự set bg_opa riêng.
// Lúc apply_cb chạy (ngay khi tạo) ảnh nền chưa được gán, nên đăng ký đối tượng vào bảng tĩnh rồi kiểm tra ở lần lv_timer_handler kế tiếp
// (bảng tĩnh + MỘT lv_async_call cho cả lượt => không cấp phát heap theo từng đối tượng).
#define UI_THEME_PEND_MAX 24
inline lv_obj_t **pendObjs() { static lv_obj_t *p[UI_THEME_PEND_MAX]; return p; }
inline int &pendCount() { static int n = 0; return n; }

inline void pendFlush(void *) {
    int n = pendCount();
    pendCount() = 0;
    for (int i = 0; i < n; i++) {
        lv_obj_t *o = pendObjs()[i];
        if (!lv_obj_is_valid(o)) continue;                         // đã bị xoá (đổi màn trước khi kịp kiểm tra)
        if (lv_obj_get_style_bg_img_src(o, LV_PART_MAIN) == nullptr) continue;
        lv_style_value_t v;
        if (lv_obj_get_local_style_prop(o, LV_STYLE_BG_OPA, &v, LV_PART_MAIN) == LV_RES_OK) continue;   // đã set bg_opa riêng: giữ
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(o, lv_color_hex(UI_DEFAULT_SCREEN_COLOR), 0);
    }
}

inline void pendAdd(lv_obj_t *obj) {
    int &n = pendCount();
    if (n >= UI_THEME_PEND_MAX) return;
    if (n == 0) lv_async_call(pendFlush, nullptr);
    pendObjs()[n++] = obj;
}

inline void applyCb(lv_theme_t *, lv_obj_t *obj) {
    if (lv_obj_get_parent(obj) == nullptr) {                       // Màn hình gốc
        if (lv_obj_check_type(obj, &lv_obj_class)) lv_obj_add_style(obj, &screenStyle(), 0);
        return;
    }

    if (lv_obj_check_type(obj, &lv_obj_class)) {
        lv_obj_add_style(obj, &contStyle(), 0);
        pendAdd(obj);
    } 
    // 1. Nhóm Textarea & Keyboard dùng objStyle
    else if (false
#if LV_USE_TEXTAREA
        || lv_obj_check_type(obj, &lv_textarea_class)
#endif
#if LV_USE_KEYBOARD
        || lv_obj_check_type(obj, &lv_keyboard_class)
#endif
    ) {
        lv_obj_add_style(obj, &objStyle(), 0);
    }
    // 2. Nhóm Slider
#if LV_USE_SLIDER
    else if (lv_obj_check_type(obj, &lv_slider_class)) {
        lv_obj_add_style(obj, &barStyle(), LV_PART_MAIN);
        lv_obj_add_style(obj, &barIndStyle(), LV_PART_INDICATOR);
        lv_obj_add_style(obj, &barIndStyle(), LV_PART_KNOB);
    }
#endif
    // 3. Nhóm Bar
#if LV_USE_BAR
    else if (lv_obj_check_type(obj, &lv_bar_class)) {
        lv_obj_add_style(obj, &barStyle(), LV_PART_MAIN);
        lv_obj_add_style(obj, &barIndStyle(), LV_PART_INDICATOR);
    }
#endif
    // 4. Nhóm Dropdown
#if LV_USE_DROPDOWN
    else if (lv_obj_check_type(obj, &lv_dropdown_class)) {
        lv_obj_add_style(obj, &ddStyle(), LV_PART_MAIN);
    }
#endif
    // 5. Nhóm Switch
#if LV_USE_SWITCH
    else if (lv_obj_check_type(obj, &lv_switch_class)) {
        lv_obj_add_style(obj, &swStyle(), LV_PART_MAIN);
    }
#endif
    // 6. Nhóm Button & Label
    else if (lv_obj_check_type(obj, &lv_btn_class)) {
        lv_obj_add_style(obj, &btnStyle(), 0);
    } else if (lv_obj_check_type(obj, &lv_label_class)) {
        lv_obj_add_style(obj, &labelStyle(), 0);
    }
    // 7. Nhóm đối tượng khác (Line / Arc)
#if UI_DEFAULT_OTHER_OPA_ON
    else if (!lv_obj_check_type(obj, &lv_line_class)
#if LV_USE_ARC
            && !lv_obj_check_type(obj, &lv_arc_class)
#endif
    ) {
        lv_obj_add_style(obj, &otherStyle(), 0);
    }
#endif
}

inline void init() {
    static bool done = false;
    if (done) return;
    done = true;

    lv_style_init(&objStyle());
    lv_style_set_bg_opa(&objStyle(), UI_DEFAULT_OBJ_OPA);
    lv_style_set_bg_color(&objStyle(), lv_color_hex(UI_DEFAULT_BG_COLOR));
    lv_style_set_border_color(&objStyle(), lv_color_hex(UI_DEFAULT_BORDER_COLOR));
#if UI_DEFAULT_BORDER_WIDTH >= 0
    lv_style_set_border_width(&objStyle(), UI_DEFAULT_BORDER_WIDTH);
#endif

    lv_style_init(&screenStyle());
    lv_style_set_bg_opa(&screenStyle(), LV_OPA_COVER);
    lv_style_set_bg_color(&screenStyle(), lv_color_hex(UI_DEFAULT_SCREEN_COLOR));

    lv_style_init(&contStyle());
    lv_style_set_bg_opa(&contStyle(), UI_DEFAULT_CONT_OPA);
    lv_style_set_bg_color(&contStyle(), lv_color_hex(UI_DEFAULT_BG_COLOR));
    lv_style_set_border_color(&contStyle(), lv_color_hex(UI_DEFAULT_BORDER_COLOR));
#if UI_DEFAULT_BORDER_WIDTH >= 0
    lv_style_set_border_width(&contStyle(), UI_DEFAULT_BORDER_WIDTH);
#endif

    lv_style_init(&btnStyle());
    lv_style_set_bg_opa(&btnStyle(), UI_DEFAULT_BTN_OPA);

    lv_style_init(&otherStyle());
    lv_style_set_bg_opa(&otherStyle(), UI_DEFAULT_OBJ_OPA);

    lv_style_init(&labelStyle());
    lv_style_set_text_color(&labelStyle(), lv_color_hex(UI_DEFAULT_TEXT_COLOR));

    lv_style_init(&barStyle());
    lv_style_set_bg_opa(&barStyle(), UI_DEFAULT_BAR_BG_OPA);

    lv_style_init(&barIndStyle());
    lv_style_set_bg_opa(&barIndStyle(), UI_DEFAULT_BAR_IND_OPA);

    lv_style_init(&ddStyle());
    lv_style_set_bg_opa(&ddStyle(), UI_DEFAULT_DD_OPA);

    lv_style_init(&swStyle());
    lv_style_set_bg_opa(&swStyle(), UI_DEFAULT_SWITCH_OPA);

    // Theme mới sao chép từ theme hiện tại, đặt theme hiện tại làm cha (chạy trước), rồi thêm hàm apply của mình (chạy sau => thắng)
    static lv_theme_t th;
    lv_theme_t *cur = lv_disp_get_theme(NULL);
    if (cur) {
        th = *cur;
        lv_theme_set_parent(&th, cur);
    }
    lv_theme_set_apply_cb(&th, applyCb);
    lv_disp_set_theme(NULL, &th);
}

}  // namespace UITheme