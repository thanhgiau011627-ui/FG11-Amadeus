#include "SmartHomeScreen.h"
#include "UIManager.h"
#include "secrets.h"
#include "SmartHomeEx.h"
#include <cstdio>

// Kết nối MQTT nằm trong SmartHomeEx (task nền, dùng chung với Amadeus). Màn hình này chỉ hiển thị + gửi lệnh.
static const char *RELAY_NAMES[4] = {"RELAY 0", "RELAY 1", "RELAY 2", "RELAY 3"};
static uint32_t s_seenSeq = 0;

#if defined(LV_FONT_MONTSERRAT_10) && LV_FONT_MONTSERRAT_10
  #define SH_SM_FONT (&lv_font_montserrat_10)
#else
  #define SH_SM_FONT (LV_FONT_DEFAULT)
#endif

static lv_style_t stShCard, stShOn, stShOff;
static bool stShReady = false;

static void initShStyles() {
    if (stShReady) return;
    stShReady = true;

    lv_style_init(&stShCard);
    lv_style_set_bg_color(&stShCard, lv_color_hex(0x070B14));
    lv_style_set_bg_opa(&stShCard, LV_OPA_50);
    lv_style_set_border_color(&stShCard, lv_color_hex(0xFF8C1A));
    lv_style_set_border_width(&stShCard, 1);
    lv_style_set_radius(&stShCard, 5);

    lv_style_init(&stShOn);
    lv_style_set_bg_color(&stShOn, lv_color_hex(0x082A22));
    lv_style_set_bg_opa(&stShOn, LV_OPA_60);
    lv_style_set_border_color(&stShOn, lv_color_hex(0x00FF88));
    lv_style_set_border_width(&stShOn, 1);
    lv_style_set_radius(&stShOn, 5);

    lv_style_init(&stShOff);
    lv_style_set_bg_color(&stShOff, lv_color_hex(0x070B14));
    lv_style_set_bg_opa(&stShOff, LV_OPA_40);
    lv_style_set_border_color(&stShOff, lv_color_hex(0x283648));
    lv_style_set_border_width(&stShOff, 1);
    lv_style_set_radius(&stShOff, 5);
}

SmartHomeScreen::SmartHomeScreen() {}

SmartHomeScreen::~SmartHomeScreen() {
    destroy();
}

void SmartHomeScreen::destroy() {
    SmartHomeEx::getInstance().keepAlive(false);   // rời màn: kết nối tự ngắt sau SH_IDLE_MS nếu không ai dùng

    conn_lbl = nullptr;
    fx_btn   = nullptr;
    fx_lbl   = nullptr;
    for (int i = 0; i < 4; i++) {
        relay_btn[i] = nullptr;
        relay_st[i]  = nullptr;
    }
    BaseScreen::destroy();
}

void SmartHomeScreen::back_cb(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        UIManager::getInstance().goBack();
    }
}

void SmartHomeScreen::sendCmd(const char *cmd) {
    SmartHomeEx::getInstance().sendRaw(cmd);
}

void SmartHomeScreen::relay_cb(lv_event_t *e) {
    SmartHomeScreen *s = static_cast<SmartHomeScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int idx = static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(lv_event_get_target(e))));
    if (idx < 0 || idx > 3) return;
    char cmd[4];
    snprintf(cmd, sizeof(cmd), "w%d", idx);
    s->sendCmd(cmd);
}

void SmartHomeScreen::cmd_cb(lv_event_t *e) {
    SmartHomeScreen *s = static_cast<SmartHomeScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    const char *cmd = static_cast<const char *>(lv_obj_get_user_data(lv_event_get_target(e)));
    s->sendCmd(cmd);
}

void SmartHomeScreen::build(lv_obj_t *parent) {
    initShStyles();
    SmartHomeEx::getInstance().keepAlive(true);

    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // ------------------------------------------------------------------------
    // 1. HEADER BAR (y=4..28)
    // ------------------------------------------------------------------------
    lv_obj_t *back = lv_btn_create(screen_obj);
    lv_obj_set_pos(back, 4, 4);
    lv_obj_set_size(back, 36, 24);
    lv_obj_add_style(back, &stShCard, 0);
    lv_obj_set_style_border_color(back, lv_color_hex(0x00CCAA), 0);
    lv_obj_add_event_cb(back, back_cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *bl = lv_label_create(back);
    lv_label_set_text(bl, "<");
    lv_obj_center(bl);

    lv_obj_t *title = lv_label_create(screen_obj);
    lv_obj_set_style_text_font(title, SH_SM_FONT, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFF9922), 0);
    lv_label_set_text(title, "// FG#11_SMARTHOME");
    lv_obj_set_pos(title, 46, 10);

    conn_lbl = lv_label_create(screen_obj);
    lv_obj_set_style_text_font(conn_lbl, SH_SM_FONT, 0);
    lv_obj_set_style_text_color(conn_lbl, lv_color_hex(0x8888AA), 0);
    lv_label_set_text(conn_lbl, "[CONNECTING]");
    lv_obj_align(conn_lbl, LV_ALIGN_TOP_RIGHT, -6, 10);

    // ------------------------------------------------------------------------
    // 2. LƯỚI 4 RELAY (2x2 tại y=34..166)
    // ------------------------------------------------------------------------
    for (int i = 0; i < 4; i++) {
        int col = i % 2;
        int row = i / 2;

        lv_obj_t *b = lv_btn_create(screen_obj);
        lv_obj_set_pos(b, col ? 164 : 4, 34 + row * 68);
        lv_obj_set_size(b, 152, 62);
        lv_obj_add_style(b, &stShOff, 0);
        lv_obj_set_user_data(b, reinterpret_cast<void *>(static_cast<intptr_t>(i)));
        lv_obj_add_event_cb(b, relay_cb, LV_EVENT_CLICKED, this);
        relay_btn[i] = b;

        lv_obj_t *tag = lv_label_create(b);
        lv_obj_set_style_text_font(tag, SH_SM_FONT, 0);
        lv_obj_set_style_text_color(tag, lv_color_hex(0xFF9922), 0);
        lv_label_set_text_fmt(tag, "[R%d] %s", i, RELAY_NAMES[i]);
        lv_obj_align(tag, LV_ALIGN_TOP_LEFT, 4, 2);

        lv_obj_t *st = lv_label_create(b);
        lv_obj_set_style_text_color(st, lv_color_hex(0x667788), 0);
        lv_label_set_text(st, "OFF");
        lv_obj_align(st, LV_ALIGN_BOTTOM_RIGHT, -6, -4);
        relay_st[i] = st;
    }

    // ------------------------------------------------------------------------
    // 3. HÀNG NÚT LỆNH ĐÁY: FX ("K") | LED ("Led") | SYNC ("Ard")
    // ------------------------------------------------------------------------
    fx_btn = lv_btn_create(screen_obj);
    lv_obj_set_pos(fx_btn, 4, 172);
    lv_obj_set_size(fx_btn, 100, 60);
    lv_obj_add_style(fx_btn, &stShOff, 0);
    lv_obj_set_user_data(fx_btn, const_cast<char *>("K"));
    lv_obj_add_event_cb(fx_btn, cmd_cb, LV_EVENT_CLICKED, this);
    fx_lbl = lv_label_create(fx_btn);
    lv_obj_set_style_text_align(fx_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(fx_lbl, "FX MODE\nOFF");
    lv_obj_center(fx_lbl);

    lv_obj_t *led_btn = lv_btn_create(screen_obj);
    lv_obj_set_pos(led_btn, 110, 172);
    lv_obj_set_size(led_btn, 100, 60);
    lv_obj_add_style(led_btn, &stShCard, 0);
    lv_obj_set_style_border_color(led_btn, lv_color_hex(0x00E5CC), 0);
    lv_obj_set_user_data(led_btn, const_cast<char *>("Led"));
    lv_obj_add_event_cb(led_btn, cmd_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *ll = lv_label_create(led_btn);
    lv_obj_set_style_text_align(ll, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(ll, lv_color_hex(0x55FFDD), 0);
    lv_label_set_text(ll, LV_SYMBOL_CHARGE "\nALL LED");
    lv_obj_center(ll);

    lv_obj_t *sync_btn = lv_btn_create(screen_obj);
    lv_obj_set_pos(sync_btn, 216, 172);
    lv_obj_set_size(sync_btn, 100, 60);
    lv_obj_add_style(sync_btn, &stShCard, 0);
    lv_obj_set_style_border_color(sync_btn, lv_color_hex(0xFFB000), 0);
    lv_obj_set_user_data(sync_btn, const_cast<char *>("Ard"));
    lv_obj_add_event_cb(sync_btn, cmd_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *sl = lv_label_create(sync_btn);
    lv_obj_set_style_text_align(sl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(sl, lv_color_hex(0xFFCC66), 0);
    lv_label_set_text(sl, LV_SYMBOL_REFRESH "\nSYNC");
    lv_obj_center(sl);

    lastConnUi = -1;
    lastTryMs  = 0;
    s_seenSeq  = 0;
    stateDirty = true;       // tick() sẽ chép trạng thái từ SmartHomeEx rồi vẽ
}

void SmartHomeScreen::refreshUi() {
    for (int i = 0; i < 4; i++) {
        bool on = (relayState[i] != 0);
        if (relay_btn[i]) {
            lv_obj_set_style_bg_color(relay_btn[i], lv_color_hex(on ? 0x082A22 : 0x070B14), 0);
            lv_obj_set_style_border_color(relay_btn[i], lv_color_hex(on ? 0x00FF88 : 0x283648), 0);
        }
        if (relay_st[i]) {
            lv_label_set_text(relay_st[i], on ? "ON" : "OFF");
            lv_obj_set_style_text_color(relay_st[i], lv_color_hex(on ? 0x55FFDD : 0x667788), 0);
        }
    }
    if (fx_btn && fx_lbl) {
        bool on = (fxState != 0);
        lv_obj_set_style_bg_color(fx_btn, lv_color_hex(on ? 0x261204 : 0x070B14), 0);
        lv_obj_set_style_border_color(fx_btn, lv_color_hex(on ? 0xFF8C1A : 0x283648), 0);
        lv_label_set_text(fx_lbl, on ? "FX MODE\nON" : "FX MODE\nOFF");
        lv_obj_set_style_text_color(fx_lbl, lv_color_hex(on ? 0xFFB000 : 0x667788), 0);
    }
}

void SmartHomeScreen::tick() {
    if (!screen_obj) return;
    SmartHomeEx &sh = SmartHomeEx::getInstance();

    int8_t cst = (int8_t)sh.conn();
    if (cst != lastConnUi && conn_lbl) {
        lastConnUi = cst;
        switch (sh.conn()) {
            case SmartHomeEx::CONN_NO_WIFI:
                lv_label_set_text(conn_lbl, "[NO WIFI]");
                lv_obj_set_style_text_color(conn_lbl, lv_color_hex(0xFF4444), 0);
                break;
            case SmartHomeEx::CONN_OK:
                lv_label_set_text(conn_lbl, "[MQTT: OK]");
                lv_obj_set_style_text_color(conn_lbl, lv_color_hex(0x55FFDD), 0);
                break;
            default:   // CONNECTING / IDLE (vừa mở màn: task đang khởi động)
                lv_label_set_text(conn_lbl, "[CONNECTING]");
                lv_obj_set_style_text_color(conn_lbl, lv_color_hex(0xFFB000), 0);
                break;
        }
    }

    // Trạng thái đổi (do thiết bị báo, do bạn bấm hoặc do Amadeus điều khiển) -> chép rồi vẽ lại
    uint32_t sq = sh.stateSeq();
    if (sq != s_seenSeq || stateDirty) {
        s_seenSeq = sq;
        for (int i = 0; i < 4; i++) relayState[i] = sh.relay(i) ? 1 : 0;
        fxState = sh.fx() ? 1 : 0;
        stateDirty = false;
        refreshUi();
    }
}