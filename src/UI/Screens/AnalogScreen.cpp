#include "AnalogScreen.h"
#include <math.h>
#include <stdlib.h>
#include "UIManager.h"
#include "MxPlayer.h"
#include "RadarWidget.h"       // radar + blip + tia sóng + mũi tên N
#include "VisualizerWidget.h"  // 16 dải nhạc quanh mặt đồng hồ

LV_IMG_DECLARE(cosmic_vibrant_deep_space);

#if defined(LV_FONT_MONTSERRAT_10) && LV_FONT_MONTSERRAT_10
  #define ANALOG_SM_FONT (&lv_font_montserrat_10)
#elif defined(LV_FONT_MONTSERRAT_12) && LV_FONT_MONTSERRAT_12
  #define ANALOG_SM_FONT (&lv_font_montserrat_12)
#else
  #define ANALOG_SM_FONT (LV_FONT_DEFAULT)
#endif

static constexpr int DIAL_SIZE   = 196;
static constexpr int DIAL_BORDER = 0;
static constexpr int DIAL_R     = (DIAL_SIZE - DIAL_BORDER * 2) / 2;

static void setPolarLine(lv_obj_t *line, lv_point_t pts[2], float deg, int len, int tail) {
    if (!line) return;
    float rad = deg * (float)M_PI / 180.0f;
    float s = sinf(rad);
    float c = cosf(rad);
    pts[0].x = (lv_coord_t)(DIAL_R - tail * s);
    pts[0].y = (lv_coord_t)(DIAL_R + tail * c);
    pts[1].x = (lv_coord_t)(DIAL_R + len  * s);
    pts[1].y = (lv_coord_t)(DIAL_R - len  * c);
    lv_line_set_points(line, pts, 2);
}

// Radar / visualizer là biến thành viên (radar, viz) - đổi gốc tọa độ bằng anchor/dx/dy trong build().
// Nhãn "FG#11 :: RADAR" nháy 1 Hz khi mất WiFi; chỉ đụng LVGL khi trạng thái đổi.
void AnalogScreen::blinkSubTop(uint32_t now, bool blink) {
    if (!sub_top) return;
    bool on = blink ? ((now % 1000u) < 500u) : true;
    if ((int8_t)on == sub_top_on) return;
    sub_top_on = (int8_t)on;
    lv_obj_set_style_text_opa(sub_top, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

AnalogScreen::AnalogScreen() {}

AnalogScreen::~AnalogScreen() {
    destroy();
}

void AnalogScreen::destroy() {
    radar.destroy();
    viz.destroy();
    sub_top = nullptr; sub_top_on = -1;
    clock_face = nullptr;
    sub_bot   = nullptr;
    hour_line = nullptr;
    min_line  = nullptr;
    sec_line  = nullptr;
    sec_arc   = nullptr;
    solar_lbl = nullptr;
    BaseScreen::destroy();
}

void AnalogScreen::build(lv_obj_t *parent) {
    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_bg_img_src(screen_obj, &cosmic_vibrant_deep_space, 0);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // ------------------------------------------------------------------------
    // 1. MẶT ĐỒNG HỒ (196x196, trong suốt, căn giữa) - cũng là đối tượng làm gốc cho các widget
    // ------------------------------------------------------------------------
    clock_face = lv_obj_create(screen_obj);
    lv_obj_set_size(clock_face, DIAL_SIZE, DIAL_SIZE);
    lv_obj_center(clock_face);
    lv_obj_set_style_radius(clock_face, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(clock_face, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(clock_face, DIAL_BORDER, 0);
    lv_obj_set_style_pad_all(clock_face, 0, 0);
    lv_obj_clear_flag(clock_face, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);   // không chặn chạm xuống radar bên dưới

    // 2. Widget: radar (dưới) + visualizer; sau đó đưa mặt đồng hồ lên trên để kim/nhãn nằm trên radar
    radar.build(screen_obj, clock_face, ANALOG_SM_FONT /*, dx, dy, đường kính */);
    viz.build(screen_obj, clock_face /*, dx, dy, bán kính trong */);
    lv_obj_move_foreground(clock_face);

    // Cung chạy theo kim giây
    sec_arc = lv_arc_create(clock_face);
    lv_obj_set_size(sec_arc, DIAL_SIZE, DIAL_SIZE);
    lv_obj_center(sec_arc);
    lv_obj_set_style_pad_all(sec_arc, 0, 0);
    lv_arc_set_rotation(sec_arc, 270);      // 0 giây ở đúng hướng 12 giờ
    lv_arc_set_bg_angles(sec_arc, 0, 360);
    lv_arc_set_range(sec_arc, 0, 60);
    lv_arc_set_value(sec_arc, 0);
    lv_obj_remove_style(sec_arc, nullptr, LV_PART_KNOB);
    lv_obj_set_style_arc_opa(sec_arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_width(sec_arc, 2, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(sec_arc, lv_color_hex(0xFF8C1A), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(sec_arc, true, LV_PART_INDICATOR);
    lv_obj_clear_flag(sec_arc, LV_OBJ_FLAG_CLICKABLE);

    // Sub trên/dưới
    sub_top = lv_label_create(clock_face);
    lv_obj_set_style_text_font(sub_top, ANALOG_SM_FONT, 0);
    lv_obj_set_style_text_color(sub_top, lv_color_hex(0x4a1acf), 0);
    lv_label_set_text(sub_top, "FG#11 :: RADAR");
    lv_obj_align(sub_top, LV_ALIGN_TOP_MID, 0, 34);
    sub_top_on = -1;     // nháy 1 Hz khi không có WiFi (cập nhật trong tick())

    sub_bot = lv_label_create(clock_face);
    lv_obj_set_style_text_font(sub_bot, ANALOG_SM_FONT, 0);
    lv_obj_set_style_text_color(sub_bot, lv_color_hex(0x7f12d8), 0);
    lv_label_set_text(sub_bot, "-- :: ---");
    lv_obj_align(sub_bot, LV_ALIGN_BOTTOM_MID, 0, -34);

    // 12 vạch giờ
    for (int i = 0; i < 12; i++) {
        bool major = (i % 3 == 0);
        int sz = major ? 6 : 3;
        float rad = (i * 30.0f) * (float)M_PI / 180.0f;
        int r = 84;
        lv_obj_t *tk = lv_obj_create(clock_face);
        lv_obj_remove_style_all(tk);
        lv_obj_set_size(tk, sz, sz);
        lv_obj_set_style_radius(tk, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(tk, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(tk, lv_color_hex(major ? 0xFF9922 : 0x00FF88), 0);
        lv_obj_set_pos(tk, (lv_coord_t)(DIAL_R + r * sinf(rad) - sz / 2),
                           (lv_coord_t)(DIAL_R - r * cosf(rad) - sz / 2));
        lv_obj_clear_flag(tk, LV_OBJ_FLAG_CLICKABLE);
    }

    // 3 kim đồng hồ
    hour_line = lv_line_create(clock_face);
    lv_obj_set_style_line_color(hour_line, lv_color_hex(0xF0F6FF), 0);
    lv_obj_set_style_line_width(hour_line, 4, 0);
    lv_obj_set_style_line_rounded(hour_line, true, 0);
    lv_obj_clear_flag(hour_line, LV_OBJ_FLAG_CLICKABLE);

    min_line = lv_line_create(clock_face);
    lv_obj_set_style_line_color(min_line, lv_color_hex(0x00E5FF), 0);
    lv_obj_set_style_line_width(min_line, 3, 0);
    lv_obj_set_style_line_rounded(min_line, true, 0);
    lv_obj_clear_flag(min_line, LV_OBJ_FLAG_CLICKABLE);

    sec_line = lv_line_create(clock_face);
    lv_obj_set_style_line_color(sec_line, lv_color_hex(0xFF3366), 0);
    lv_obj_set_style_line_width(sec_line, 1, 0);
    lv_obj_set_style_line_rounded(sec_line, true, 0);
    lv_obj_clear_flag(sec_line, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *cap = lv_obj_create(clock_face);
    lv_obj_set_size(cap, 10, 10);
    lv_obj_set_style_radius(cap, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(cap, lv_color_hex(0xFF8C1A), 0);
    lv_obj_set_style_bg_opa(cap, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(cap, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(cap, 1, 0);
    lv_obj_center(cap);
    lv_obj_clear_flag(cap, LV_OBJ_FLAG_CLICKABLE);

    // ------------------------------------------------------------------------
    // 3. RISE | SET Ở GÓC DƯỚI PHẢI (trực tiếp trên nền, không khung)
    // ------------------------------------------------------------------------
    solar_lbl = lv_label_create(screen_obj);
    lv_obj_set_style_text_font(solar_lbl, ANALOG_SM_FONT, 0);
    lv_label_set_text(solar_lbl, "RISE: --:-- | SET: --:--");
    lv_obj_align(solar_lbl, LV_ALIGN_BOTTOM_RIGHT, -6, -4);

    last_sec = -1;

    updateHands(12, 0, 0);
    struct tm ti;
    bool ok = TimeManager::getTimeStruct(&ti);
    updateInfoText(&ti, ok);
}

void AnalogScreen::updateHands(int hour, int minute, int second) {
    float secDeg  = second * 6.0f;
    float minDeg  = minute * 6.0f + second * 0.1f;
    float hourDeg = (hour % 12) * 30.0f + minute * 0.5f;

    setPolarLine(hour_line, hour_pts, hourDeg, 46, 8);
    setPolarLine(min_line,  min_pts,  minDeg,  66, 10);
    setPolarLine(sec_line,  sec_pts,  secDeg,  76, 14);
    if (sec_arc) lv_arc_set_value(sec_arc, second);
}

void AnalogScreen::updateInfoText(const struct tm *ti, bool synced) {
    if (synced && ti && sub_bot) {
        static const char *wday[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
        lv_label_set_text_fmt(sub_bot, "%s :: %s",
                              (ti->tm_hour < 12) ? "AM" : "PM",
                              wday[ti->tm_wday % 7]);
    }
    if (solar_lbl) {
        lv_label_set_text_fmt(solar_lbl, "RISE: %02d:%02d | SET: %02d:%02d",
                              TimeManager::getSunriseHour(), TimeManager::getSunriseMinute(),
                              TimeManager::getSunsetHour(),  TimeManager::getSunsetMinute());
    }
}

void AnalogScreen::tick() {
    if (!screen_obj) return;
    uint32_t now = millis();

    radar.tick(now, MxPlayer::getInstance().isPlaying());   // đang phát nhạc: radar vẽ thưa hơn cho nhẹ
    viz.tick(now);
    blinkSubTop(now, radar.wifiLost());

    if (radar.takeNorthHit()) {                          // bấm mũi tên N
        UIManager::getInstance().goBack();                 // có thể xóa màn hình này: không đụng member nữa
        return;
    }

    struct tm ti;
    if (TimeManager::getTimeStruct(&ti) && ti.tm_sec != last_sec) {
        last_sec = ti.tm_sec;
        updateHands(ti.tm_hour, ti.tm_min, ti.tm_sec);
        updateInfoText(&ti, true);
    }
}