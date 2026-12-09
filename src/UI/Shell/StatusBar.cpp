#include "StatusBar.h"
#include "WifiManager.h"
#include "SDManager.h"
#include "TimeManager.h"
#include <time.h>

#define SB_HEAP_FREE()     ((uint32_t)ESP.getFreeHeap())
#define SB_HEAP_MAX()      ((uint32_t)ESP.getMaxAllocHeap())
#define SB_HEAP_WARN(m)    ((m) < 36000)

extern volatile bool isLiveReady;   // AICore.cpp: true sau khi Gemini báo setupComplete

int __attribute__((weak)) statusBarBatteryPercent() { return -1; }   // ghi đè bằng hàm cùng tên ở nơi khác

StatusBar &StatusBar::get() {
    static StatusBar inst;
    return inst;
}

// Biểu tượng vẽ bằng hình (lv_obj), KHÔNG dùng LV_SYMBOL_*: không phụ thuộc font có glyph biểu tượng hay không.
static lv_obj_t *mkBox(lv_obj_t *parent, int w, int h, int radius) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_80, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(0x445566), 0);
    lv_obj_clear_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    return o;
}

static const uint32_t COL_OFF = 0x445566;

void StatusBar::begin() {
    if (bar) return;
    lv_obj_t *top = lv_layer_top();

    bar = lv_obj_create(top);
    lv_obj_set_size(bar, 320, HEIGHT);
    lv_obj_align(bar, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_clear_flag(bar, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));

    timeLbl = lv_label_create(bar);
    lv_obj_set_style_text_color(timeLbl, lv_color_hex(0x8899AA), 0);
    lv_label_set_text(timeLbl, "--:--");
    lv_obj_align(timeLbl, LV_ALIGN_TOP_MID, 0, 2);

    // Heap: "112/34" = tổng trống / khối liền lớn nhất (KB), nằm bên trái đồng hồ; vàng khi khối liền nhỏ (nguy cơ TLS/mp3)
    heapLbl = lv_label_create(bar);
    lv_obj_set_style_text_color(heapLbl, lv_color_hex(0x8899AA), 0);
    lv_label_set_text_static(heapLbl, heapTxt);
    lv_obj_align(heapLbl, LV_ALIGN_TOP_LEFT, 6, 2);   // đổi -58 nếu đè lên nút "<" của màn hình

    // Các biểu tượng bên phải đặt thẳng lên thanh với vị trí tính tay (applyVisibility xếp từ phải sang trái),
    // KHÔNG dùng flex + LV_SIZE_CONTENT: khung bị tính hẹp sẽ cắt mất biểu tượng, chỉ còn chấm AI.
    lv_obj_t *right = bar;

    // Pin: khung 20x10 + thanh đầy. Chỉ hiện khi màn hình bật SI_BATTERY và có số liệu pin
    batLbl = mkBox(right, 20, 10, 2);
    lv_obj_set_style_bg_opa(batLbl, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(batLbl, 1, 0);
    lv_obj_set_style_border_color(batLbl, lv_color_hex(COL_OFF), 0);
    batFill = mkBox(batLbl, 14, 4, 1);
    lv_obj_align(batFill, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_add_flag(batLbl, LV_OBJ_FLAG_HIDDEN);

    // Thẻ SD: hình thẻ 9x12 có khe nhỏ; xanh = đã gắn, xám = chưa
    sdLbl = mkBox(right, 9, 12, 2);
    lv_obj_t *slot = mkBox(sdLbl, 5, 3, 0);
    lv_obj_set_style_bg_color(slot, lv_color_hex(0x05050A), 0);
    lv_obj_align(slot, LV_ALIGN_TOP_MID, 0, 2);

    // WiFi: 4 vạch sóng cao dần (3/6/9/12 px)
    wifiLbl = lv_obj_create(right);
    lv_obj_set_size(wifiLbl, 19, 12);
    lv_obj_set_style_bg_opa(wifiLbl, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wifiLbl, 0, 0);
    lv_obj_set_style_pad_all(wifiLbl, 0, 0);
    lv_obj_clear_flag(wifiLbl, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    for (int i = 0; i < 4; i++) {
        wifiBars[i] = mkBox(wifiLbl, 3, 3 + i * 3, 1);
        lv_obj_align(wifiBars[i], LV_ALIGN_BOTTOM_LEFT, i * 5, 0);
    }

    aiDot = lv_obj_create(right);
    lv_obj_set_size(aiDot, 8, 8);
    lv_obj_set_style_radius(aiDot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(aiDot, 0, 0);
    lv_obj_set_style_bg_color(aiDot, lv_color_hex(0x445566), 0);
    lv_obj_clear_flag(aiDot, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));

    applyVisibility();
    lv_timer_create(timerCb, 1000, this);   // cập nhật bên trong lv_timer_handler, không chạm LVGL từ vòng lặp ngoài
    Serial.println("[StatusBar] san sang (lv_layer_top)");
}

void StatusBar::setVisible(bool v) {
    if (!bar) return;
    // lv_obj_clear_flag(HIDDEN) luôn làm vô hiệu vùng vẽ: gọi mỗi vòng lặp sẽ vẽ lại liên tục gây giật màn hình
    if ((int8_t)v == shown) return;
    shown = (int8_t)v;
    if (v) lv_obj_clear_flag(bar, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
}

// Mỗi mục chỉ đụng LVGL khi trạng thái thật sự đổi (add/clear flag HIDDEN luôn làm vẽ lại vùng đó)
void StatusBar::setItems(uint8_t it) {
    if (it == items && appliedVis != 0xFF) return;
    items = it;
    applyVisibility();
}

void StatusBar::applyVisibility() {
    if (!bar) return;
    uint8_t want = items;
    if (lastBatPct < 0) want &= (uint8_t)~SI_BATTERY;        // chưa có số liệu pin: không hiện biểu tượng rỗng
    if (want == appliedVis) return;
    struct Item { uint8_t bit; lv_obj_t *obj; };
    Item list[] = {{SI_CLOCK, timeLbl}, {SI_HEAP, heapLbl}, {SI_WIFI, wifiLbl}, {SI_SD, sdLbl}, {SI_AI, aiDot}, {SI_BATTERY, batLbl}};
    for (const Item &it : list) {
        if (!it.obj) continue;
        bool nowOn = want & it.bit;
        bool wasOn = (appliedVis == 0xFF) ? !nowOn : (appliedVis & it.bit);   // lần đầu: ép áp dụng
        if (nowOn == wasOn) continue;
        if (nowOn) lv_obj_clear_flag(it.obj, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(it.obj, LV_OBJ_FLAG_HIDDEN);
    }
    appliedVis = want;

    // Xếp lại các biểu tượng bên phải: AI, WiFi, SD, Pin từ mép phải sang trái, mục ẩn thì không chiếm chỗ
    struct Slot { uint8_t bit; lv_obj_t *obj; int w; };
    Slot slots[] = {{SI_AI, aiDot, 8}, {SI_WIFI, wifiLbl, 19}, {SI_SD, sdLbl, 9}, {SI_BATTERY, batLbl, 20}};
    int x = 6;                                                // cách mép phải
    for (const Slot &sl : slots) {
        if (!sl.obj || !(want & sl.bit)) continue;
        lv_obj_align(sl.obj, LV_ALIGN_RIGHT_MID, -x, 0);
        x += sl.w + 6;
    }
}

void StatusBar::timerCb(lv_timer_t *t) {
    StatusBar *s = static_cast<StatusBar *>(t->user_data);
    if (s) s->refresh();
}

void StatusBar::refresh() {
    if (!bar) return;

    // Giờ (hiện "--:--" nếu chưa đồng bộ)
    char tb[8] = "--:--";
    struct tm tmv;
    if (TimeManager::getTimeStruct(&tmv)) snprintf(tb, sizeof(tb), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
    if (strcmp(tb, lastTime) != 0) {
        strncpy(lastTime, tb, sizeof(lastTime) - 1);
        lv_label_set_text(timeLbl, tb);
    }

    // WiFi: số vạch theo RSSI (0 = chưa nối, các vạch xám); xanh/vàng/đỏ theo độ mạnh
    WifiManager &w = WifiManager::getInstance();
    int8_t wl = 0;
    uint32_t wc = COL_OFF;
    if (w.isConnected()) {
        int r = w.getRssi();
        if (r > -55) wl = 4; else if (r > -65) wl = 3; else if (r > -75) wl = 2; else wl = 1;
        wc = wl >= 3 ? 0x00DD88 : wl == 2 ? 0xFFCC00 : 0xFF5544;
    }
    if (wl != lastWifi) {
        lastWifi = wl;
        for (int i = 0; i < 4; i++)
            if (wifiBars[i]) lv_obj_set_style_bg_color(wifiBars[i], lv_color_hex(i < wl ? wc : COL_OFF), 0);
    }

    // SD: chỉ đọc cờ nhớ (không khóa/không đụng bus SD)
    int8_t ss = SDManager::getInstance().cachedMounted() ? 1 : 0;
    if (ss != lastSd) {
        lastSd = ss;
        lv_obj_set_style_bg_color(sdLbl, lv_color_hex(ss ? 0x00DD88 : COL_OFF), 0);
    }

    // AI: chấm xanh khi phiên Gemini đã sẵn sàng
    int8_t as = isLiveReady ? 1 : 0;
    if (as != lastAi) {
        lastAi = as;
        lv_obj_set_style_bg_color(aiDot, lv_color_hex(as ? 0x00FFCC : 0x445566), 0);
        lv_obj_set_style_bg_opa(aiDot, LV_OPA_80, 0);
    }

    // Pin (chỉ đọc khi màn hình hiện tại bật SI_BATTERY)
    if (items & SI_BATTERY) {
        int pct = statusBarBatteryPercent();
        if (pct > 100) pct = 100;
        lastBatPct = pct;
        if (pct >= 0) {
            int8_t icon = (int8_t)(pct / 5);                 // 0..20: chỉ cập nhật khi đổi mức 5%
            if (icon != lastBatIcon) {
                lastBatIcon = icon;
                uint32_t bc = pct > 37 ? 0x00DD88 : pct > 12 ? 0xFFCC00 : 0xFF5544;
                int fw = (pct * 14 + 50) / 100;
                if (fw < 1) fw = 1;
                lv_obj_set_width(batFill, fw);
                lv_obj_set_style_bg_color(batFill, lv_color_hex(bc), 0);
                lv_obj_set_style_border_color(batLbl, lv_color_hex(bc), 0);
                lv_obj_set_style_bg_opa(batLbl, LV_OPA_80, 0);
            }
        }
    } else {
        lastBatPct = -1;
    }
    applyVisibility();

    // Heap (chỉ vẽ lại khi số KB hoặc trạng thái cảnh báo đổi; chuỗi nằm trong bộ đệm tĩnh nên không cấp phát heap)
    if (heapLbl && (appliedVis & SI_HEAP)) {
        uint32_t fr = SB_HEAP_FREE(), mx = SB_HEAP_MAX();
        bool warn = SB_HEAP_WARN(mx);
        uint32_t key = ((fr >> 10) << 16) | ((mx >> 10) << 1) | (warn ? 1u : 0u);
        if (key != lastHeapKey) {
            lastHeapKey = key;
            snprintf(heapTxt, sizeof(heapTxt), "%uk;%uk", (unsigned)(fr >> 10), (unsigned)(mx >> 10));
            lv_label_set_text_static(heapLbl, heapTxt);   // gán lại cùng con trỏ để LVGL tính lại kích thước/vẽ lại
            lv_obj_set_style_text_color(heapLbl, lv_color_hex(warn ? 0xFFCC00 : 0x8899AA), 0);
        }
    }
}