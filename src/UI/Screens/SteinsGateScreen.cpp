#include "SteinsGateScreen.h"
#include "UIManager.h"
#include "SummonScreen.h"
#include "data/SteinsGate/WorldLineLore.h"

LV_FONT_DECLARE(vietnamese_font);

SteinsGateScreen::SteinsGateScreen() {
    // Mở dịch vụ nền ở đây nếu màn hình cần.
}

SteinsGateScreen::~SteinsGateScreen() {
    destroy();
}

void SteinsGateScreen::stopAutoTimer() {
    if (auto_timer) {
        lv_timer_del(auto_timer);
        auto_timer = nullptr;
    }
}

void SteinsGateScreen::destroy() {
    // 1. Xóa timer TRƯỚC khi xóa UI, tránh callback chạy vào vùng nhớ đã giải phóng
    stopAutoTimer();

    // 2. Bỏ các con trỏ widget (widget con bị xóa cùng root)
    content_box = nullptr;
    index_lbl   = nullptr;
    div_lbl     = nullptr;
    title_lbl   = nullptr;
    desc_lbl    = nullptr;
    prev_btn    = nullptr;
    next_btn    = nullptr;
    sos_btn     = nullptr;

    // 3. Luôn gọi cuối cùng
    BaseScreen::destroy();
}

// Hết World Line: vào AMADEUS ngay (không chờ YouTube; kho ID YouTube nạp nền ở task YtBoot)
static void gotoAfterWorldLines() {
    UIManager::getInstance().switchScreen(AppScreenType::AMADEUS);
}

// Timer 2s: tự chuyển World Line 0 -> 10, ở cuối (10) tự chuyển AMADEUS
void SteinsGateScreen::auto_timer_cb(lv_timer_t *t) {
    SteinsGateScreen *s = static_cast<SteinsGateScreen *>(t->user_data);
    if (!s || !s->screen_obj) return;

    WorldLineLore &lore = WorldLineLore::getInstance();
    if (lore.isLast()) {
        s->stopAutoTimer();
        gotoAfterWorldLines();
        return; // Sau switchScreen() màn hình đã bị xóa: KHÔNG đụng vào `s` nữa.
    }

    lore.nextWorldLine();
    s->updateUI();
}

// Nút '<' ở cạnh trái: hủy timer và lùi về World Line trước (0 <- 10)
void SteinsGateScreen::prev_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    SteinsGateScreen *s = static_cast<SteinsGateScreen *>(lv_event_get_user_data(e));
    if (!s) return;

    s->stopAutoTimer();

    WorldLineLore &lore = WorldLineLore::getInstance();
    if (!lore.isFirst()) {
        lore.prevWorldLine();
        s->updateUI();
    }
}

// Nút '>' ở cạnh phải: hủy timer, tiến World Line (0 -> 10), ở cuối (10) thì chuyển AMADEUS
void SteinsGateScreen::next_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    SteinsGateScreen *s = static_cast<SteinsGateScreen *>(lv_event_get_user_data(e));
    if (!s) return;

    s->stopAutoTimer();

    WorldLineLore &lore = WorldLineLore::getInstance();
    if (lore.isLast()) {
        gotoAfterWorldLines();
        return; // Sau switchScreen() màn hình này đã bị xóa: KHÔNG đụng vào `s` nữa.
    }

    lore.nextWorldLine();
    s->updateUI();
}

// Nút 'SOS': chuyển màn hình lập tức bất kể đang ở World Line nào
void SteinsGateScreen::sos_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    UIManager::getInstance().switchScreen(AppScreenType::HOME);
    return; // Sau switchScreen() màn hình này đã bị xóa: KHÔNG đụng vào `this` nữa.
}

void SteinsGateScreen::updateUI() {
    if (!screen_obj) return;

    WorldLineLore &lore = WorldLineLore::getInstance();
    uint8_t idx = lore.getCurrentIndex();
    const WorldLineNode &node = lore.getCurrentNode();

    if (index_lbl) {
        char idx_buf[24];
        snprintf(idx_buf, sizeof(idx_buf), "WORLD LINE %u / %u",
                 idx, WorldLineLore::WORLD_LINE_COUNT - 1);
        lv_label_set_text(index_lbl, idx_buf);
    }

    if (div_lbl)   lv_label_set_text(div_lbl, node.div);
    if (title_lbl) lv_label_set_text(title_lbl, node.title);
    if (desc_lbl)  lv_label_set_text(desc_lbl, node.desc);

    // Làm mờ chữ '<' khi đang ở index 0
    if (prev_btn) {
        if (lv_obj_t *pl = lv_obj_get_child(prev_btn, 0)) {
            lv_color_t col = lore.isFirst() ? lv_color_hex(0x2A3540) : lv_color_hex(0x00FFCC);
            lv_obj_set_style_text_color(pl, col, 0);
        }
    }

    // Đổi màu chữ '>' ở World Line cuối (10) để báo hiệu bấm tiếp sẽ chuyển màn hình
    if (next_btn) {
        if (lv_obj_t *nl = lv_obj_get_child(next_btn, 0)) {
            lv_color_t col = lore.isLast() ? lv_color_hex(0xFFAA00) : lv_color_hex(0x00FFCC);
            lv_obj_set_style_text_color(nl, col, 0);
        }
    }
}

void SteinsGateScreen::build(lv_obj_t *parent) {
    // Root 320x240; UIManager tự đặt pad_top nếu showStatusBar() = true
    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // --- Khung cột ở giữa (256px để chừa chỗ 2 nút '<' '>' hai bên) ---
    lv_obj_t *main_col = lv_obj_create(screen_obj);
    lv_obj_set_size(main_col, 272, lv_pct(100));
    lv_obj_align(main_col, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_border_width(main_col, 0, 0);
    lv_obj_set_style_pad_all(main_col, 0, 0);
    lv_obj_set_style_pad_top(main_col, 4, 0);
    lv_obj_set_style_pad_bottom(main_col, 6, 0);
    lv_obj_set_style_pad_row(main_col, 6, 0);
    lv_obj_set_flex_flow(main_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(main_col, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(main_col, LV_OBJ_FLAG_SCROLLABLE);

    // --- Khung chứa 3 nội dung: tự giãn chiếm hết phần trống phía trên nút SOS ---
    content_box = lv_obj_create(main_col);
    lv_obj_set_width(content_box, lv_pct(100));
    lv_obj_set_flex_grow(content_box, 1);
    lv_obj_set_style_border_width(content_box, 0, 0);
    lv_obj_set_style_pad_all(content_box, 2, 0);
    lv_obj_set_style_pad_row(content_box, 6, 0);
    lv_obj_set_flex_flow(content_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(content_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollbar_mode(content_box, LV_SCROLLBAR_MODE_AUTO);

    // Chỉ số hiện tại (0 -> 10)
    index_lbl = lv_label_create(content_box);
    lv_obj_set_style_text_color(index_lbl, lv_color_hex(0x668899), 0);

    // 1. Divergence
    div_lbl = lv_label_create(content_box);
    lv_obj_set_style_text_color(div_lbl, lv_color_hex(0xFFAA00), 0);
    lv_obj_set_style_text_align(div_lbl, LV_TEXT_ALIGN_CENTER, 0);

    // 2. Title
    title_lbl = lv_label_create(content_box);
    lv_obj_set_width(title_lbl, lv_pct(100));
    lv_label_set_long_mode(title_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(title_lbl, lv_color_hex(0x00FFCC), 0);
    lv_obj_set_style_text_align(title_lbl, LV_TEXT_ALIGN_CENTER, 0);
    // lv_obj_set_style_text_font(title_lbl, &vietnamese_font, 0);

    // 3. Description
    desc_lbl = lv_label_create(content_box);
    lv_obj_set_width(desc_lbl, lv_pct(100));
    lv_label_set_long_mode(desc_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(desc_lbl, lv_color_hex(0xD8E0E8), 0);
    lv_obj_set_style_text_align(desc_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(desc_lbl, &vietnamese_font, 0);

    // --- Nút 'SOS' đặt trong main_col ở dưới cùng ---
    sos_btn = lv_btn_create(main_col);
    lv_obj_set_size(sos_btn, 50, 20);
    lv_obj_set_style_pad_all(sos_btn, 0, 0);
    lv_obj_set_style_bg_color(sos_btn, lv_color_hex(0x2A0810), 0);
    lv_obj_set_style_border_color(sos_btn, lv_color_hex(0xFF3355), 0);
    lv_obj_set_style_border_width(sos_btn, 1, 0);
    lv_obj_add_event_cb(sos_btn, sos_btn_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *sl = lv_label_create(sos_btn);
    lv_label_set_text(sl, "SOS");
    lv_obj_set_style_text_color(sl, lv_color_hex(0xFF5577), 0);
    lv_obj_center(sl);

    // --- Nút '<' ở cạnh trái ---
    prev_btn = lv_btn_create(screen_obj);
    lv_obj_set_size(prev_btn, 24, 40);
    lv_obj_align(prev_btn, LV_ALIGN_LEFT_MID, 4, -12);
    lv_obj_set_style_pad_all(prev_btn, 0, 0);
    lv_obj_set_style_bg_opa(prev_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(prev_btn, 0, 0);
    lv_obj_set_style_shadow_width(prev_btn, 0, 0);
    lv_obj_add_event_cb(prev_btn, prev_btn_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *pl = lv_label_create(prev_btn);
    lv_label_set_text(pl, "<");
    lv_obj_set_style_text_color(pl, lv_color_hex(0x00FFCC), 0);
    lv_obj_center(pl);

    // --- Nút '>' ở cạnh phải ---
    next_btn = lv_btn_create(screen_obj);
    lv_obj_set_size(next_btn, 24, 40);
    lv_obj_align(next_btn, LV_ALIGN_RIGHT_MID, -4, -12);
    lv_obj_set_style_pad_all(next_btn, 0, 0);
    lv_obj_set_style_bg_opa(next_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(next_btn, 0, 0);
    lv_obj_set_style_shadow_width(next_btn, 0, 0);
    lv_obj_add_event_cb(next_btn, next_btn_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *nl = lv_label_create(next_btn);
    lv_label_set_text(nl, ">");
    lv_obj_set_style_text_color(nl, lv_color_hex(0x00FFCC), 0);
    lv_obj_center(nl);

    updateUI();

    // Tạo timer tự chuyển mỗi 2 giây (2000 ms)
    auto_timer = lv_timer_create(auto_timer_cb, 2000, this);
}

void SteinsGateScreen::tick() {
    if (!screen_obj) return;
}