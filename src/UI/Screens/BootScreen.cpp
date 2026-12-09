#include "BootScreen.h"
#include "UIManager.h"
#include "secrets.h"

#include "AudioDevice.h"
#include "BootAnim.h"

// Khai báo font tiếng Việt nếu cần dùng cho tiêu đề phòng thí nghiệm
LV_FONT_DECLARE(vietnamese_font);

BootScreen::BootScreen() {
    // Khởi tạo nếu cần
}

BootScreen::~BootScreen() {
    destroy();
}

void BootScreen::destroy() {
    if (boot_timer) {
        lv_timer_del(boot_timer);
        boot_timer = nullptr;
    }
    if (anim_timer) {
        lv_timer_del(anim_timer);
        anim_timer = nullptr;
    }
    anim_img = nullptr;   // object con, bị xóa cùng screen_obj
    BaseScreen::destroy();
}

// Timer giả lập quá trình nạp hệ điều hành Amadeus OS
void BootScreen::boot_timer_cb(lv_timer_t *t) {
    BootScreen *screen = static_cast<BootScreen *>(t->user_data);
    if (!screen) return;

    static int progress = 0;
    progress += 5; // Tăng đều đặn mỗi nhịp timer để tạo cảm giác load mượt mà

    if (screen->bar) {
        lv_bar_set_value(screen->bar, progress, LV_ANIM_ON);
    }

    // Cập nhật thông điệp trạng thái theo tiến trình cho ngầu
    if (progress == 30) {
        lv_label_set_text(screen->status_lbl, "Calibrating Divergence Meter...");
    } else if (progress == 70) {
        lv_label_set_text(screen->status_lbl, "Establishing neural link...");
    }

    if (progress >= 100) {
        lv_timer_del(screen->boot_timer);
        screen->boot_timer = nullptr;

        AudioDevice::getInstance().playBeep(3000, 100); // Beep khi boot xong 
        
        // Thanh tiến trình đầy -> chiếu animation logo, xong mới sang màn Amadeus Core
        screen->startAnim();
    }
}

void BootScreen::startAnim() {
    // Nền đen như nền GIF, ẩn các thành phần boot
    lv_obj_set_style_bg_color(screen_obj, lv_color_hex(0x000000), 0);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(status_lbl, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(title_lbl, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(sub_lbl, LV_OBJ_FLAG_HIDDEN);

    anim_img = lv_img_create(screen_obj);
    lv_obj_add_flag(anim_img, LV_OBJ_FLAG_HIDDEN);
    anim_idx = 0;
    anim_timer = lv_timer_create(anim_timer_cb, BOOT_ANIM_PERIOD_MS, this);
}

void BootScreen::anim_timer_cb(lv_timer_t *t) {
    BootScreen *screen = static_cast<BootScreen *>(t->user_data);
    if (!screen) return;

    if (screen->anim_idx >= BOOT_ANIM_COUNT) {
        // Hết animation: hủy timer rồi chuyển màn (destroy() sẽ xóa lv_img)
        lv_timer_del(screen->anim_timer);
        screen->anim_timer = nullptr;
        UIManager::getInstance().switchScreen(AppScreenType::STEINS_GATE);
        return;
    }

    const BootAnimFrame &f = boot_anim_frames[screen->anim_idx++];
    if (!f.img) {
        lv_obj_add_flag(screen->anim_img, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_img_set_src(screen->anim_img, f.img);
    lv_obj_set_pos(screen->anim_img, (320 - BOOT_ANIM_W) / 2 + f.x, (240 - BOOT_ANIM_H) / 2 + f.y);
    lv_obj_clear_flag(screen->anim_img, LV_OBJ_FLAG_HIDDEN);
}

void BootScreen::build(lv_obj_t *parent) {
    // 1. Tạo màn hình nền tối tuyệt đối (Mã màu đặc trưng phòng thí nghiệm)
    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_bg_color(screen_obj, lv_color_hex(0x030308), 0);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_CLICKABLE);

    // 2. Tiêu đề chính: FG#11 AMADEUS OS
    title_lbl = lv_label_create(screen_obj);
    lv_label_set_text(title_lbl, SUPER_SECRET_KEY);
    lv_obj_set_style_text_color(title_lbl, lv_color_hex(0x00FFCC), 0);
    // Nếu chưa có font chữ riêng ở đây, LVGL sẽ dùng font mặc định, hoặc gắn font tiếng Việt vào
    lv_obj_align(title_lbl, LV_ALIGN_TOP_MID, 0, 40);

    // 3. Subtitle phong cách Sci-Fi
    sub_lbl = lv_label_create(screen_obj);
    lv_label_set_text(sub_lbl, LAB_SECRET_TOKEN);
    lv_obj_set_style_text_color(sub_lbl, lv_color_hex(0x8888AA), 0);
    lv_obj_set_style_text_font(sub_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(sub_lbl, LV_ALIGN_TOP_MID, 0, 68);

    // 4. Thanh Loading Bar tối giản (Thay thế toàn bộ ảnh nặng 500k)
    bar = lv_bar_create(screen_obj);
    lv_obj_set_size(bar, 220, 8);
    lv_obj_align(bar, LV_ALIGN_CENTER, 0, 20);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);

    // Style cho Loading Bar (Màu viền và màu chạy neon)
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x0B0B16), LV_PART_MAIN);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x00FFCC), LV_PART_MAIN);
    lv_obj_set_style_border_width(bar, 1, LV_PART_MAIN);
    
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x00FFFF), LV_PART_INDICATOR);

    // 5. Dòng trạng thái hệ thống bên dưới
    status_lbl = lv_label_create(screen_obj);
    lv_label_set_text(status_lbl, "Initializing quantum fields...");
    lv_obj_set_style_text_color(status_lbl, lv_color_hex(0x00FFFF), 0);
    lv_obj_set_style_text_font(status_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(status_lbl, LV_ALIGN_BOTTOM_MID, 0, -40);

    // Kích hoạt timer chạy boot
    boot_timer = lv_timer_create(boot_timer_cb, 100, this);
}