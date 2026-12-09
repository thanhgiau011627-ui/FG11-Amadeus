#ifndef ANALOG_SCREEN_H
#define ANALOG_SCREEN_H

#include "BaseScreen.h"
#include "TimeManager.h"
#include "RadarWidget.h"
#include "VisualizerWidget.h"

// Đồng hồ analog. Radar / visualizer nằm ở RadarWidget, VisualizerWidget .
class AnalogScreen : public BaseScreen {
public:
    AnalogScreen();
    ~AnalogScreen() override;

    bool showStatusBar() const override { return false; }
    uint8_t gestureMask() const override { return GM_UP; }

    void build(lv_obj_t *parent = nullptr) override;
    void tick() override;
    void destroy() override;

private:
    lv_obj_t *clock_face = nullptr;
    lv_obj_t *sub_bot    = nullptr;
    lv_obj_t *hour_line  = nullptr;
    lv_obj_t *min_line   = nullptr;
    lv_obj_t *sec_line   = nullptr;
    lv_obj_t *sec_arc    = nullptr;
    lv_obj_t *solar_lbl  = nullptr;

    lv_point_t hour_pts[2] = {{0, 0}, {0, 0}};
    lv_point_t min_pts[2]  = {{0, 0}, {0, 0}};
    lv_point_t sec_pts[2]  = {{0, 0}, {0, 0}};

    // Widget nằm trong chính màn hình: cấp phát cùng AnalogScreen (heap) và giải phóng khi rời màn, không chiếm .bss
    RadarWidget      radar;
    VisualizerWidget viz;
    lv_obj_t *sub_top   = nullptr;     // nhãn "FG#11 :: RADAR" (nháy khi mất WiFi)
    int8_t    sub_top_on = -1;         // -1 chưa đặt, 0 tối, 1 sáng

    int last_sec = -1;

    void updateHands(int hour, int minute, int second);
    void updateInfoText(const struct tm *ti, bool synced);
    void blinkSubTop(uint32_t now, bool blink);
};

#endif