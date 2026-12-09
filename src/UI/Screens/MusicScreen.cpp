#include "MusicScreen.h"
#include "MusicEx.h"
#include "UIManager.h"

#define VIZ_H     50

extern bool g_uiKeepMusic;

MusicScreen::MusicScreen() {}

MusicScreen::~MusicScreen() { destroy(); }

void MusicScreen::destroy() {
    if (timer) { lv_timer_del(timer); timer = nullptr; }
    if (screen_obj && !g_uiKeepMusic) MusicEx::getInstance().release();     // lần destroy đầu: dừng nhạc, nhả heap
    back_btn = count_lbl = name_lbl = progress = state_lbl = roller = play_lbl = mode_lbl = nullptr;
    for (int i = 0; i < MUS_BANDS; i++) bars[i] = nullptr;
    BaseScreen::destroy();
}

// ---------------------------------------------------------------------------------------------
// Callback: chỉ chuyển lệnh sang MusicEx rồi vẽ lại
// ---------------------------------------------------------------------------------------------
void MusicScreen::play_cb(lv_event_t *e) {
    MusicScreen *s = (MusicScreen *)lv_event_get_user_data(e);
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    MusicEx &mm = MusicEx::getInstance();
    mm.togglePlay();
    if (s->roller) lv_roller_set_selected(s->roller, mm.current(), LV_ANIM_ON);
    s->refreshInfo();
}
void MusicScreen::prev_cb(lv_event_t *e) {
    MusicScreen *s = (MusicScreen *)lv_event_get_user_data(e);
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    MusicEx &mm = MusicEx::getInstance();
    mm.prev();
    if (s->roller) lv_roller_set_selected(s->roller, mm.current(), LV_ANIM_ON);
    s->refreshInfo();
}
void MusicScreen::next_cb(lv_event_t *e) {
    MusicScreen *s = (MusicScreen *)lv_event_get_user_data(e);
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    MusicEx &mm = MusicEx::getInstance();
    mm.next(false);
    if (s->roller) lv_roller_set_selected(s->roller, mm.current(), LV_ANIM_ON);
    s->refreshInfo();
}
void MusicScreen::mode_cb(lv_event_t *e) {
    MusicScreen *s = (MusicScreen *)lv_event_get_user_data(e);
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    MusicEx::getInstance().cycleRepeat();
    s->refreshInfo();
}
void MusicScreen::roller_cb(lv_event_t *e) {
    MusicScreen *s = (MusicScreen *)lv_event_get_user_data(e);
    if (!s || !s->roller || lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
    MusicEx &mm = MusicEx::getInstance();
    int sel = lv_roller_get_selected(s->roller);
    if (sel == mm.current() && mm.state() == MusicEx::ST_PLAYING) return;   // vẫn bài đang phát
    mm.play(sel);                                                                 // chọn bài khác = phát luôn
    s->refreshInfo();
}
void MusicScreen::back_cb(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) UIManager::getInstance().goBack();
}

// ---------------------------------------------------------------------------------------------
// Cập nhật giao diện (timer 50 ms trong lv_timer_handler)
// ---------------------------------------------------------------------------------------------
void MusicScreen::refreshInfo() {
    if (!name_lbl) return;
    MusicEx &mm = MusicEx::getInstance();
    MusicEx::State st = mm.state();
    if (play_lbl) lv_label_set_text(play_lbl, st == MusicEx::ST_PLAYING ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    if (mode_lbl) lv_label_set_text(mode_lbl, mm.repeatLabel());

    if (st == MusicEx::ST_NO_MUSIC) {
        lv_label_set_text(name_lbl, "No music found on SD");
        lv_label_set_text(state_lbl, "put .mp3/.wav in / or /music");
        return;
    }
    char nm[48];
    mm.displayName(mm.current(), nm, sizeof(nm));
    lv_label_set_text(name_lbl, nm);

    const char *txt = "Ready";
    uint32_t color = 0x778899;
    switch (st) {
        case MusicEx::ST_PLAYING: txt = "Playing"; break;
        case MusicEx::ST_PAUSED:  txt = "Paused"; break;
        case MusicEx::ST_STOPPED: txt = "Stopped"; break;
        case MusicEx::ST_ERROR:   txt = mm.errorText(); color = 0xFF5544; break;
        default: break;
    }
    lv_label_set_text(state_lbl, txt);
    lv_obj_set_style_text_color(state_lbl, lv_color_hex(color), 0);
}

void MusicScreen::timer_cb(lv_timer_t *t) {
    MusicScreen *s = static_cast<MusicScreen *>(t->user_data);
    if (s) s->onTimer();
}

void MusicScreen::onTimer() {
    if (!screen_obj) return;
    MusicEx &mm = MusicEx::getInstance();

    if (mm.update() && roller) lv_roller_set_selected(roller, mm.current(), LV_ANIM_ON);   // hết bài -> bài kế

    uint8_t lv[MUS_BANDS];
    mm.levels(lv);
    for (int i = 0; i < MUS_BANDS; i++) {
        int h = 2 + (int)lv[i] * (VIZ_H - 2) / 255;
        if (bars[i] && lv_obj_get_height(bars[i]) != h) {
            lv_obj_set_height(bars[i], h);
            lv_obj_align(bars[i], LV_ALIGN_BOTTOM_LEFT, 4 + i * 19, 0);
        }
    }

    if (++tickN >= 5) {            // mỗi 250 ms
        tickN = 0;
        if (progress) lv_bar_set_value(progress, mm.progress(), LV_ANIM_OFF);
        refreshInfo();
    }
}

// ---------------------------------------------------------------------------------------------
// Dựng giao diện. Vùng nội dung 320 x 222 (có thanh trạng thái)
// ---------------------------------------------------------------------------------------------
static lv_obj_t *makeBtn(lv_obj_t *parent, int x, int w, const char *text, lv_obj_t **lblOut,
                         lv_event_cb_t cb, void *ud, uint32_t color) {
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_size(b, w, 30);
    lv_obj_align(b, LV_ALIGN_BOTTOM_LEFT, x, -2);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x0B0B16), 0);
    lv_obj_set_style_border_color(b, lv_color_hex(color), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_center(l);
    if (lblOut) *lblOut = l;
    return b;
}

void MusicScreen::build(lv_obj_t *parent) {
    MusicEx &mm = MusicEx::getInstance();
    mm.scan();

    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // Hàng đầu: [<]  MUSIC  (n tracks)       y 0..24
    back_btn = lv_btn_create(screen_obj);
    lv_obj_set_size(back_btn, 34, 22);
    lv_obj_align(back_btn, LV_ALIGN_TOP_LEFT, 4, 2);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x0B0B16), 0);
    lv_obj_set_style_border_color(back_btn, lv_color_hex(0x00FFCC), 0);
    lv_obj_set_style_border_width(back_btn, 1, 0);
    lv_obj_set_style_shadow_width(back_btn, 0, 0);
    lv_obj_add_event_cb(back_btn, back_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *bl = lv_label_create(back_btn);
    lv_label_set_text(bl, "<");
    lv_obj_center(bl);

    lv_obj_t *title = lv_label_create(screen_obj);
    lv_label_set_text(title, "MUSIC");
    lv_obj_set_style_text_color(title, lv_color_hex(0x00FFCC), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 46, 6);

    count_lbl = lv_label_create(screen_obj);
    char cb[24];
    snprintf(cb, sizeof(cb), "%u tracks", mm.count());
    lv_label_set_text(count_lbl, cb);
    lv_obj_set_style_text_color(count_lbl, lv_color_hex(0x778899), 0);
    lv_obj_align(count_lbl, LV_ALIGN_TOP_RIGHT, -8, 6);

    // Visualizer: 16 thanh, y 28..78
    lv_obj_t *viz = lv_obj_create(screen_obj);
    lv_obj_set_size(viz, 312, VIZ_H);
    lv_obj_align(viz, LV_ALIGN_TOP_LEFT, 4, 28);
    lv_obj_set_style_bg_opa(viz, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(viz, 0, 0);
    lv_obj_set_style_pad_all(viz, 0, 0);
    lv_obj_clear_flag(viz, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < MUS_BANDS; i++) {
        bars[i] = lv_obj_create(viz);
        lv_obj_set_size(bars[i], 15, 2);
        lv_obj_set_style_radius(bars[i], 2, 0);
        lv_obj_set_style_border_width(bars[i], 0, 0);
        lv_obj_set_style_pad_all(bars[i], 0, 0);
        // xanh ngọc -> tím theo tần số
        lv_color_t c = lv_color_mix(lv_color_hex(0xB066FF), lv_color_hex(0x00FFCC), (uint8_t)(i * 255 / (MUS_BANDS - 1)));
        lv_obj_set_style_bg_color(bars[i], c, 0);
        lv_obj_set_style_bg_opa(bars[i], LV_OPA_80, 0);
        lv_obj_clear_flag(bars[i], LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_align(bars[i], LV_ALIGN_BOTTOM_LEFT, i * 19 + 4, 0);
    }

    // Tên bài (cuộn nếu dài) + trạng thái, y 82..114
    name_lbl = lv_label_create(screen_obj);
    lv_obj_set_width(name_lbl, 304);
    lv_label_set_long_mode(name_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(name_lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(name_lbl, LV_ALIGN_TOP_LEFT, 8, 82);
    lv_label_set_text(name_lbl, "");

    progress = lv_bar_create(screen_obj);
    lv_obj_set_size(progress, 304, 5);
    lv_obj_align(progress, LV_ALIGN_TOP_LEFT, 8, 102);
    lv_bar_set_range(progress, 0, 100);
    lv_obj_set_style_bg_color(progress, lv_color_hex(0x1A1A2A), 0);
    lv_obj_set_style_bg_color(progress, lv_color_hex(0x00FFCC), LV_PART_INDICATOR);

    state_lbl = lv_label_create(screen_obj);
    lv_obj_set_style_text_color(state_lbl, lv_color_hex(0x778899), 0);
    lv_obj_align(state_lbl, LV_ALIGN_TOP_LEFT, 8, 110);
    lv_label_set_text(state_lbl, "");

    // Danh sách bài: 1 roller (nhẹ hơn 48 nút), y 126..186
    if (mm.count() > 0) {
        size_t cap = (size_t)mm.count() * 48 + 8;
        char *txt = (char *)malloc(cap);
        if (txt) {
            mm.listText(txt, cap);
            roller = lv_roller_create(screen_obj);
            lv_roller_set_options(roller, txt, LV_ROLLER_MODE_NORMAL);
            free(txt);                                           // LVGL đã chép chuỗi
            lv_roller_set_visible_row_count(roller, 3);
            lv_obj_set_width(roller, 304);
            lv_obj_align(roller, LV_ALIGN_TOP_LEFT, 8, 126);
            lv_obj_set_style_bg_color(roller, lv_color_hex(0x0B0B16), 0);
            lv_obj_set_style_text_color(roller, lv_color_hex(0x8899AA), 0);
            lv_obj_set_style_border_color(roller, lv_color_hex(0x223344), 0);
            lv_obj_set_style_bg_color(roller, lv_color_hex(0x103A3A), LV_PART_SELECTED);
            lv_obj_set_style_text_color(roller, lv_color_hex(0x00FFCC), LV_PART_SELECTED);
            lv_roller_set_selected(roller, mm.current(), LV_ANIM_OFF);
            lv_obj_add_event_cb(roller, roller_cb, LV_EVENT_VALUE_CHANGED, this);
        }
    }

    // Nút điều khiển, sát đáy vùng nội dung (y ~190..220)
    makeBtn(screen_obj, 8,   70, LV_SYMBOL_PREV, nullptr,   prev_cb, this, 0x00FFCC);
    makeBtn(screen_obj, 84,  90, LV_SYMBOL_PLAY, &play_lbl, play_cb, this, 0x00FF88);
    makeBtn(screen_obj, 180, 70, LV_SYMBOL_NEXT, nullptr,   next_cb, this, 0x00FFCC);
    makeBtn(screen_obj, 256, 56, "ALL",          &mode_lbl, mode_cb, this, 0xB066FF);

    refreshInfo();
    timer = lv_timer_create(timer_cb, 50, this);

#if MUS_AUTOPLAY
    if (mm.count() > 0) { mm.play(0); refreshInfo(); }
#endif
}