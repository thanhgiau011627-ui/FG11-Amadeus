#include "ConfigScreen.h"
#include "WifiManager.h"
#include "AIConfigEditor.h"
#include "DisplayDevice.h"
#include "UIManager.h"

typedef AIConfigEditor AE;

// Bộ style dùng chung cho cả trang WiFi & AI để tiết kiệm tối đa pool LVGL
static lv_style_t stBtn, stBtnAmber, stBtnDanger, stVal, stName, stTab, stPanel;
static bool stReady = false;

static void initHudStyles() {
    if (stReady) return;
    stReady = true;

    lv_style_init(&stPanel);
    lv_style_set_bg_color(&stPanel, lv_color_hex(0x070B13));
    lv_style_set_border_color(&stPanel, lv_color_hex(0xFF8C1A));
    lv_style_set_border_width(&stPanel, 1);
    lv_style_set_radius(&stPanel, 4);

    lv_style_init(&stBtn);
    lv_style_set_bg_color(&stBtn, lv_color_hex(0x0B101D));
    lv_style_set_border_color(&stBtn, lv_color_hex(0x00CCAA));
    lv_style_set_border_width(&stBtn, 1);
    lv_style_set_radius(&stBtn, 3);
    lv_style_set_pad_hor(&stBtn, 4);

    lv_style_init(&stBtnAmber);
    lv_style_set_bg_color(&stBtnAmber, lv_color_hex(0x140E08));
    lv_style_set_border_color(&stBtnAmber, lv_color_hex(0xFF8C1A));
    lv_style_set_border_width(&stBtnAmber, 1);
    lv_style_set_radius(&stBtnAmber, 3);

    lv_style_init(&stBtnDanger);
    lv_style_set_bg_color(&stBtnDanger, lv_color_hex(0x1C0810));
    lv_style_set_border_color(&stBtnDanger, lv_color_hex(0xFF3366));
    lv_style_set_border_width(&stBtnDanger, 1);
    lv_style_set_radius(&stBtnDanger, 3);

    lv_style_init(&stVal);
    lv_style_set_text_color(&stVal, lv_color_hex(0x55FFDD));

    lv_style_init(&stName);
    lv_style_set_text_color(&stName, lv_color_hex(0xFF9922));

    lv_style_init(&stTab);
    lv_style_set_border_color(&stTab, lv_color_hex(0x00E5CC));
    lv_style_set_border_width(&stTab, 1);
    lv_style_set_radius(&stTab, 3);
}

ConfigScreen::ConfigScreen() {}

ConfigScreen::~ConfigScreen() {
    destroy();
}

void ConfigScreen::destroy() {
    pw_panel = pw_ta = kb = nullptr;
    list = clr_btn = clr_lbl = nullptr;
    ai_page = ai_rows = ai_status = nullptr;
    ai_tab_btn[0] = ai_tab_btn[1] = nullptr;
    for (int i = 0; i < AE::FIELD_COUNT; i++) ai_val[i] = nullptr;
    ed_panel = ed_ta = ed_kb = nullptr;
    mode_btn = mode_lbl = title_lbl = bl_lbl = nullptr;
    back_btn = scan_btn = scan_lbl = status_lbl = slider_bl = nullptr;
    wifi_btn = wifi_lbl = nullptr;
    BaseScreen::destroy();
}

// ============================================================================
// Callback trang WiFi
// ============================================================================

void ConfigScreen::back_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        UIManager::getInstance().goBack();
    }
}

void ConfigScreen::scan_btn_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    if (WifiManager::getInstance().startScan()) {
        if (s->scan_lbl) lv_label_set_text(s->scan_lbl, "...");
        s->fillList("> Scanning RF spectrum...");
    }
}

void ConfigScreen::refreshWifiToggle() {
    if (!wifi_btn || !wifi_lbl) return;
    bool on = WifiManager::getInstance().isEnabled();
    lv_label_set_text(wifi_lbl, on ? "WF:ON" : "WF:OFF");
    lv_obj_set_style_text_color(wifi_lbl, lv_color_hex(on ? 0x55FFDD : 0xFF5577), 0);
    lv_obj_set_style_border_color(wifi_btn, lv_color_hex(on ? 0x00CCAA : 0xFF3366), 0);
}

void ConfigScreen::wifi_btn_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    WifiManager &wm = WifiManager::getInstance();
    bool next = !wm.isEnabled();
    wm.setEnabled(next);
    s->was_connecting = false;
    s->refreshWifiToggle();
    s->refreshStatus();
    if (next) {
        if (wm.startScan()) {
            if (s->scan_lbl) lv_label_set_text(s->scan_lbl, "...");
            s->fillList("> Scanning RF spectrum...");
        }
    } else {
        if (s->scan_lbl) lv_label_set_text(s->scan_lbl, "SCAN");
        s->fillList("> WiFi OFF (tap WF:OFF to enable)");
    }
}

void ConfigScreen::item_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int idx = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    WifiManager &wm = WifiManager::getInstance();
    if (idx < 0 || idx >= wm.getNetCount()) return;
    if (wm.getConnState() == WifiConnState::CONNECTING) return;

    const WifiNet &net = wm.getNet(idx);
    // Nếu mạng có mật khẩu HOẶC đã từng lưu trong NVS -> mở panel để Connect / Update / Forget
    if (net.secure || wm.isSaved(net.ssid)) {
        s->openPasswordPanel(idx);
    } else if (wm.connect(net.ssid, "")) {
        char buf[64];
        snprintf(buf, sizeof(buf), "> Linking: %s...", wm.getTargetSsid());
        s->setStatus(buf, 0xFFB000);
    }
}

void ConfigScreen::slider_cb(lv_event_t *e) {
    DisplayDevice::getInstance().setBrightness(lv_slider_get_value(lv_event_get_target(e)));
}

void ConfigScreen::inv_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) DisplayDevice::getInstance().invertDisplay();
}

void ConfigScreen::clr_btn_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uint32_t now = millis();
    if (s->clr_arm_ms == 0 || (now - s->clr_arm_ms) > 2500) {
        s->clr_arm_ms = now;
        if (s->clr_lbl) lv_label_set_text(s->clr_lbl, "SURE?");
        s->setStatus("> Tap CLR again to wipe all saved WiFi", 0xFF8C1A);
    } else {
        s->clr_arm_ms = 0;
        if (s->clr_lbl) lv_label_set_text(s->clr_lbl, "CLR");
        WifiManager::getInstance().forgetAll();
        s->setStatus("> All saved WiFi cleared from NVS", 0xFF3366);
        s->fillList(WifiManager::getInstance().getNetCount() > 0 ? nullptr : "> Tap SCAN to search");
    }
}

void ConfigScreen::kb_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s) return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY) s->doConnectFromPanel();
    else if (code == LV_EVENT_CANCEL) s->closePasswordPanel();
}

void ConfigScreen::connect_btn_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (s && lv_event_get_code(e) == LV_EVENT_CLICKED) s->doConnectFromPanel();
}

void ConfigScreen::forget_btn_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (s && lv_event_get_code(e) == LV_EVENT_CLICKED) s->doForgetFromPanel();
}

void ConfigScreen::cancel_btn_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (s && lv_event_get_code(e) == LV_EVENT_CLICKED) s->closePasswordPanel();
}

void ConfigScreen::eye_btn_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s || !s->pw_ta || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    lv_textarea_set_password_mode(s->pw_ta, !lv_textarea_get_password_mode(s->pw_ta));
}

// ============================================================================
// Giao diện chính (Steins;Gate / Amadeus HUD)
// ============================================================================

void ConfigScreen::build(lv_obj_t *parent) {
    initHudStyles();

    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // Thanh tiêu đề HUD trên cùng
    back_btn = lv_btn_create(screen_obj);
    lv_obj_set_size(back_btn, 36, 24);
    lv_obj_align(back_btn, LV_ALIGN_TOP_LEFT, 4, 4);
    lv_obj_add_style(back_btn, &stBtn, 0);
    lv_obj_add_event_cb(back_btn, back_btn_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *bl = lv_label_create(back_btn);
    lv_label_set_text(bl, "<");
    lv_obj_center(bl);

    title_lbl = lv_label_create(screen_obj);
    lv_label_set_text(title_lbl, "// SYS_WIFI");
    lv_obj_set_style_text_color(title_lbl, lv_color_hex(0xFF9922), 0);
    lv_obj_set_pos(title_lbl, 46, 8);

    wifi_btn = lv_btn_create(screen_obj);
    lv_obj_set_size(wifi_btn, 52, 24);
    lv_obj_set_pos(wifi_btn, 148, 4);
    lv_obj_add_style(wifi_btn, &stBtn, 0);
    lv_obj_add_event_cb(wifi_btn, wifi_btn_cb, LV_EVENT_CLICKED, this);
    wifi_lbl = lv_label_create(wifi_btn);
    lv_obj_center(wifi_lbl);
    refreshWifiToggle();

    mode_btn = lv_btn_create(screen_obj);
    lv_obj_set_size(mode_btn, 52, 24);
    lv_obj_align(mode_btn, LV_ALIGN_TOP_RIGHT, -64, 4);
    lv_obj_add_style(mode_btn, &stBtnAmber, 0);
    lv_obj_add_event_cb(mode_btn, mode_btn_cb, LV_EVENT_CLICKED, this);
    mode_lbl = lv_label_create(mode_btn);
    lv_label_set_text(mode_lbl, "AI");
    lv_obj_set_style_text_color(mode_lbl, lv_color_hex(0xFF9922), 0);
    lv_obj_center(mode_lbl);

    scan_btn = lv_btn_create(screen_obj);
    lv_obj_set_size(scan_btn, 56, 24);
    lv_obj_align(scan_btn, LV_ALIGN_TOP_RIGHT, -4, 4);
    lv_obj_add_style(scan_btn, &stBtn, 0);
    lv_obj_add_event_cb(scan_btn, scan_btn_cb, LV_EVENT_CLICKED, this);
    scan_lbl = lv_label_create(scan_btn);
    lv_label_set_text(scan_lbl, "SCAN");
    lv_obj_set_style_text_color(scan_lbl, lv_color_hex(0x55FFDD), 0);
    lv_obj_center(scan_lbl);

    lv_obj_t *top_sep = lv_obj_create(screen_obj);
    lv_obj_set_size(top_sep, 312, 1);
    lv_obj_set_pos(top_sep, 4, 31);
    lv_obj_set_style_bg_color(top_sep, lv_color_hex(0x553311), 0);
    lv_obj_set_style_border_width(top_sep, 0, 0);

    // Trạng thái mạng
    status_lbl = lv_label_create(screen_obj);
    lv_obj_set_width(status_lbl, 310);
    lv_label_set_long_mode(status_lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_color(status_lbl, lv_color_hex(0x8888AA), 0);
    lv_label_set_text(status_lbl, "> Initializing...");
    lv_obj_set_pos(status_lbl, 6, 35);

    // Danh sách mạng khung Cyber
    list = lv_list_create(screen_obj);
    lv_obj_set_size(list, 312, 148);
    lv_obj_set_pos(list, 4, 54);
    lv_obj_set_style_bg_color(list, lv_color_hex(0x070B13), 0);
    lv_obj_set_style_border_color(list, lv_color_hex(0x1C5566), 0);
    lv_obj_set_style_border_width(list, 1, 0);
    lv_obj_set_style_radius(list, 4, 0);
    lv_obj_set_style_pad_all(list, 3, 0);

    // Icon con mắt: chạm trực tiếp để đảo màu màn hình (invertDisplay)
    bl_lbl = lv_label_create(screen_obj);
    lv_label_set_text(bl_lbl, LV_SYMBOL_EYE_OPEN);
    lv_obj_set_style_text_color(bl_lbl, lv_color_hex(0xCC88FF), 0);
    lv_obj_set_pos(bl_lbl, 8, 214);
    lv_obj_add_flag(bl_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(bl_lbl, 8);   // mở rộng vùng chạm quanh icon cho dễ bấm
    lv_obj_add_event_cb(bl_lbl, inv_btn_cb, LV_EVENT_CLICKED, nullptr);

    // Thanh độ sáng kéo dài tới sát nút CLR
    slider_bl = lv_slider_create(screen_obj);
    lv_obj_set_size(slider_bl, 216, 8);
    lv_obj_set_pos(slider_bl, 34, 218);
    lv_slider_set_range(slider_bl, 10, 100);
    lv_slider_set_value(slider_bl, DisplayDevice::getInstance().brightness(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider_bl, lv_color_hex(0x161D2E), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider_bl, lv_color_hex(0xFF8C1A), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider_bl, lv_color_hex(0x55FFDD), LV_PART_KNOB);
    lv_obj_add_event_cb(slider_bl, slider_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    // Nút CLR dời sát góc dưới phải (x=264..316)
    clr_btn = lv_btn_create(screen_obj);
    lv_obj_set_size(clr_btn, 52, 24);
    lv_obj_set_pos(clr_btn, 264, 209);
    lv_obj_add_style(clr_btn, &stBtnDanger, 0);
    lv_obj_add_event_cb(clr_btn, clr_btn_cb, LV_EVENT_CLICKED, this);
    clr_lbl = lv_label_create(clr_btn);
    lv_label_set_text(clr_lbl, "CLR");
    lv_obj_set_style_text_color(clr_lbl, lv_color_hex(0xFF5577), 0);
    lv_obj_center(clr_lbl);

    fillList("> Scanning RF spectrum...");
    refreshStatus();
}

void ConfigScreen::setStatus(const char *txt, uint32_t color) {
    if (!status_lbl) return;
    lv_label_set_text(status_lbl, txt);
    lv_obj_set_style_text_color(status_lbl, lv_color_hex(color), 0);
}

void ConfigScreen::refreshStatus() {
    WifiManager &wm = WifiManager::getInstance();
    if (!wm.isEnabled()) {
        setStatus("> LINK: WIFI OFF", 0xFF5577);
        return;
    }

    char buf[80];
    if (wm.isConnected()) {
        snprintf(buf, sizeof(buf), "> LINK: %s (%ddBm)", wm.getSsid().c_str(), wm.getRssi());
        setStatus(buf, 0x55FFDD);
    } else {
        setStatus("> LINK: OFFLINE", 0x8888AA);
    }
}

// ============================================================================
// Danh sách mạng (kèm tag [ON] / [SV])
// ============================================================================

void ConfigScreen::fillList(const char *message) {
    if (!list) return;
    lv_obj_clean(list);

    if (message) {
        lv_obj_t *t = lv_list_add_text(list, message);
        lv_obj_set_style_text_color(t, lv_color_hex(0x8888AA), 0);
        return;
    }

    WifiManager &wm = WifiManager::getInstance();
    String curSsid = wm.isConnected() ? wm.getSsid() : String();

    for (int i = 0; i < wm.getNetCount() && i < 10; i++) {
        const WifiNet &n = wm.getNet(i);
        bool active = (curSsid.length() > 0 && curSsid == n.ssid);
        bool saved  = wm.isSaved(n.ssid);

        const char *tag = active ? "[ON] " : (saved ? "[SV] " : "");
        char line[72];
        snprintf(line, sizeof(line), "%s%s (%d)%s", tag, n.ssid, (int)n.rssi, n.secure ? " *" : "");

        lv_obj_t *btn = lv_list_add_btn(list, LV_SYMBOL_WIFI, line);
        lv_obj_set_style_bg_color(btn, lv_color_hex(active ? 0x0A1F24 : 0x0B101D), 0);
        lv_obj_set_style_text_color(btn, lv_color_hex(active ? 0x55FFDD : (saved ? 0xFFB000 : 0x9BE7FF)), 0);
        lv_obj_set_style_border_width(btn, 0, 0);
        lv_obj_set_user_data(btn, (void *)(intptr_t)i);
        lv_obj_add_event_cb(btn, item_cb, LV_EVENT_CLICKED, this);
        lv_obj_t *lbl = lv_obj_get_child(btn, -1);
        if (lbl) lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
    }
}

// ============================================================================
// Bảng nhập mật khẩu / Quên WiFi đã lưu
// ============================================================================

void ConfigScreen::openPasswordPanel(int idx) {
    if (pw_panel || !screen_obj) return;
    sel_idx = idx;

    WifiManager &wm = WifiManager::getInstance();
    const WifiNet &net = wm.getNet(idx);
    bool saved = wm.isSaved(net.ssid);

    pw_panel = lv_obj_create(screen_obj);
    lv_obj_set_size(pw_panel, 320, 240);
    lv_obj_set_pos(pw_panel, 0, 0);
    lv_obj_set_style_bg_color(pw_panel, lv_color_hex(0x05070D), 0);
    lv_obj_set_style_bg_opa(pw_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(pw_panel, 0, 0);
    lv_obj_set_style_radius(pw_panel, 0, 0);
    lv_obj_set_style_pad_all(pw_panel, 0, 0);
    lv_obj_clear_flag(pw_panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(pw_panel);
    lv_obj_set_width(title, 240);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFF9922), 0);
    char tbuf[56];
    snprintf(tbuf, sizeof(tbuf), "// NODE: %s", net.ssid);
    lv_label_set_text(title, tbuf);
    lv_obj_set_pos(title, 8, 6);

    if (saved) {
        lv_obj_t *sv = lv_label_create(pw_panel);
        lv_label_set_text(sv, "[SAVED]");
        lv_obj_set_style_text_color(sv, lv_color_hex(0x55FFDD), 0);
        lv_obj_align(sv, LV_ALIGN_TOP_RIGHT, -8, 6);
    }

    pw_ta = lv_textarea_create(pw_panel);
    lv_obj_set_size(pw_ta, 244, 34);
    lv_obj_set_pos(pw_ta, 8, 28);
    lv_textarea_set_one_line(pw_ta, true);
    lv_textarea_set_password_mode(pw_ta, true);
    lv_textarea_set_max_length(pw_ta, 63);
    lv_textarea_set_placeholder_text(pw_ta, saved ? wm.getSavedPass(net.ssid).c_str() : "Password...");

    if (saved) {
        lv_textarea_set_text(pw_ta, wm.getSavedPass(net.ssid).c_str());
        lv_textarea_set_password_mode(pw_ta, true);   // hiện rõ chữ luôn (bỏ dòng này nếu muốn hiện dấu ***)
    }

    lv_obj_set_style_bg_color(pw_ta, lv_color_hex(0x0B101D), 0);
    lv_obj_set_style_border_color(pw_ta, lv_color_hex(0x00CCAA), 0);
    lv_obj_set_style_text_color(pw_ta, lv_color_hex(0x55FFDD), 0);

    lv_obj_t *eye = lv_btn_create(pw_panel);
    lv_obj_set_size(eye, 54, 34);
    lv_obj_set_pos(eye, 258, 28);
    lv_obj_add_style(eye, &stBtnAmber, 0);
    lv_obj_add_event_cb(eye, eye_btn_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *el = lv_label_create(eye);
    lv_label_set_text(el, LV_SYMBOL_EYE_OPEN);
    lv_obj_set_style_text_color(el, lv_color_hex(0xFF9922), 0);
    lv_obj_center(el);

    if (saved) {
        // 3 nút: JOIN | FORGET | CANCEL
        lv_obj_t *cbtn = lv_btn_create(pw_panel);
        lv_obj_set_size(cbtn, 98, 28);
        lv_obj_set_pos(cbtn, 8, 68);
        lv_obj_set_style_bg_color(cbtn, lv_color_hex(0x005544), 0);
        lv_obj_set_style_border_color(cbtn, lv_color_hex(0x00FFCC), 0);
        lv_obj_set_style_border_width(cbtn, 1, 0);
        lv_obj_add_event_cb(cbtn, connect_btn_cb, LV_EVENT_CLICKED, this);
        lv_obj_t *cl = lv_label_create(cbtn);
        lv_label_set_text(cl, "JOIN");
        lv_obj_center(cl);

        lv_obj_t *fbtn = lv_btn_create(pw_panel);
        lv_obj_set_size(fbtn, 98, 28);
        lv_obj_set_pos(fbtn, 111, 68);
        lv_obj_add_style(fbtn, &stBtnDanger, 0);
        lv_obj_add_event_cb(fbtn, forget_btn_cb, LV_EVENT_CLICKED, this);
        lv_obj_t *fl = lv_label_create(fbtn);
        lv_label_set_text(fl, "FORGET");
        lv_obj_set_style_text_color(fl, lv_color_hex(0xFF5577), 0);
        lv_obj_center(fl);

        lv_obj_t *xbtn = lv_btn_create(pw_panel);
        lv_obj_set_size(xbtn, 98, 28);
        lv_obj_set_pos(xbtn, 214, 68);
        lv_obj_add_style(xbtn, &stBtnAmber, 0);
        lv_obj_add_event_cb(xbtn, cancel_btn_cb, LV_EVENT_CLICKED, this);
        lv_obj_t *xl = lv_label_create(xbtn);
        lv_label_set_text(xl, "CANCEL");
        lv_obj_center(xl);
    } else {
        // 2 nút: JOIN | CANCEL
        lv_obj_t *cbtn = lv_btn_create(pw_panel);
        lv_obj_set_size(cbtn, 148, 28);
        lv_obj_set_pos(cbtn, 8, 68);
        lv_obj_set_style_bg_color(cbtn, lv_color_hex(0x005544), 0);
        lv_obj_set_style_border_color(cbtn, lv_color_hex(0x00FFCC), 0);
        lv_obj_set_style_border_width(cbtn, 1, 0);
        lv_obj_add_event_cb(cbtn, connect_btn_cb, LV_EVENT_CLICKED, this);
        lv_obj_t *cl = lv_label_create(cbtn);
        lv_label_set_text(cl, "JOIN");
        lv_obj_center(cl);

        lv_obj_t *xbtn = lv_btn_create(pw_panel);
        lv_obj_set_size(xbtn, 148, 28);
        lv_obj_set_pos(xbtn, 164, 68);
        lv_obj_add_style(xbtn, &stBtnAmber, 0);
        lv_obj_add_event_cb(xbtn, cancel_btn_cb, LV_EVENT_CLICKED, this);
        lv_obj_t *xl = lv_label_create(xbtn);
        lv_label_set_text(xl, "CANCEL");
        lv_obj_center(xl);
    }

    kb = lv_keyboard_create(pw_panel);
    lv_obj_set_size(kb, 320, 134);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, pw_ta);
    lv_obj_add_event_cb(kb, kb_cb, LV_EVENT_ALL, this);
}

void ConfigScreen::closePasswordPanel() {
    if (!pw_panel) return;
    lv_obj_t *p = pw_panel;
    pw_panel = nullptr;
    pw_ta = nullptr;
    kb = nullptr;
    lv_obj_del_async(p);
}

void ConfigScreen::doConnectFromPanel() {
    WifiManager &wm = WifiManager::getInstance();
    if (!pw_panel || !pw_ta || sel_idx < 0 || sel_idx >= wm.getNetCount()) return;
    char pass[72];
    strncpy(pass, lv_textarea_get_text(pw_ta), sizeof(pass) - 1);
    pass[sizeof(pass) - 1] = 0;
    char ssid[33];
    strncpy(ssid, wm.getNet(sel_idx).ssid, sizeof(ssid) - 1);
    ssid[sizeof(ssid) - 1] = 0;
    bool useSaved = (pass[0] == 0 && wm.isSaved(ssid));
    closePasswordPanel();

    bool ok = useSaved ? wm.connectSaved(ssid) : wm.connect(ssid, pass);
    if (ok) {
        char buf[64];
        snprintf(buf, sizeof(buf), "> Linking: %s...", ssid);
        setStatus(buf, 0xFFB000);
    }
}

void ConfigScreen::doForgetFromPanel() {
    WifiManager &wm = WifiManager::getInstance();
    if (!pw_panel || sel_idx < 0 || sel_idx >= wm.getNetCount()) return;
    char ssid[33];
    strncpy(ssid, wm.getNet(sel_idx).ssid, sizeof(ssid) - 1);
    ssid[sizeof(ssid) - 1] = 0;
    closePasswordPanel();
    if (wm.forget(ssid)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "> Forgot: %s", ssid);
        setStatus(buf, 0xFF3366);
        fillList(nullptr);
    }
}

// ============================================================================
// Trang "AI" (giữ nguyên toàn bộ logic AIConfigEditor + phong cách HUD)
// ============================================================================

struct AiCell { int8_t id; int16_t x, y, w; bool cell; };
static const AiCell TAB0[] = {
    {AE::F_HOST, 0, 1, 0, false}, {AE::F_PATH, 0, 28, 0, false}, {AE::F_KEY, 0, 55, 0, false},
    {AE::F_KEEPALIVE, 0, 82, 0, false}, {AE::F_VERSION, 0, 109, 0, false}};
static const AiCell TAB1[] = {
    {AE::F_RAW, 0, 1, 0, false}, {AE::F_MODEL, 0, 28, 0, false}, {AE::F_PROMPT, 0, 55, 0, false},
    {AE::F_VOICE, 6, 84, 150, true}, {AE::F_ASR, 164, 84, 150, true},
    {AE::F_THINKING, 6, 111, 150, true}, {AE::F_OUTPUT, 164, 111, 150, true}};

void ConfigScreen::mode_btn_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    s->showPage(s->page == PAGE_WIFI ? PAGE_AI : PAGE_WIFI);
}

void ConfigScreen::showPage(Page p) {
    if (!screen_obj || p == page) return;
    closeEditor(false);
    closePasswordPanel();
    page = p;
    bool aiOn = (p == PAGE_AI);

    lv_obj_t *wifi_objs[] = {list, status_lbl, slider_bl, bl_lbl, wifi_btn, scan_btn, clr_btn};
    for (lv_obj_t *o : wifi_objs) {
        if (!o) continue;
        if (aiOn) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    }
    if (title_lbl) lv_label_set_text(title_lbl, aiOn ? "// AMADEUS_CFG" : "// SYS_WIFI");
    if (mode_lbl)  lv_label_set_text(mode_lbl,  aiOn ? "WIFI" : "AI");

    if (aiOn) {
        if (list) lv_obj_clean(list);
        ai.load();
        buildAiPage();
    } else {
        destroyAiPage();
        fillList(WifiManager::getInstance().getNetCount() > 0 ? nullptr : "> Tap SCAN to search");
    }
}

void ConfigScreen::destroyAiPage() {
    pending_edit = -1;
    closeEditor(false);
    if (ai_page) {
        lv_obj_del_async(ai_page);
        ai_page = nullptr;
    }
    ai_rows = nullptr;
    ai_status = nullptr;
    ai_tab_btn[0] = ai_tab_btn[1] = nullptr;
    for (int i = 0; i < AE::FIELD_COUNT; i++) { ai_val[i] = nullptr; ai_cell[i] = false; }
}

void ConfigScreen::setAiStatus(const char *txt, uint32_t color) {
    if (!ai_status) return;
    lv_label_set_text(ai_status, txt);
    lv_obj_set_style_text_color(ai_status, lv_color_hex(color), 0);
}

void ConfigScreen::setAiError(const char *prefix, const String &err) {
    char msg[100];
    snprintf(msg, sizeof(msg), "%s%s", prefix, err.c_str());
    setAiStatus(msg, 0xFF3366);
}

void ConfigScreen::refreshAiRows() {
    for (int id = 0; id < AE::FIELD_COUNT; id++) {
        if (!ai_val[id]) continue;
        String t = ai.summary(id);
        if (ai_cell[id]) t = String(AE::fieldShort(id)) + ": " + t;
        lv_label_set_text(ai_val[id], t.c_str());
    }
}

void ConfigScreen::buildAiRows() {
    if (!ai_rows) return;
    initHudStyles();
    lv_obj_clean(ai_rows);
    for (int i = 0; i < AE::FIELD_COUNT; i++) { ai_val[i] = nullptr; ai_cell[i] = false; }

    const AiCell *cells = ai_tab == 0 ? TAB0 : TAB1;
    int n = ai_tab == 0 ? (int)(sizeof(TAB0) / sizeof(TAB0[0])) : (int)(sizeof(TAB1) / sizeof(TAB1[0]));
    for (int i = 0; i < n; i++) {
        const AiCell &c = cells[i];
        int bx = c.cell ? c.x : 80;
        int bw = c.cell ? c.w : 232;
        if (!c.cell) {
            lv_obj_t *name = lv_label_create(ai_rows);
            lv_label_set_text(name, AE::fieldShort(c.id));
            lv_obj_add_style(name, &stName, 0);
            lv_obj_set_pos(name, 6, c.y + 5);
        }
        lv_obj_t *btn = lv_btn_create(ai_rows);
        lv_obj_set_size(btn, bw, 24);
        lv_obj_set_pos(btn, bx, c.y);
        lv_obj_add_style(btn, &stBtn, 0);
        lv_obj_set_user_data(btn, (void *)(intptr_t)c.id);
        lv_obj_add_event_cb(btn, ai_row_cb, LV_EVENT_CLICKED, this);

        lv_obj_t *v = lv_label_create(btn);
        lv_obj_set_size(v, bw - 12, 16);
        lv_label_set_long_mode(v, LV_LABEL_LONG_DOT);
        lv_obj_add_style(v, &stVal, 0);
        lv_obj_align(v, LV_ALIGN_LEFT_MID, 0, 0);
        ai_val[c.id] = v;
        ai_cell[c.id] = c.cell;
    }
    refreshAiRows();
}

void ConfigScreen::ai_tab_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    s->switchAiTab((int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e)));
}

void ConfigScreen::switchAiTab(int t) {
    if (!ai_page || t < 0 || t > 1) return;
    ai_tab = t;
    for (int i = 0; i < 2; i++) {
        if (!ai_tab_btn[i]) continue;
        lv_obj_set_style_bg_color(ai_tab_btn[i], lv_color_hex(i == ai_tab ? 0x005544 : 0x0B101D), 0);
        lv_obj_set_style_border_color(ai_tab_btn[i], lv_color_hex(i == ai_tab ? 0x00FFCC : 0xFF8C1A), 0);
    }
    buildAiRows();
}

void ConfigScreen::createAiRows() {
    if (!ai_page || ai_rows) return;
    ai_rows = lv_obj_create(ai_page);
    lv_obj_set_size(ai_rows, 320, 138);
    lv_obj_set_pos(ai_rows, 0, 25);
    lv_obj_set_style_bg_opa(ai_rows, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ai_rows, 0, 0);
    lv_obj_set_style_pad_all(ai_rows, 0, 0);
    lv_obj_clear_flag(ai_rows, LV_OBJ_FLAG_SCROLLABLE);
}

void ConfigScreen::buildAiPage() {
    if (ai_page || !screen_obj) return;
    initHudStyles();

    ai_page = lv_obj_create(screen_obj);
    lv_obj_set_size(ai_page, 320, 204);
    lv_obj_set_pos(ai_page, 0, 34);
    lv_obj_set_style_bg_opa(ai_page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ai_page, 0, 0);
    lv_obj_set_style_pad_all(ai_page, 0, 0);
    lv_obj_clear_flag(ai_page, LV_OBJ_FLAG_SCROLLABLE);

    static const char *TAB_TXT[2] = {"CONNECTION", "MODEL / SETUP"};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *t = lv_btn_create(ai_page);
        lv_obj_set_size(t, 150, 22);
        lv_obj_set_pos(t, 6 + i * 158, 0);
        lv_obj_add_style(t, &stTab, 0);
        lv_obj_set_user_data(t, (void *)(intptr_t)i);
        lv_obj_add_event_cb(t, ai_tab_cb, LV_EVENT_CLICKED, this);
        lv_obj_t *l = lv_label_create(t);
        lv_label_set_text(l, TAB_TXT[i]);
        lv_obj_center(l);
        ai_tab_btn[i] = t;
    }

    createAiRows();

    static const char *BTN_TXT[4] = {"APPLY", "SAVE SD", "LOAD SD", "RESET"};
    static const uint32_t BTN_BG[4]  = {0x005544, 0x102848, 0x102848, 0x2A1014};
    static const uint32_t BTN_BD[4]  = {0x00FFCC, 0x00AAFF, 0x00AAFF, 0xFF5533};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = lv_btn_create(ai_page);
        lv_obj_set_size(b, 74, 22);
        lv_obj_set_pos(b, 6 + i * 78, 165);
        lv_obj_set_style_bg_color(b, lv_color_hex(BTN_BG[i]), 0);
        lv_obj_set_style_border_color(b, lv_color_hex(BTN_BD[i]), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_radius(b, 3, 0);
        lv_obj_set_user_data(b, (void *)(intptr_t)i);
        lv_obj_add_event_cb(b, ai_btn_cb, LV_EVENT_CLICKED, this);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, BTN_TXT[i]);
        lv_obj_center(l);
    }

    ai_status = lv_label_create(ai_page);
    lv_obj_set_size(ai_status, 308, 16);
    lv_label_set_long_mode(ai_status, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_color(ai_status, lv_color_hex(0x8888AA), 0);
    lv_label_set_text(ai_status, ai.sdReady() ? "> Tap a field to modify" : "> SD unmounted (auto on SAVE/LOAD)");
    lv_obj_set_pos(ai_status, 6, 189);

    switchAiTab(ai_tab);
}

void ConfigScreen::ai_row_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int id = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    if (AE::isToggle(id)) {
        String err;
        if (s->ai.toggle(id, &err)) {
            s->refreshAiRows();
            s->setAiStatus("> Modified - tap APPLY or SAVE SD", 0xFFB000);
        } else {
            s->setAiError("> ERR: ", err);
        }
        return;
    }
    s->requestEditor(id);
}

void ConfigScreen::ai_btn_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    s->aiAction((int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e)));
}

void ConfigScreen::aiAction(int id) {
    String err;
    switch (id) {
        case 0:
            if (ai.apply(&err)) setAiStatus("> Applied! Reconnecting WS...", 0x55FFDD);
            else setAiError("> ERR: ", err);
            break;
        case 1:
            if (ai.saveSd(&err)) setAiStatus("> Saved to SD: /ai_config.json", 0x55FFDD);
            else setAiError("> SD ERR: ", err);
            break;
        case 2:
            if (ai.loadSd(&err)) { refreshAiRows(); setAiStatus("> Loaded from SD & applied", 0x55FFDD); }
            else setAiError("> SD ERR: ", err);
            break;
        case 3:
            ai.reset();
            refreshAiRows();
            setAiStatus("> Reset to defaults", 0xFFB000);
            break;
    }
}

void ConfigScreen::requestEditor(int field) {
    if (pending_edit >= 0 || ed_panel || !ai_rows) return;
    pending_edit = field;
    pending_delay = 3;
    lv_obj_t *r = ai_rows;
    ai_rows = nullptr;
    for (int i = 0; i < AE::FIELD_COUNT; i++) { ai_val[i] = nullptr; ai_cell[i] = false; }
    lv_obj_del_async(r);
}

void ConfigScreen::openEditor(int field) {
    if (ed_panel || !screen_obj || field < 0 || field >= AE::FIELD_COUNT || AE::isToggle(field)) return;
    ed_field = field;

    ed_panel = lv_obj_create(screen_obj);
    lv_obj_set_size(ed_panel, 320, 240);
    lv_obj_set_pos(ed_panel, 0, 0);
    lv_obj_set_style_bg_color(ed_panel, lv_color_hex(0x05070D), 0);
    lv_obj_set_style_bg_opa(ed_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(ed_panel, 0, 0);
    lv_obj_set_style_radius(ed_panel, 0, 0);
    lv_obj_set_style_pad_all(ed_panel, 0, 0);
    lv_obj_clear_flag(ed_panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(ed_panel);
    lv_obj_set_size(title, 170, 16);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFF9922), 0);
    lv_label_set_text_fmt(title, "// %s", AE::fieldName(field));
    lv_obj_set_pos(title, 8, 9);

    lv_obj_t *ok = lv_btn_create(ed_panel);
    lv_obj_set_size(ok, 62, 26);
    lv_obj_set_pos(ok, 182, 4);
    lv_obj_set_style_bg_color(ok, lv_color_hex(0x005544), 0);
    lv_obj_set_style_border_color(ok, lv_color_hex(0x00FFCC), 0);
    lv_obj_set_style_border_width(ok, 1, 0);
    lv_obj_add_event_cb(ok, ed_ok_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *okl = lv_label_create(ok);
    lv_label_set_text(okl, "OK");
    lv_obj_center(okl);

    lv_obj_t *xb = lv_btn_create(ed_panel);
    lv_obj_set_size(xb, 62, 26);
    lv_obj_set_pos(xb, 250, 4);
    lv_obj_add_style(xb, &stBtnAmber, 0);
    lv_obj_add_event_cb(xb, ed_cancel_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *xl = lv_label_create(xb);
    lv_label_set_text(xl, "CANCEL");
    lv_obj_center(xl);

    bool multi = AE::isMultiline(field);
    ed_ta = lv_textarea_create(ed_panel);
    lv_obj_set_size(ed_ta, 304, multi ? 70 : 34);
    lv_obj_set_pos(ed_ta, 8, 34);
    lv_textarea_set_one_line(ed_ta, !multi);
    lv_textarea_set_max_length(ed_ta, AE::maxLen(field));
    lv_obj_set_style_bg_color(ed_ta, lv_color_hex(0x0B101D), 0);
    lv_obj_set_style_border_color(ed_ta, lv_color_hex(0x00CCAA), 0);
    lv_obj_set_style_text_color(ed_ta, lv_color_hex(0x55FFDD), 0);
    if (AE::isSecret(field)) lv_textarea_set_password_mode(ed_ta, true);
    if (AE::isNumeric(field)) lv_textarea_set_accepted_chars(ed_ta, "0123456789");
    lv_textarea_set_text(ed_ta, ai.text(field).c_str());

    ed_kb = lv_keyboard_create(ed_panel);
    lv_obj_set_size(ed_kb, 320, 134);
    lv_obj_align(ed_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(ed_kb, ed_ta);
    lv_obj_add_event_cb(ed_kb, ed_kb_cb, LV_EVENT_ALL, this);
}

void ConfigScreen::closeEditor(bool rebuild) {
    if (!ed_panel) return;
    lv_obj_t *p = ed_panel;
    ed_panel = nullptr;
    ed_ta = nullptr;
    ed_kb = nullptr;
    ed_field = -1;
    lv_obj_del_async(p);
    if (rebuild && ai_page && !ai_rows) {
        createAiRows();
        buildAiRows();
    }
}

void ConfigScreen::commitEditor() {
    if (!ed_panel || !ed_ta) return;
    String txt = lv_textarea_get_text(ed_ta);
    int field = ed_field;
    String err;
    bool ok = ai.commit(field, txt, &err);
    closeEditor();
    if (ok) {
        refreshAiRows();
        setAiStatus("> Modified - tap APPLY or SAVE SD", 0xFFB000);
    } else {
        setAiError("> ERR: ", err);
    }
}

void ConfigScreen::ed_kb_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (!s) return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY) s->commitEditor();
    else if (code == LV_EVENT_CANCEL) s->closeEditor();
}

void ConfigScreen::ed_ok_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (s && lv_event_get_code(e) == LV_EVENT_CLICKED) s->commitEditor();
}

void ConfigScreen::ed_cancel_cb(lv_event_t *e) {
    ConfigScreen *s = static_cast<ConfigScreen *>(lv_event_get_user_data(e));
    if (s && lv_event_get_code(e) == LV_EVENT_CLICKED) s->closeEditor();
}

// ============================================================================
// Vòng lặp cập nhật UI
// ============================================================================

void ConfigScreen::tick() {
    if (!screen_obj) return;

    if (pending_edit >= 0 && --pending_delay <= 0) {
        int f = pending_edit;
        pending_edit = -1;
        openEditor(f);
    }

    uint32_t now = millis();
    if (clr_arm_ms && (now - clr_arm_ms) > 2500) {
        clr_arm_ms = 0;
        if (clr_lbl) lv_label_set_text(clr_lbl, "CLR");
    }

    WifiManager &wm = WifiManager::getInstance();

    if (need_scan) {
        need_scan = false;
        if (!wm.isEnabled()) fillList("> WiFi OFF (tap WF:OFF to enable)");
        else if (wm.startScan()) fillList("> Scanning RF spectrum...");
        else fillList("> Scan busy - tap SCAN");
    }

    WifiScanResult sr = wm.consumeScanResult();
    if (sr != WifiScanResult::NONE) {
        if (scan_lbl) lv_label_set_text(scan_lbl, "SCAN");
        if (sr == WifiScanResult::FAILED) fillList("> Scan failed - tap SCAN");
        else fillList(wm.getNetCount() == 0 ? "> No networks found" : nullptr);
    }

    if (now - last_status_ms < 500) return;
    last_status_ms = now;

    switch (wm.getConnState()) {
        case WifiConnState::CONNECTING:
            was_connecting = true;
            break;
        case WifiConnState::FAILED:
            if (was_connecting) {
                was_connecting = false;
                setStatus("> Failed - wrong password?", 0xFF3366);
            }
            break;
        default:
            if (was_connecting) {
                was_connecting = false;
                if (page == PAGE_WIFI && wm.getNetCount() > 0) fillList(nullptr); // cập nhật lại nhãn [ON]/[SV]
            }
            refreshStatus();
            break;
    }
}